// scrub::PyBridge: client for the Scrub python worker (runtime/python/scrub_worker.py). Header-only, C++20.
//
// LINKING: on Windows the program must be linked with -lws2_32 (the driver adds the flag whenever a program uses
// python). POSIX needs nothing extra.
//
// Design: out-of-process. A worker python process serves requests over a loopback TCP socket (frames = u32 LE
// length + a scrub::Value in the encoding of value.hpp). No libpython is linked. A program either connects to a
// worker that already exists (SCRUB_PY_ADDR / SCRUB_PY_TOKEN, used by notebook sessions) or spawns its own.
//
//   auto& py = scrub::py();                          // lazily built from the environment, see from_env()
//   py.import_file("helpers", "helpers.py");
//   scrub::Value r = py.call("helpers", "score", {scrub::Value(xs), scrub::Value(20)});
//
// Errors: every failure is a scrub::PyError (what() is one readable line; traceback() holds the user-code part of
// the python traceback). Value conversion problems stay scrub::ValueError.
#pragma once
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "value.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
// legacy macros from the Windows headers collide with ordinary identifiers (e.g. a function called `near`)
#undef near
#undef far
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace scrub {

class PyError : public std::runtime_error {
 public:
  explicit PyError(const std::string& msg, std::string traceback = {}) : std::runtime_error(msg), tb_(std::move(traceback)) {}
  // user-code part of the python traceback ("" for errors that did not come from user code)
  const std::string& traceback() const { return tb_; }
  // message plus traceback, ready to print
  std::string full() const { return tb_.empty() ? std::string(what()) : std::string(what()) + "\n" + tb_; }

 private:
  std::string tb_;
};

namespace pyb {

#ifdef _WIN32
using sock_t = SOCKET;
inline constexpr sock_t bad_sock = INVALID_SOCKET;
inline void sock_close(sock_t s) { if (s != bad_sock) closesocket(s); }
inline int sock_errno() { return WSAGetLastError(); }
inline void sock_startup() {
  static const bool once = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d) == 0; }();
  if (!once) throw PyError("cannot initialise Winsock");
}
inline std::wstring widen(const std::string& s) {
  if (s.empty()) return {};
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
  std::wstring w(static_cast<std::size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
  return w;
}
#else
using sock_t = int;
inline constexpr sock_t bad_sock = -1;
inline void sock_close(sock_t s) { if (s != bad_sock) ::close(s); }
inline int sock_errno() { return errno; }
inline void sock_startup() {
  static const bool once = [] { signal(SIGPIPE, SIG_IGN); return true; }();
  (void)once;
}
#endif

using Clock = std::chrono::steady_clock;

inline std::string sock_error_text(int e) {
#ifdef _WIN32
  char* buf = nullptr;
  DWORD n = FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                           nullptr, static_cast<DWORD>(e), 0, reinterpret_cast<char*>(&buf), 0, nullptr);
  std::string s = n && buf ? std::string(buf, n) : "error " + std::to_string(e);
  if (buf) LocalFree(buf);
  while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
  return s;
#else
  return std::strerror(e);
#endif
}

// Waits until `s` is readable or the deadline passes. Returns false on timeout.
inline bool wait_readable(sock_t s, Clock::time_point deadline) {
  for (;;) {
    auto now = Clock::now();
    if (now >= deadline) return false;
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
    if (ms > 1000) ms = 1000;  // wake up regularly so a very long deadline cannot overflow the API
#ifdef _WIN32
    fd_set rf;
    FD_ZERO(&rf);
    FD_SET(s, &rf);
    timeval tv{static_cast<long>(ms / 1000), static_cast<long>((ms % 1000) * 1000)};
    int r = select(0, &rf, nullptr, nullptr, &tv);
    if (r > 0) return true;
    if (r < 0) return true;  // let recv report the error
#else
    pollfd p{s, POLLIN, 0};
    int r = poll(&p, 1, static_cast<int>(ms));
    if (r > 0) return true;
    if (r < 0 && errno != EINTR) return true;
#endif
  }
}

inline void send_all(sock_t s, const char* p, std::size_t n) {
  while (n) {
    std::size_t chunk = n < (4u << 20) ? n : (4u << 20);
#ifdef _WIN32
    int r = ::send(s, p, static_cast<int>(chunk), 0);
#elif defined(MSG_NOSIGNAL)
    ssize_t r = ::send(s, p, chunk, MSG_NOSIGNAL);
#else
    ssize_t r = ::send(s, p, chunk, 0);
#endif
    if (r < 0) {
#ifndef _WIN32
      if (errno == EINTR) continue;
#endif
      throw PyError("lost the connection to the python worker while sending (" + sock_error_text(sock_errno()) + ")");
    }
    p += r;
    n -= static_cast<std::size_t>(r);
  }
}

struct Timeout {};   // thrown internally, translated by the caller
struct Closed {};    // peer closed the connection

inline void recv_all(sock_t s, char* p, std::size_t n, Clock::time_point deadline) {
  while (n) {
    if (!wait_readable(s, deadline)) throw Timeout{};
    std::size_t chunk = n < (4u << 20) ? n : (4u << 20);
#ifdef _WIN32
    int r = ::recv(s, p, static_cast<int>(chunk), 0);
#else
    ssize_t r = ::recv(s, p, chunk, 0);
#endif
    if (r == 0) throw Closed{};
    if (r < 0) {
#ifndef _WIN32
      if (errno == EINTR) continue;
#endif
      throw Closed{};
    }
    p += r;
    n -= static_cast<std::size_t>(r);
  }
}

inline void tune_socket(sock_t s) {
  int one = 1;
  setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&one), sizeof one);
  int buf = 4 << 20;
  setsockopt(s, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&buf), sizeof buf);
  setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&buf), sizeof buf);
#ifdef _WIN32
  SetHandleInformation(reinterpret_cast<HANDLE>(s), HANDLE_FLAG_INHERIT, 0);  // never leak the socket into child processes
#elif defined(SO_NOSIGPIPE)
  setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
}

inline sock_t connect_tcp(const std::string& host, int port) {
  sock_startup();
  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo* res = nullptr;
  if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &res) != 0 || !res)
    throw PyError("cannot resolve python worker address '" + host + "'");
  sock_t s = bad_sock;
  int last = 0;
  for (addrinfo* a = res; a; a = a->ai_next) {
    s = ::socket(a->ai_family, a->ai_socktype, a->ai_protocol);
    if (s == bad_sock) { last = sock_errno(); continue; }
    if (::connect(s, a->ai_addr, static_cast<int>(a->ai_addrlen)) == 0) break;
    last = sock_errno();
    sock_close(s);
    s = bad_sock;
  }
  freeaddrinfo(res);
  if (s == bad_sock)
    throw PyError("cannot connect to the python worker at " + host + ":" + std::to_string(port) + " (" + sock_error_text(last) + ")");
  tune_socket(s);
  return s;
}

inline std::string random_token() {
  std::random_device rd;
  std::mt19937_64 g((static_cast<std::uint64_t>(rd()) << 32) ^ rd() ^ static_cast<std::uint64_t>(Clock::now().time_since_epoch().count()));
  static const char hex[] = "0123456789abcdef";
  std::string t;
  for (int i = 0; i < 32; ++i) t += hex[g() & 15];
  return t;
}

inline const char* env(const char* name) {
  const char* v = std::getenv(name);
  return (v && *v) ? v : nullptr;
}

}  // namespace pyb

class PyBridge {
 public:
  using LogSink = std::function<void(const std::string& text, bool is_stderr)>;

  // ---- construction ------------------------------------------------------
  // Connects to a running worker: SCRUB_PY_ADDR=host:port and SCRUB_PY_TOKEN.
  static PyBridge connect_env() {
    const char* addr = pyb::env("SCRUB_PY_ADDR");
    if (!addr) throw PyError("SCRUB_PY_ADDR is not set");
    std::string a = addr;
    auto colon = a.rfind(':');
    if (colon == std::string::npos) throw PyError("SCRUB_PY_ADDR must look like host:port, found '" + a + "'");
    const char* tok = pyb::env("SCRUB_PY_TOKEN");
    return connect(a.substr(0, colon), std::atoi(a.c_str() + colon + 1), tok ? tok : "");
  }

  static PyBridge connect(const std::string& host, int port, const std::string& token) {
    PyBridge b;
    b.d_ = std::make_unique<Impl>();
    b.d_->sock = pyb::connect_tcp(host, port);
    b.d_->port = port;
    b.d_->token = token;
    b.d_->apply_env_timeout();
    b.d_->handshake(token);
    return b;
  }

  // Starts `python_exe worker_script` and connects. `extra_paths` are added to python's import path.
  static PyBridge spawn(const std::string& python_exe, const std::string& worker_script,
                        const std::vector<std::string>& extra_paths = {}, const std::string& tables_as = "dict") {
    pyb::sock_startup();
    PyBridge b;
    b.d_ = std::make_unique<Impl>();
    std::string token = pyb::random_token();
    std::vector<std::string> args{"-X", "utf8", worker_script, "--port", "0", "--tables-as", tables_as, "--exit-on-stdin-eof"};
    for (const auto& p : extra_paths) { args.push_back("--path"); args.push_back(p); }
    int port = b.d_->start_process(python_exe, args, token);
    b.d_->owns_process = true;
    try {
      b.d_->sock = pyb::connect_tcp("127.0.0.1", port);
      b.d_->port = port;
      b.d_->token = token;
      b.d_->apply_env_timeout();
      b.d_->handshake(token);
    } catch (...) {
      b.d_->kill_process();
      throw;
    }
    return b;
  }

  // Environment: SCRUB_PY_ADDR -> connect; otherwise spawn with SCRUB_PYTHON (python executable, default "python" /
  // "python3"), SCRUB_PY_WORKER (path of scrub_worker.py, required), SCRUB_PY_PATHS (import directories separated by
  // ';' on Windows and ':' elsewhere), SCRUB_PY_TABLES_AS (dict|numpy|pandas), SCRUB_PY_TIMEOUT (seconds per call).
  static PyBridge from_env() {
    if (pyb::env("SCRUB_PY_ADDR")) return connect_env();
    const char* exe = pyb::env("SCRUB_PYTHON");
    const char* script = pyb::env("SCRUB_PY_WORKER");
    if (!script) throw PyError("cannot start python: set SCRUB_PY_WORKER to the path of scrub_worker.py (or SCRUB_PY_ADDR to a running worker)");
#ifdef _WIN32
    const char* def_exe = "python";
    const char sep = ';';
#else
    const char* def_exe = "python3";
    const char sep = ':';
#endif
    std::vector<std::string> paths;
    if (const char* pp = pyb::env("SCRUB_PY_PATHS")) {
      std::string all = pp, cur;
      for (char c : all) {
        if (c == sep) { if (!cur.empty()) paths.push_back(cur); cur.clear(); }
        else cur += c;
      }
      if (!cur.empty()) paths.push_back(cur);
    }
    const char* tables = pyb::env("SCRUB_PY_TABLES_AS");
    return spawn(exe ? exe : def_exe, script, paths, tables ? tables : "dict");
  }

  PyBridge(PyBridge&&) noexcept = default;
  PyBridge& operator=(PyBridge&& o) noexcept {
    if (this != &o) { shutdown_quietly(); d_ = std::move(o.d_); }
    return *this;
  }
  PyBridge(const PyBridge&) = delete;
  PyBridge& operator=(const PyBridge&) = delete;
  ~PyBridge() { shutdown_quietly(); }

  // ---- API ---------------------------------------------------------------
  // helpers.fn(args...). `fn` may be dotted for module-level objects ("model.predict"). `kwargs` is a record or none.
  Value call(const std::string& alias, const std::string& fn, std::vector<Value> args, Value kwargs = Value()) {
    Value req = Value::record();
    req.set_field("op", Value("call"));
    req.set_field("alias", Value(alias));
    req.set_field("fn", Value(fn));
    req.set_field("args", Value::list(std::move(args)));
    if (!kwargs.is_null()) req.set_field("kwargs", std::move(kwargs));
    return d_->request(std::move(req), alias + "." + fn);
  }

  // `use python "file.py" as alias`. Repeated imports are free unless the file (or a sibling module) changed on disk.
  void import_file(const std::string& alias, const std::string& path) {
    Value req = Value::record();
    req.set_field("op", Value("import"));
    req.set_field("alias", Value(alias));
    req.set_field("path", Value(path));
    d_->request(std::move(req), "import " + path);
  }
  // `use python module "scipy.stats" as st`
  void import_module(const std::string& alias, const std::string& module) {
    Value req = Value::record();
    req.set_field("op", Value("import"));
    req.set_field("alias", Value(alias));
    req.set_field("module", Value(module));
    d_->request(std::move(req), "import " + module);
  }
  // Functions of an imported alias with their annotation-derived types (same data as `scrub_worker.py --describe`).
  Value describe(const std::string& alias) {
    Value req = Value::record();
    req.set_field("op", Value("describe"));
    req.set_field("alias", Value(alias));
    return d_->request(std::move(req), "describe " + alias);
  }
  bool ping() {
    Value req = Value::record();
    req.set_field("op", Value("ping"));
    try { return d_->request(std::move(req), "ping").to_text() == "pong"; }
    catch (const PyError&) { return false; }
  }
  // Asks the worker to exit (a spawned worker is stopped by the destructor anyway).
  void shutdown_worker() {
    Value req = Value::record();
    req.set_field("op", Value("shutdown"));
    try { d_->request(std::move(req), "shutdown"); } catch (const PyError&) {}
  }

  void set_timeout(double seconds) { d_->timeout_s = seconds; }
  double timeout() const { return d_->timeout_s; }
  // Where text printed by python code goes. Default: stdout for print(), stderr for sys.stderr.
  void set_log_sink(LogSink sink) { d_->sink = std::move(sink); }
  // hello reply: {protocol, python, numpy, pyarrow, pandas, pid, tables_as}
  const Value& info() const { return d_->info; }
  bool spawned() const { return d_->owns_process; }
  // Address of the worker this bridge talks to (a program that spawned its own worker can hand these to helpers).
  int port() const { return d_->port; }
  const std::string& token() const { return d_->token; }
  // Hard-stops a spawned worker (used on timeouts; calls afterwards fail with a PyError).
  void terminate() { d_->kill_process(); d_->broken = "the python worker was terminated"; }

 private:
  PyBridge() = default;

  struct Impl {
    pyb::sock_t sock = pyb::bad_sock;
    std::mutex mu;
    double timeout_s = 600.0;
    LogSink sink;
    std::string broken;  // non-empty: the connection is unusable, this is why
    Value info;
    int port = 0;
    std::string token;
    bool owns_process = false;
#ifdef _WIN32
    HANDLE proc = nullptr, job = nullptr, stdin_w = nullptr;
#else
    pid_t pid = -1;
    int stdin_w = -1;
#endif

    ~Impl() { close_all(); }

    void apply_env_timeout() {
      if (const char* t = pyb::env("SCRUB_PY_TIMEOUT")) {
        double v = std::atof(t);
        if (v > 0) timeout_s = v;
      }
    }

    void handshake(const std::string& token) {
      Value req = Value::record();
      req.set_field("op", Value("hello"));
      req.set_field("token", Value(token));
      info = request(std::move(req), "hello");
    }

    static void default_sink(const std::string& text, bool is_err) {
      std::fwrite(text.data(), 1, text.size(), is_err ? stderr : stdout);
      std::fflush(is_err ? stderr : stdout);
    }

    void send_frame(const Value& v) {
      std::size_t n = encoded_size(v);
      if (n > 0x7FFFFFFFull) throw PyError("the request is too large to send to python (" + std::to_string(n >> 20) + " MB)");
      std::string buf;
      buf.reserve(n + 4);
      buf.append(4, '\0');
      encode_to(buf, v);
      std::uint32_t len = static_cast<std::uint32_t>(buf.size() - 4);
      std::memcpy(buf.data(), &len, 4);
      pyb::send_all(sock, buf.data(), buf.size());
    }

    Value read_frame(pyb::Clock::time_point deadline) {
      char head[4];
      pyb::recv_all(sock, head, 4, deadline);
      std::uint32_t n;
      std::memcpy(&n, head, 4);
      if (n > 0xC0000000u) throw PyError("the python worker sent a response of " + std::to_string(n >> 20) + " MB, which is too large");
      auto data = std::make_unique_for_overwrite<char[]>(n);
      pyb::recv_all(sock, data.get(), n, deadline);
      return decode(data.get(), n);
    }

    // One request/response exchange. `label` names the call in error messages.
    Value request(Value req, const std::string& label) {
      std::lock_guard<std::mutex> lock(mu);
      if (!broken.empty()) throw PyError("cannot call " + label + ": " + broken);
      auto deadline = pyb::Clock::now() + std::chrono::duration_cast<pyb::Clock::duration>(std::chrono::duration<double>(timeout_s));
      try {
        send_frame(req);
        req = Value();  // release large arguments before the response arrives
        for (;;) {
          Value resp = read_frame(deadline);
          if (!resp.is_record()) throw PyError("the python worker sent a malformed response to " + label);
          if (const Value* lg = resp.find_field("log")) {
            const Value* st = resp.find_field("stream");
            bool is_err = st && st->is_text() && st->as_text() == "err";
            if (sink) sink(lg->to_text(), is_err); else default_sink(lg->to_text(), is_err);
            continue;
          }
          const Value* ok = resp.find_field("ok");
          if (!ok || !ok->is_bool()) throw PyError("the python worker sent a malformed response to " + label);
          if (ok->as_bool()) {
            Value::Record& r = resp.as_record();
            for (std::size_t i = 0; i < r.keys.size(); ++i)
              if (r.keys[i] == "value") return std::move(r.vals[i]);
            return Value();
          }
          std::string err = "python error";
          std::string tb;
          if (const Value* e = resp.find_field("error")) err = e->to_text();
          if (const Value* t = resp.find_field("traceback")) tb = t->to_text();
          if (label == "hello") throw PyError("cannot talk to the python worker: " + err);
          throw PyError(label + ": " + err, tb);
        }
      } catch (const pyb::Timeout&) {
        std::string msg = "python call " + label + " timed out after " + fmt_seconds(timeout_s) + " s";
        broken = msg + " (the connection was dropped)";
        if (owns_process) kill_process();
        close_socket();
        throw PyError(msg);
      } catch (const pyb::Closed&) {
        std::string msg = "the python worker closed the connection during " + label;
        std::string why = process_exit_text();
        if (!why.empty()) msg += " (" + why + ")";
        broken = msg;
        close_socket();
        throw PyError(msg);
      } catch (const PyError& e) {
        if (std::string(e.what()).find("lost the connection") != std::string::npos) { broken = e.what(); close_socket(); }
        throw;
      } catch (const ValueError& e) {
        // a frame we could not decode leaves the stream in an unknown state
        if (std::string(e.what()).find("corrupt value data") != std::string::npos) { broken = e.what(); close_socket(); }
        throw;
      }
    }

    static std::string fmt_seconds(double s) {
      char b[32];
      std::snprintf(b, sizeof b, "%g", s);
      return b;
    }

    void close_socket() {
      pyb::sock_close(sock);
      sock = pyb::bad_sock;
    }

    // ---- process management ---------------------------------------------
#ifdef _WIN32
    static std::string quote_arg(const std::string& a) {
      if (!a.empty() && a.find_first_of(" \t\n\v\"") == std::string::npos) return a;
      std::string q = "\"";
      std::size_t bs = 0;
      for (char c : a) {
        if (c == '\\') { ++bs; continue; }
        if (c == '"') { q.append(bs * 2 + 1, '\\'); q += '"'; }
        else { q.append(bs, '\\'); q += c; }
        bs = 0;
      }
      q.append(bs * 2, '\\');
      q += '"';
      return q;
    }

    int start_process(const std::string& exe, const std::vector<std::string>& args, const std::string& token) {
      SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
      HANDLE out_r = nullptr, out_w = nullptr, in_r = nullptr, in_w = nullptr;
      if (!CreatePipe(&out_r, &out_w, &sa, 0) || !CreatePipe(&in_r, &in_w, &sa, 0))
        throw PyError("cannot create pipes for the python worker");
      SetHandleInformation(out_r, HANDLE_FLAG_INHERIT, 0);
      SetHandleInformation(in_w, HANDLE_FLAG_INHERIT, 0);
      HANDLE err_h = GetStdHandle(STD_ERROR_HANDLE);
      bool own_err = false;
      if (!err_h || err_h == INVALID_HANDLE_VALUE) {
        err_h = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
        own_err = true;
      } else {
        SetHandleInformation(err_h, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
      }
      auto cleanup = [&] {
        CloseHandle(out_r); CloseHandle(out_w); CloseHandle(in_r); CloseHandle(in_w);
        if (own_err) CloseHandle(err_h);
      };

      // only these three handles are inherited (not the caller's own stdout pipe, which would delay its EOF)
      HANDLE inherit[3] = {in_r, out_w, err_h};
      SIZE_T asize = 0;
      InitializeProcThreadAttributeList(nullptr, 1, 0, &asize);
      std::vector<char> abuf(asize);
      auto* alist = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(abuf.data());
      if (!InitializeProcThreadAttributeList(alist, 1, 0, &asize) ||
          !UpdateProcThreadAttribute(alist, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit, sizeof inherit, nullptr, nullptr)) {
        cleanup();
        throw PyError("cannot prepare the python worker process (" + std::to_string(GetLastError()) + ")");
      }
      STARTUPINFOEXW si{};
      si.StartupInfo.cb = sizeof si;
      si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
      si.StartupInfo.hStdInput = in_r;
      si.StartupInfo.hStdOutput = out_w;
      si.StartupInfo.hStdError = err_h;
      si.lpAttributeList = alist;

      std::string cmd = quote_arg(exe);
      for (const auto& a : args) cmd += " " + quote_arg(a);
      std::wstring wcmd = pyb::widen(cmd);
      wcmd.push_back(L'\0');

      // environment: ours plus the session token
      std::wstring envblock;
      if (LPWCH e = GetEnvironmentStringsW()) {
        for (const wchar_t* p = e; *p;) {
          std::wstring entry = p;
          p += entry.size() + 1;
          if (_wcsnicmp(entry.c_str(), L"SCRUB_PY_TOKEN=", 15) != 0) { envblock += entry; envblock.push_back(L'\0'); }
        }
        FreeEnvironmentStringsW(e);
      }
      envblock += pyb::widen("SCRUB_PY_TOKEN=" + token);
      envblock.push_back(L'\0');
      envblock.push_back(L'\0');

      job = CreateJobObjectW(nullptr, nullptr);
      if (job) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
      }
      PROCESS_INFORMATION pi{};
      BOOL ok = CreateProcessW(nullptr, wcmd.data(), nullptr, nullptr, TRUE,
                               CREATE_SUSPENDED | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT,
                               envblock.data(), nullptr, &si.StartupInfo, &pi);
      DWORD cp_err = GetLastError();
      DeleteProcThreadAttributeList(alist);
      CloseHandle(in_r);
      CloseHandle(out_w);
      in_r = out_w = nullptr;
      if (own_err) CloseHandle(err_h);
      if (!ok) {
        CloseHandle(out_r);
        CloseHandle(in_w);
        if (job) { CloseHandle(job); job = nullptr; }
        throw PyError("cannot start python '" + exe + "' (" + pyb::sock_error_text(static_cast<int>(cp_err)) + "); set SCRUB_PYTHON to a python executable");
      }
      if (job) AssignProcessToJobObject(job, pi.hProcess);  // may fail inside a restrictive parent job: the stdin watchdog still covers us
      ResumeThread(pi.hThread);
      CloseHandle(pi.hThread);
      proc = pi.hProcess;
      stdin_w = in_w;

      // READY <port>\n on the worker's stdout
      std::string line;
      auto deadline = pyb::Clock::now() + std::chrono::seconds(60);
      int port = 0;
      for (;;) {
        DWORD avail = 0;
        if (!PeekNamedPipe(out_r, nullptr, 0, nullptr, &avail, nullptr)) avail = 0;
        if (avail) {
          char tmp[256];
          DWORD got = 0;
          if (ReadFile(out_r, tmp, sizeof tmp < avail ? sizeof tmp : avail, &got, nullptr) && got) line.append(tmp, got);
          auto nl = line.find('\n');
          if (nl != std::string::npos) {
            std::string first = line.substr(0, nl);
            if (first.rfind("READY ", 0) == 0) { port = std::atoi(first.c_str() + 6); break; }
            line.erase(0, nl + 1);  // ignore any stray output before READY
          }
          continue;
        }
        if (WaitForSingleObject(proc, 0) == WAIT_OBJECT_0) {
          DWORD code = 0;
          GetExitCodeProcess(proc, &code);
          CloseHandle(out_r);
          kill_process();
          throw PyError("the python worker exited with code " + std::to_string(code) + " before it was ready (see its error output above)");
        }
        if (pyb::Clock::now() > deadline) {
          CloseHandle(out_r);
          kill_process();
          throw PyError("the python worker did not become ready within 60 s");
        }
        Sleep(2);
      }
      CloseHandle(out_r);
      if (port <= 0) { kill_process(); throw PyError("the python worker printed an invalid READY line"); }
      return port;
    }

    std::string process_exit_text() {
      if (!proc) return {};
      if (WaitForSingleObject(proc, 500) == WAIT_OBJECT_0) {
        DWORD code = 0;
        GetExitCodeProcess(proc, &code);
        return "the worker process exited with code " + std::to_string(code);
      }
      return {};
    }

    void kill_process() {
      if (stdin_w) { CloseHandle(stdin_w); stdin_w = nullptr; }
      if (proc) {
        if (WaitForSingleObject(proc, 0) != WAIT_OBJECT_0) TerminateProcess(proc, 1);
        WaitForSingleObject(proc, 2000);
        CloseHandle(proc);
        proc = nullptr;
      }
      if (job) { CloseHandle(job); job = nullptr; }
    }

    // polite stop: ask the worker to exit, give it a moment, then kill
    void stop_process() {
      if (!proc) return;
      if (sock != pyb::bad_sock && broken.empty()) {
        try {
          Value req = Value::record();
          req.set_field("op", Value("shutdown"));
          send_frame(req);
          std::string head(4, '\0');
          pyb::recv_all(sock, head.data(), 4, pyb::Clock::now() + std::chrono::milliseconds(500));
        } catch (...) {}
      }
      close_socket();
      if (stdin_w) { CloseHandle(stdin_w); stdin_w = nullptr; }
      WaitForSingleObject(proc, 1500);
      kill_process();
    }
#else
    int start_process(const std::string& exe, const std::vector<std::string>& args, const std::string& token) {
      int out_p[2], in_p[2];
      if (pipe(out_p) != 0 || pipe(in_p) != 0) throw PyError("cannot create pipes for the python worker");
      for (int fd : {out_p[0], out_p[1], in_p[0], in_p[1]}) fcntl(fd, F_SETFD, FD_CLOEXEC);
      posix_spawn_file_actions_t fa;
      posix_spawn_file_actions_init(&fa);
      posix_spawn_file_actions_adddup2(&fa, in_p[0], 0);
      posix_spawn_file_actions_adddup2(&fa, out_p[1], 1);
      std::vector<std::string> argv_s{exe};
      argv_s.insert(argv_s.end(), args.begin(), args.end());
      std::vector<char*> argv;
      for (auto& s : argv_s) argv.push_back(s.data());
      argv.push_back(nullptr);
      std::vector<std::string> env_s;
      for (char** e = environ; e && *e; ++e)
        if (std::strncmp(*e, "SCRUB_PY_TOKEN=", 15) != 0) env_s.push_back(*e);
      env_s.push_back("SCRUB_PY_TOKEN=" + token);
      std::vector<char*> envp;
      for (auto& s : env_s) envp.push_back(s.data());
      envp.push_back(nullptr);
      pid_t p = -1;
      int rc = posix_spawnp(&p, exe.c_str(), &fa, nullptr, argv.data(), envp.data());
      posix_spawn_file_actions_destroy(&fa);
      close(in_p[0]);
      close(out_p[1]);
      if (rc != 0) {
        close(out_p[0]);
        close(in_p[1]);
        throw PyError("cannot start python '" + exe + "' (" + std::strerror(rc) + "); set SCRUB_PYTHON to a python executable");
      }
      pid = p;
      stdin_w = in_p[1];

      std::string line;
      auto deadline = pyb::Clock::now() + std::chrono::seconds(60);
      int port = 0;
      for (;;) {
        pollfd pf{out_p[0], POLLIN, 0};
        int r = poll(&pf, 1, 50);
        if (r > 0) {
          char tmp[256];
          ssize_t got = read(out_p[0], tmp, sizeof tmp);
          if (got > 0) line.append(tmp, static_cast<std::size_t>(got));
          auto nl = line.find('\n');
          if (nl != std::string::npos) {
            std::string first = line.substr(0, nl);
            if (first.rfind("READY ", 0) == 0) { port = std::atoi(first.c_str() + 6); break; }
            line.erase(0, nl + 1);
          }
          if (got == 0) {  // pipe closed: the worker died
            close(out_p[0]);
            int status = 0;
            waitpid(pid, &status, 0);
            pid = -1;
            throw PyError("the python worker exited with code " + std::to_string(WIFEXITED(status) ? WEXITSTATUS(status) : -1) + " before it was ready (see its error output above)");
          }
          continue;
        }
        int status = 0;
        if (waitpid(pid, &status, WNOHANG) == pid) {
          close(out_p[0]);
          pid = -1;
          throw PyError("the python worker exited with code " + std::to_string(WIFEXITED(status) ? WEXITSTATUS(status) : -1) + " before it was ready (see its error output above)");
        }
        if (pyb::Clock::now() > deadline) {
          close(out_p[0]);
          kill_process();
          throw PyError("the python worker did not become ready within 60 s");
        }
      }
      close(out_p[0]);
      if (port <= 0) { kill_process(); throw PyError("the python worker printed an invalid READY line"); }
      return port;
    }

    std::string process_exit_text() {
      if (pid <= 0) return {};
      for (int i = 0; i < 50; ++i) {
        int status = 0;
        if (waitpid(pid, &status, WNOHANG) == pid) {
          pid = -1;
          return WIFEXITED(status) ? "the worker process exited with code " + std::to_string(WEXITSTATUS(status))
                                   : "the worker process was killed by signal " + std::to_string(WTERMSIG(status));
        }
        usleep(10000);
      }
      return {};
    }

    void kill_process() {
      if (stdin_w >= 0) { close(stdin_w); stdin_w = -1; }
      if (pid > 0) {
        kill(pid, SIGKILL);
        waitpid(pid, nullptr, 0);
        pid = -1;
      }
    }

    void stop_process() {
      if (pid <= 0) return;
      if (sock != pyb::bad_sock && broken.empty()) {
        try {
          Value req = Value::record();
          req.set_field("op", Value("shutdown"));
          send_frame(req);
          char head[4];
          pyb::recv_all(sock, head, 4, pyb::Clock::now() + std::chrono::milliseconds(500));
        } catch (...) {}
      }
      close_socket();
      if (stdin_w >= 0) { close(stdin_w); stdin_w = -1; }
      for (int i = 0; i < 150 && pid > 0; ++i) {
        int status = 0;
        if (waitpid(pid, &status, WNOHANG) == pid) { pid = -1; return; }
        usleep(10000);
      }
      kill_process();
    }
#endif

    void close_all() {
      if (owns_process) stop_process();
      close_socket();
      kill_process();
    }
  };

  void shutdown_quietly() {
    if (d_) {
      try { d_->close_all(); } catch (...) {}
      d_.reset();
    }
  }

  std::unique_ptr<Impl> d_;
};

// The program-wide bridge, built on first use from the environment (see PyBridge::from_env).
inline PyBridge& py() {
  static PyBridge inst = PyBridge::from_env();
  return inst;
}

}  // namespace scrub

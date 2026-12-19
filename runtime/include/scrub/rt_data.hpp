// Dataset loading for generated programs: opens .scol caches (memory-mapped) described by SCRUB_DATASETS.
// Included at the end of rt.hpp. Header-only, C++20.
#pragma once
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#undef near
#undef far
#else
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace scrub::rt {

// ───────────────────────────── tiny JSON reader (objects, arrays, strings, numbers, literals) ─────────────────────────────

struct Json {
  enum class K { Null, Bool, Num, Str, Arr, Obj } k = K::Null;
  bool b = false;
  double n = 0;
  std::string s;
  std::vector<Json> a;
  std::vector<std::pair<std::string, Json>> o;

  const Json* get(std::string_view key) const {
    for (const auto& kv : o)
      if (kv.first == key) return &kv.second;
    return nullptr;
  }
  std::string str(std::string_view key, std::string dflt = {}) const {
    const Json* j = get(key);
    return (j && j->k == K::Str) ? j->s : dflt;
  }
};

namespace jsn {
struct P {
  const char* p;
  const char* e;
  [[noreturn]] void bad(const char* what) const { throw std::runtime_error(std::string("malformed json: ") + what); }
  void ws() {
    while (p < e && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) ++p;
  }
  static void put_utf8(std::string& out, unsigned cp) {
    if (cp < 0x80) out.push_back(static_cast<char>(cp));
    else if (cp < 0x800) {
      out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
      out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
      out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
  }
  unsigned hex4() {
    if (e - p < 4) bad("short \\u escape");
    unsigned v = 0;
    for (int i = 0; i < 4; ++i) {
      char c = *p++;
      v <<= 4;
      if (c >= '0' && c <= '9') v |= static_cast<unsigned>(c - '0');
      else if (c >= 'a' && c <= 'f') v |= static_cast<unsigned>(c - 'a' + 10);
      else if (c >= 'A' && c <= 'F') v |= static_cast<unsigned>(c - 'A' + 10);
      else bad("bad \\u escape");
    }
    return v;
  }
  std::string str() {
    if (p >= e || *p != '"') bad("expected a string");
    ++p;
    std::string out;
    while (p < e && *p != '"') {
      char c = *p++;
      if (c != '\\') {
        out.push_back(c);
        continue;
      }
      if (p >= e) bad("unterminated escape");
      char x = *p++;
      switch (x) {
        case 'n': out.push_back('\n'); break;
        case 't': out.push_back('\t'); break;
        case 'r': out.push_back('\r'); break;
        case 'b': out.push_back('\b'); break;
        case 'f': out.push_back('\f'); break;
        case 'u': {
          unsigned cp = hex4();
          if (cp >= 0xD800 && cp < 0xDC00 && e - p >= 6 && p[0] == '\\' && p[1] == 'u') {
            p += 2;
            unsigned lo = hex4();
            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
          }
          put_utf8(out, cp);
          break;
        }
        default: out.push_back(x);
      }
    }
    if (p >= e) bad("unterminated string");
    ++p;
    return out;
  }
  Json val() {
    ws();
    if (p >= e) bad("unexpected end");
    Json j;
    char c = *p;
    if (c == '{') {
      ++p;
      j.k = Json::K::Obj;
      ws();
      if (p < e && *p == '}') {
        ++p;
        return j;
      }
      for (;;) {
        ws();
        std::string key = str();
        ws();
        if (p >= e || *p != ':') bad("expected ':'");
        ++p;
        j.o.emplace_back(std::move(key), val());
        ws();
        if (p < e && *p == ',') {
          ++p;
          continue;
        }
        if (p < e && *p == '}') {
          ++p;
          break;
        }
        bad("expected ',' or '}'");
      }
    } else if (c == '[') {
      ++p;
      j.k = Json::K::Arr;
      ws();
      if (p < e && *p == ']') {
        ++p;
        return j;
      }
      for (;;) {
        j.a.push_back(val());
        ws();
        if (p < e && *p == ',') {
          ++p;
          continue;
        }
        if (p < e && *p == ']') {
          ++p;
          break;
        }
        bad("expected ',' or ']'");
      }
    } else if (c == '"') {
      j.k = Json::K::Str;
      j.s = str();
    } else if (c == 't' && e - p >= 4 && std::string_view(p, 4) == "true") {
      p += 4;
      j.k = Json::K::Bool;
      j.b = true;
    } else if (c == 'f' && e - p >= 5 && std::string_view(p, 5) == "false") {
      p += 5;
      j.k = Json::K::Bool;
    } else if (c == 'n' && e - p >= 4 && std::string_view(p, 4) == "null") {
      p += 4;
    } else {
      char* end = nullptr;
      std::string tmp(p, static_cast<std::size_t>(std::min<std::ptrdiff_t>(e - p, 40)));
      j.n = std::strtod(tmp.c_str(), &end);
      if (end == tmp.c_str()) bad("unexpected character");
      p += end - tmp.c_str();
      j.k = Json::K::Num;
    }
    return j;
  }
};
}  // namespace jsn

inline Json json_parse(const std::string& text) {
  jsn::P p{text.data(), text.data() + text.size()};
  Json j = p.val();
  return j;
}

inline std::string read_text_file(const std::string& path) {
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) throw std::runtime_error("cannot open " + path);
  std::string out;
  char buf[1 << 14];
  std::size_t n;
  while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
  std::fclose(f);
  return out;
}

// ───────────────────────────── memory mapping ─────────────────────────────

struct MappedFile {
  const void* data = nullptr;
  std::size_t size = 0;
#if defined(_WIN32)
  HANDLE file = INVALID_HANDLE_VALUE;
  HANDLE map = nullptr;
#endif
  MappedFile() = default;
  MappedFile(const MappedFile&) = delete;
  MappedFile& operator=(const MappedFile&) = delete;
  ~MappedFile() {
#if defined(_WIN32)
    if (data) UnmapViewOfFile(data);
    if (map) CloseHandle(map);
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
#else
    if (data) munmap(const_cast<void*>(data), size);
#endif
  }
};

inline std::shared_ptr<MappedFile> map_file(const std::string& path) {
  auto m = std::make_shared<MappedFile>();
#if defined(_WIN32)
  int wn = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
  std::wstring w(static_cast<std::size_t>(wn > 0 ? wn : 1), L'\0');
  if (wn > 0) MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, w.data(), wn);
  m->file = CreateFileW(w.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (m->file == INVALID_HANDLE_VALUE) throw std::runtime_error("cannot open data file " + path);
  LARGE_INTEGER sz;
  if (!GetFileSizeEx(m->file, &sz)) throw std::runtime_error("cannot size data file " + path);
  m->size = static_cast<std::size_t>(sz.QuadPart);
  if (m->size == 0) return m;
  m->map = CreateFileMappingW(m->file, nullptr, PAGE_READONLY, 0, 0, nullptr);
  if (!m->map) throw std::runtime_error("cannot map data file " + path);
  m->data = MapViewOfFile(m->map, FILE_MAP_READ, 0, 0, 0);
  if (!m->data) throw std::runtime_error("cannot map data file " + path);
#else
  int fd = ::open(path.c_str(), O_RDONLY);
  if (fd < 0) throw std::runtime_error("cannot open data file " + path);
  struct stat st;
  if (fstat(fd, &st) != 0) {
    ::close(fd);
    throw std::runtime_error("cannot size data file " + path);
  }
  m->size = static_cast<std::size_t>(st.st_size);
  if (m->size > 0) {
    void* p = mmap(nullptr, m->size, PROT_READ, MAP_PRIVATE, fd, 0);
    ::close(fd);
    if (p == MAP_FAILED) throw std::runtime_error("cannot map data file " + path);
    m->data = p;
  } else {
    ::close(fd);
  }
#endif
  return m;
}

// ───────────────────────────── .scol ─────────────────────────────

inline bool scol_dtype(const std::string& n, Dtype& d) {
  if (n == "i64") d = Dtype::I64;
  else if (n == "f64") d = Dtype::F64;
  else if (n == "bool") d = Dtype::Bool;
  else if (n == "time") d = Dtype::Time;
  else if (n == "text") d = Dtype::Text;
  else if (n == "i32") d = Dtype::I32;
  else if (n == "f32") d = Dtype::F32;
  else return false;
  return true;
}

/// Opens the columns named in `only` (all when empty) from a .scol directory. Fixed-width columns borrow the mapping.
inline Table open_scol(const std::string& dir, const std::string& name) {
  const Json meta = json_parse(read_text_file(dir + "/meta.json"));
  const Json* cols = meta.get("columns");
  const Json* rowsj = meta.get("rows");
  if (!cols || cols->k != Json::K::Arr || !rowsj) throw std::runtime_error("the data cache " + dir + " is damaged (meta.json); re-run to rebuild it");
  Table t;
  t.name = name;
  const i64 rows = static_cast<i64>(rowsj->n);
  t.rows = rows;
  for (const Json& cj : cols->a) {
    Column c;
    c.name = cj.str("name");
    if (!scol_dtype(cj.str("dtype"), c.dtype)) throw std::runtime_error("unknown column type in " + dir);
    c.rows = rows;
    const std::string file = cj.str("file");
    auto mf = map_file(dir + "/" + file);
    if (c.dtype == Dtype::Text) {
      auto mo = map_file(dir + "/" + cj.str("offsets"));
      if (mo->size < static_cast<std::size_t>(rows + 1) * 8) throw std::runtime_error("column '" + c.name + "' has a truncated offsets file");
      c.offsets = static_cast<const std::uint64_t*>(mo->data);
      c.bytes = static_cast<const char*>(mf->data);
      c.owner = std::make_shared<std::pair<std::shared_ptr<MappedFile>, std::shared_ptr<MappedFile>>>(mf, mo);
    } else {
      if (mf->size < static_cast<std::size_t>(rows) * static_cast<std::size_t>(dtype_width(c.dtype))) throw std::runtime_error("column '" + c.name + "' is truncated in the data cache");
      c.data = mf->data;
      c.owner = mf;
    }
    t.cols.push_back(std::move(c));
  }
  return t;
}

/// SCRUB_DATASETS -> {"alias": {"dir": ..., "path": ...}}
inline Table load_dataset(const std::string& alias) {
  const std::string p = env("SCRUB_DATASETS");
  if (p.empty()) throw std::runtime_error("no datasets were prepared for this run (SCRUB_DATASETS is not set)");
  const Json all = json_parse(read_text_file(p));
  const Json* d = all.get(alias);
  if (!d) throw std::runtime_error("dataset `" + alias + "` was not prepared for this run");
  return open_scol(d->str("dir"), alias);
}

}  // namespace scrub::rt

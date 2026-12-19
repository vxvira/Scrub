// Pattern matching: glob wildcards, SQL LIKE, and a small regular-expression engine.
//
// Regex subset (UTF-8 aware, backtracking VM with a visited-state table, so matching cost is bounded by
// program size x text length and never explodes exponentially):
//   literals, . (any char except newline), [abc] [a-z] [^...] with \d \w \s \D \W \S inside, anchors ^ $,
//   word boundaries \b \B, groups ( ) and (?: ), alternation |, quantifiers * + ? {m} {m,} {m,n} {,n} with a
//   lazy form (*? +? ?? {m,n}?), escapes \n \t \r \f \v and escaped punctuation, leading flags (?i) (?m) (?s).
//   \d \w \s are ASCII only. No backreferences, lookaround or named groups: such patterns are invalid.
// An invalid pattern never matches. A search whose (program size x text length) exceeds 2^29 states
// returns no match instead of allocating more memory.
#pragma once
#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "../core.hpp"
#include "text_ops.hpp"

namespace scrub::math {
namespace detail::text::rx {

enum Op : std::uint8_t { CHAR, ANY, CLASS, SPLIT, JMP, SAVE, BOL, EOL, WB, NWB, MATCH };
struct Inst { Op op; int x; int y; };
struct CharClass {
  std::vector<std::pair<cp_t, cp_t>> ranges;
  bool negate = false;
};
struct Prog {
  std::vector<Inst> code;
  std::vector<CharClass> classes;
  int ncap = 1;  // number of capture groups including group 0
  bool icase = false, multiline = false, dotall = false;
  bool ok = false;
};

enum NodeType { N_EMPTY, N_CHAR, N_ANY, N_CLASS, N_CAT, N_ALT, N_REP, N_GROUP, N_BOL, N_EOL, N_WB, N_NWB };
struct Node {
  NodeType type = N_EMPTY;
  cp_t cp = 0;
  int cls = 0, min = 0, max = 0, cap = -1;
  bool greedy = true;
  std::vector<int> kids;
};

inline constexpr int kMaxProg = 20000, kMaxRepeat = 1000, kMaxDepth = 120, kMaxCaps = 99;

struct Parser {
  std::vector<cp_t> p;
  std::size_t i = 0;
  Prog* prog;
  std::vector<Node> nodes;
  int depth = 0;
  bool bad = false;

  int add(Node n) { nodes.push_back(std::move(n)); return static_cast<int>(nodes.size()) - 1; }
  bool more() const { return i < p.size(); }
  bool peek(cp_t c) const { return i < p.size() && p[i] == c; }

  static void add_range(CharClass& cc, cp_t lo, cp_t hi) { cc.ranges.emplace_back(lo, hi); }
  static void add_builtin(CharClass& cc, cp_t kind) {
    const cp_t k = kind | 0x20;  // lower-case letter
    std::vector<std::pair<cp_t, cp_t>> r;
    if (k == 'd') r = {{'0', '9'}};
    else if (k == 'w') r = {{'0', '9'}, {'A', 'Z'}, {'_', '_'}, {'a', 'z'}};
    else r = {{9, 13}, {32, 32}};
    if (kind >= 'a') { for (auto& x : r) cc.ranges.push_back(x); return; }
    // complement within [0, kStray + 255]
    cp_t next = 0;
    std::sort(r.begin(), r.end());
    for (auto& x : r) { if (x.first > next) cc.ranges.emplace_back(next, x.first - 1); next = x.second + 1; }
    cc.ranges.emplace_back(next, kStray + 255);
  }

  bool escape_char(cp_t c, cp_t& out) const {
    switch (c) {
      case 'n': out = '\n'; return true;
      case 't': out = '\t'; return true;
      case 'r': out = '\r'; return true;
      case 'f': out = '\f'; return true;
      case 'v': out = '\v'; return true;
      case '0': out = 0; return true;
      default: break;
    }
    if (c < 0x80 && !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) { out = c; return true; }
    if (c >= 0x80) { out = c; return true; }
    return false;
  }

  int parse_class() {  // after '['
    CharClass cc;
    if (peek('^')) { cc.negate = true; ++i; }
    bool first = true;
    while (true) {
      if (!more()) { bad = true; return 0; }
      cp_t c = p[i++];
      if (c == ']' && !first) break;
      first = false;
      cp_t lo = c;
      if (c == '\\') {
        if (!more()) { bad = true; return 0; }
        const cp_t e = p[i++];
        if (e == 'd' || e == 'w' || e == 's' || e == 'D' || e == 'W' || e == 'S') { add_builtin(cc, e); continue; }
        if (!escape_char(e, lo)) { bad = true; return 0; }
      }
      if (i + 1 < p.size() && p[i] == '-' && p[i + 1] != ']') {
        ++i;
        cp_t hi = p[i++];
        if (hi == '\\') {
          if (!more()) { bad = true; return 0; }
          const cp_t e = p[i++];
          if (!escape_char(e, hi)) { bad = true; return 0; }
        }
        if (hi < lo) { bad = true; return 0; }
        add_range(cc, lo, hi);
      } else add_range(cc, lo, lo);
    }
    prog->classes.push_back(std::move(cc));
    Node n; n.type = N_CLASS; n.cls = static_cast<int>(prog->classes.size()) - 1;
    return add(std::move(n));
  }

  bool parse_braces(int& mn, int& mx) {  // at '{'; on success consumes through '}'
    std::size_t j = i + 1;
    auto num = [&](int& v) {
      std::size_t st = j;
      long long acc = 0;
      while (j < p.size() && p[j] >= '0' && p[j] <= '9') { acc = acc * 10 + (p[j] - '0'); if (acc > 100000) acc = 100000; ++j; }
      v = static_cast<int>(acc);
      return j > st;
    };
    int a = 0, b = -1;
    const bool has_a = num(a);
    if (j < p.size() && p[j] == '}') { if (!has_a) return false; mn = mx = a; i = j + 1; return true; }
    if (j >= p.size() || p[j] != ',') return false;
    ++j;
    const bool has_b = num(b);
    if (j >= p.size() || p[j] != '}') return false;
    if (!has_a && !has_b) return false;
    mn = has_a ? a : 0;
    mx = has_b ? b : -1;
    i = j + 1;
    return true;
  }

  int parse_atom() {
    const cp_t c = p[i++];
    Node n;
    switch (c) {
      case '.': n.type = N_ANY; return add(std::move(n));
      case '^': n.type = N_BOL; return add(std::move(n));
      case '$': n.type = N_EOL; return add(std::move(n));
      case '[': return parse_class();
      case '(': {
        bool capture = true;
        if (peek('?')) {
          if (i + 1 < p.size() && p[i + 1] == ':') { capture = false; i += 2; }
          else { bad = true; return 0; }
        }
        int cap = -1;
        if (capture) {
          if (prog->ncap > kMaxCaps) { bad = true; return 0; }
          cap = prog->ncap++;
        }
        if (++depth > kMaxDepth) { bad = true; return 0; }
        const int inner = parse_alt();
        --depth;
        if (bad) return 0;
        if (!peek(')')) { bad = true; return 0; }
        ++i;
        n.type = N_GROUP; n.cap = cap; n.kids = {inner};
        return add(std::move(n));
      }
      case ')': case '*': case '+': case '?': bad = true; return 0;
      case '\\': {
        if (!more()) { bad = true; return 0; }
        const cp_t e = p[i++];
        if (e == 'd' || e == 'w' || e == 's' || e == 'D' || e == 'W' || e == 'S') {
          CharClass cc;
          add_builtin(cc, e);
          prog->classes.push_back(std::move(cc));
          n.type = N_CLASS; n.cls = static_cast<int>(prog->classes.size()) - 1;
          return add(std::move(n));
        }
        if (e == 'b') { n.type = N_WB; return add(std::move(n)); }
        if (e == 'B') { n.type = N_NWB; return add(std::move(n)); }
        cp_t lit;
        if (!escape_char(e, lit)) { bad = true; return 0; }
        n.type = N_CHAR; n.cp = lit;
        return add(std::move(n));
      }
      default: n.type = N_CHAR; n.cp = c; return add(std::move(n));
    }
  }

  int parse_repeat() {
    int a = parse_atom();
    if (bad) return 0;
    while (more()) {
      int mn, mx;
      const cp_t q = p[i];
      if (q == '*') { mn = 0; mx = -1; ++i; }
      else if (q == '+') { mn = 1; mx = -1; ++i; }
      else if (q == '?') { mn = 0; mx = 1; ++i; }
      else if (q == '{') { if (!parse_braces(mn, mx)) break; }
      else break;
      if (mx != -1 && mx < mn) { bad = true; return 0; }
      if (mn > kMaxRepeat || mx > kMaxRepeat) { bad = true; return 0; }
      Node n; n.type = N_REP; n.min = mn; n.max = mx; n.kids = {a};
      if (peek('?')) { n.greedy = false; ++i; }
      a = add(std::move(n));
    }
    return a;
  }

  int parse_cat() {
    Node n; n.type = N_CAT;
    while (more() && !peek('|') && !peek(')')) {
      const int a = parse_repeat();
      if (bad) return 0;
      n.kids.push_back(a);
    }
    return add(std::move(n));
  }

  int parse_alt() {
    Node n; n.type = N_ALT;
    n.kids.push_back(parse_cat());
    while (!bad && peek('|')) { ++i; n.kids.push_back(parse_cat()); }
    if (bad) return 0;
    if (n.kids.size() == 1) return n.kids[0];
    return add(std::move(n));
  }
};

struct Emitter {
  Prog& prog;
  const std::vector<Node>& nodes;
  bool bad = false;
  int emit(Inst in) {
    if (prog.code.size() >= static_cast<std::size_t>(kMaxProg)) { bad = true; return 0; }
    prog.code.push_back(in);
    return static_cast<int>(prog.code.size()) - 1;
  }
  int pc() const { return static_cast<int>(prog.code.size()); }
  void gen(int id) {
    if (bad) return;
    const Node& n = nodes[static_cast<std::size_t>(id)];
    switch (n.type) {
      case N_EMPTY: return;
      case N_CHAR: emit({CHAR, static_cast<int>(n.cp), 0}); return;
      case N_ANY: emit({ANY, 0, 0}); return;
      case N_CLASS: emit({CLASS, n.cls, 0}); return;
      case N_BOL: emit({BOL, 0, 0}); return;
      case N_EOL: emit({EOL, 0, 0}); return;
      case N_WB: emit({WB, 0, 0}); return;
      case N_NWB: emit({NWB, 0, 0}); return;
      case N_CAT: for (int k : n.kids) gen(k); return;
      case N_GROUP:
        if (n.cap >= 0) emit({SAVE, 2 * n.cap, 0});
        gen(n.kids[0]);
        if (n.cap >= 0) emit({SAVE, 2 * n.cap + 1, 0});
        return;
      case N_ALT: {
        std::vector<int> jumps;
        for (std::size_t k = 0; k < n.kids.size(); ++k) {
          if (k + 1 < n.kids.size()) {
            const int sp = emit({SPLIT, 0, 0});
            prog.code[static_cast<std::size_t>(sp)].x = pc();
            gen(n.kids[k]);
            jumps.push_back(emit({JMP, 0, 0}));
            prog.code[static_cast<std::size_t>(sp)].y = pc();
          } else gen(n.kids[k]);
        }
        for (int j : jumps) prog.code[static_cast<std::size_t>(j)].x = pc();
        return;
      }
      case N_REP: {
        const int kid = n.kids[0];
        for (int c = 0; c < n.min; ++c) gen(kid);
        if (n.max == -1) {
          const int sp = emit({SPLIT, 0, 0});
          const int body = pc();
          gen(kid);
          emit({JMP, sp, 0});
          set_split(sp, body, pc(), n.greedy);
        } else {
          std::vector<int> splits;
          for (int c = n.min; c < n.max; ++c) {
            splits.push_back(emit({SPLIT, 0, 0}));
            gen(kid);
          }
          for (int sp : splits) set_split(sp, sp + 1, pc(), n.greedy);
        }
        return;
      }
    }
  }
  void set_split(int sp, int body, int out, bool greedy) {
    Inst& in = prog.code[static_cast<std::size_t>(sp)];
    in.x = greedy ? body : out;
    in.y = greedy ? out : body;
  }
};

inline bool compile(std::string_view pattern, Prog& prog) {
  prog = Prog();
  Parser ps;
  ps.prog = &prog;
  ps.p = to_cps(pattern);
  if (ps.p.size() > 4096) return false;
  // leading flags (?i) (?m) (?s) (?ims)
  while (ps.p.size() >= ps.i + 4 && ps.p[ps.i] == '(' && ps.p[ps.i + 1] == '?') {
    std::size_t j = ps.i + 2;
    bool ok = false;
    bool ic = prog.icase, ml = prog.multiline, da = prog.dotall;
    while (j < ps.p.size() && (ps.p[j] == 'i' || ps.p[j] == 'm' || ps.p[j] == 's')) {
      if (ps.p[j] == 'i') ic = true;
      else if (ps.p[j] == 'm') ml = true;
      else da = true;
      ++j;
    }
    if (j > ps.i + 2 && j < ps.p.size() && ps.p[j] == ')') ok = true;
    if (!ok) break;
    prog.icase = ic; prog.multiline = ml; prog.dotall = da;
    ps.i = j + 1;
  }
  const int root = ps.parse_alt();
  if (ps.bad || ps.i != ps.p.size()) return false;
  Emitter em{prog, ps.nodes};
  em.emit({SAVE, 0, 0});
  em.gen(root);
  em.emit({SAVE, 1, 0});
  em.emit({MATCH, 0, 0});
  if (em.bad) return false;
  prog.ok = true;
  return true;
}

inline bool is_word_byte(std::string_view s, std::size_t pos, bool before) {
  if (before) { if (pos == 0) return false; }
  else if (pos >= s.size()) return false;
  const unsigned char c = static_cast<unsigned char>(s[before ? pos - 1 : pos]);
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

inline bool class_has(const CharClass& cc, cp_t c, bool icase) {
  auto in = [&](cp_t x) {
    for (const auto& r : cc.ranges) if (x >= r.first && x <= r.second) return true;
    return false;
  };
  bool hit = in(c);
  if (!hit && icase && c < kStray) hit = in(lower_cp(c)) || in(upper_cp(c));
  return hit != cc.negate;
}

struct Matcher {
  const Prog& prog;
  std::string_view s;
  std::vector<std::uint64_t> bits;
  std::vector<std::size_t> touched;
  std::vector<int> caps;
  bool too_big = false;
  // Python 3.7 rule: after an empty match at byte p the next match may not be empty at p (it may still start there)
  std::size_t no_empty_at = static_cast<std::size_t>(-1);

  struct Job { int pc; std::size_t pos; int slot; int old; };
  std::vector<Job> stack;

  Matcher(const Prog& p, std::string_view text) : prog(p), s(text) {
    const std::size_t states = p.code.size() * (text.size() + 1);
    if (states > (std::size_t(1) << 29)) { too_big = true; return; }
    bits.assign((states + 63) / 64, 0);
    caps.assign(static_cast<std::size_t>(p.ncap) * 2, -1);
  }
  void reset() {
    for (std::size_t k : touched) bits[k >> 6] = 0;  // each entry is a state key whose word became dirty
    touched.clear();
  }
  bool visit(std::size_t key) {
    const std::uint64_t m = std::uint64_t(1) << (key & 63);
    std::uint64_t& w = bits[key >> 6];
    if (w & m) return false;
    if (w == 0) touched.push_back(key);
    w |= m;
    return true;
  }

  // Tries to match starting exactly at byte `start`. full: must also end at the end of the text.
  bool run(std::size_t start, bool full) {
    if (too_big) return false;
    std::fill(caps.begin(), caps.end(), -1);
    stack.clear();
    stack.push_back({0, start, -1, 0});
    const std::size_t n = s.size();
    while (!stack.empty()) {
      Job j = stack.back();
      stack.pop_back();
      if (j.slot >= 0) { caps[static_cast<std::size_t>(j.slot)] = j.old; continue; }
      int pc = j.pc;
      std::size_t pos = j.pos;
      while (true) {
        if (!visit(static_cast<std::size_t>(pc) * (n + 1) + pos)) break;
        const Inst& in = prog.code[static_cast<std::size_t>(pc)];
        bool fail = false;
        switch (in.op) {
          case CHAR: {
            if (pos >= n) { fail = true; break; }
            cp_t c;
            const std::size_t l = decode(s, pos, c);
            const cp_t want = static_cast<cp_t>(in.x);
            if (c == want || (prog.icase && c < kStray && lower_cp(c) == lower_cp(want))) { pos += l; ++pc; } else fail = true;
            break;
          }
          case ANY: {
            if (pos >= n) { fail = true; break; }
            cp_t c;
            const std::size_t l = decode(s, pos, c);
            if (c == '\n' && !prog.dotall) fail = true; else { pos += l; ++pc; }
            break;
          }
          case CLASS: {
            if (pos >= n) { fail = true; break; }
            cp_t c;
            const std::size_t l = decode(s, pos, c);
            if (class_has(prog.classes[static_cast<std::size_t>(in.x)], c, prog.icase)) { pos += l; ++pc; } else fail = true;
            break;
          }
          case SPLIT: stack.push_back({in.y, pos, -1, 0}); pc = in.x; break;
          case JMP: pc = in.x; break;
          case SAVE:
            stack.push_back({0, 0, in.x, caps[static_cast<std::size_t>(in.x)]});
            caps[static_cast<std::size_t>(in.x)] = static_cast<int>(pos);
            ++pc;
            break;
          case BOL: if (pos == 0 || (prog.multiline && s[pos - 1] == '\n')) ++pc; else fail = true; break;
          case EOL: if (pos == n || (prog.multiline && s[pos] == '\n')) ++pc; else fail = true; break;
          case WB: if (is_word_byte(s, pos, true) != is_word_byte(s, pos, false)) ++pc; else fail = true; break;
          case NWB: if (is_word_byte(s, pos, true) == is_word_byte(s, pos, false)) ++pc; else fail = true; break;
          case MATCH:
            if (full && pos != n) { fail = true; break; }
            if (pos == start && start == no_empty_at) { fail = true; break; }
            return true;
        }
        if (fail) break;
      }
    }
    return false;
  }

  // Leftmost match at or after byte `from`; on success caps holds the groups.
  bool search(std::size_t from) {
    if (too_big) return false;
    for (std::size_t pos = from; pos <= s.size();) {
      if (run(pos, false)) return true;
      if (pos >= s.size()) break;
      cp_t c;
      pos += decode(s, pos, c);
    }
    return false;
  }
  std::string_view group(int g) const {
    const int a = caps[static_cast<std::size_t>(2 * g)], b = caps[static_cast<std::size_t>(2 * g + 1)];
    if (a < 0 || b < 0 || b < a) return {};
    return s.substr(static_cast<std::size_t>(a), static_cast<std::size_t>(b - a));
  }
  bool group_set(int g) const { return g < prog.ncap && caps[static_cast<std::size_t>(2 * g)] >= 0 && caps[static_cast<std::size_t>(2 * g + 1)] >= 0; }
};

// All successive matches (Python 3.7 semantics for empty matches). Calls f(matcher) for each.
template <class F>
inline void for_each_match(const Prog& prog, std::string_view s, F&& f) {
  Matcher m(prog, s);
  std::size_t pos = 0;
  while (pos <= s.size()) {
    m.reset();
    if (!m.search(pos)) break;
    const std::size_t b = static_cast<std::size_t>(m.caps[0]), e = static_cast<std::size_t>(m.caps[1]);
    if (!f(m)) break;
    pos = e;
    m.no_empty_at = (e == b) ? e : static_cast<std::size_t>(-1);
  }
}

inline std::string expand_replacement(std::string_view repl, const Matcher& m) {
  std::string out;
  for (std::size_t i = 0; i < repl.size(); ++i) {
    if (repl[i] == '$' && i + 1 < repl.size()) {
      const char d = repl[i + 1];
      if (d == '$') { out.push_back('$'); ++i; continue; }
      if (d >= '0' && d <= '9') {
        const int g = d - '0';
        if (g < m.prog.ncap) out.append(m.group(g));
        ++i;
        continue;
      }
    }
    out.push_back(repl[i]);
  }
  return out;
}

inline std::string replace_impl(std::string_view s, std::string_view pattern, std::string_view repl, bool first_only) {
  Prog prog;
  if (!compile(pattern, prog)) return std::string(s);
  std::string out;
  std::size_t last = 0;
  for_each_match(prog, s, [&](const Matcher& m) {
    const std::size_t b = static_cast<std::size_t>(m.caps[0]), e = static_cast<std::size_t>(m.caps[1]);
    out.append(s.substr(last, b - last));
    out.append(expand_replacement(repl, m));
    last = e;
    return !first_only;
  });
  out.append(s.substr(last));
  return out;
}

// Glob: * ? [set] [!set] [a-z] and \ escapes, over code points.
inline bool glob_cps(const std::vector<cp_t>& t, const std::vector<cp_t>& p, bool icase) {
  auto norm = [&](cp_t c) { return icase ? lower_cp(c) : c; };
  // returns true when pattern position pi (a '[') matches character c; sets next to the position after ']'
  auto set_match = [&](std::size_t pi, cp_t c, std::size_t& next) -> int {  // 1 match, 0 no match, -1 malformed
    std::size_t k = pi + 1;
    bool neg = false;
    if (k < p.size() && (p[k] == '!' || p[k] == '^')) { neg = true; ++k; }
    bool hit = false, first = true;
    while (true) {
      if (k >= p.size()) return -1;
      cp_t a = p[k];
      if (a == ']' && !first) break;
      first = false;
      if (a == '\\' && k + 1 < p.size()) a = p[++k];
      ++k;
      if (k + 1 < p.size() && p[k] == '-' && p[k + 1] != ']') {
        cp_t b = p[k + 1];
        k += 2;
        if (b == '\\' && k < p.size()) b = p[k++];
        if (norm(c) >= norm(a) && norm(c) <= norm(b)) hit = true;
        else if (icase && ((upper_cp(c) >= a && upper_cp(c) <= b) || (lower_cp(c) >= a && lower_cp(c) <= b))) hit = true;
      } else if (norm(a) == norm(c)) hit = true;
    }
    next = k + 1;
    return hit != neg;
  };
  std::size_t ti = 0, pi = 0, star_p = std::string::npos, star_t = 0;
  while (ti < t.size()) {
    if (pi < p.size() && p[pi] == '*') { star_p = pi++; star_t = ti; continue; }
    bool ok = false;
    std::size_t next_p = pi;
    if (pi < p.size()) {
      if (p[pi] == '?') { ok = true; next_p = pi + 1; }
      else if (p[pi] == '[') {
        std::size_t nx = 0;
        const int r = set_match(pi, t[ti], nx);
        if (r < 0) return false;
        ok = r == 1;
        next_p = nx;
      } else if (p[pi] == '\\' && pi + 1 < p.size()) { ok = norm(p[pi + 1]) == norm(t[ti]); next_p = pi + 2; }
      else { ok = norm(p[pi]) == norm(t[ti]); next_p = pi + 1; }
    }
    if (ok) { ++ti; pi = next_p; continue; }
    if (star_p == std::string::npos) return false;
    pi = star_p + 1;
    ti = ++star_t;
  }
  while (pi < p.size() && p[pi] == '*') ++pi;
  return pi == p.size();
}

}  // namespace detail::text::rx

// ---------------------------------------------------------------------------------------------- glob / LIKE

inline bool glob_match(std::string_view s, std::string_view pattern) {
  return detail::text::rx::glob_cps(detail::text::to_cps(s), detail::text::to_cps(pattern), false);
}
inline bool glob_match_ignore_case(std::string_view s, std::string_view pattern) {
  return detail::text::rx::glob_cps(detail::text::to_cps(s), detail::text::to_cps(pattern), true);
}
inline bool matches_any_glob(std::string_view s, std::span<const std::string> patterns) {
  for (const auto& p : patterns) if (glob_match(s, p)) return true;
  return false;
}
inline bool sql_like(std::string_view s, std::string_view pattern) {
  using namespace detail::text;
  const std::vector<cp_t> t = to_cps(s), p = to_cps(pattern);
  std::size_t ti = 0, pi = 0, star_p = std::string::npos, star_t = 0;
  while (ti < t.size()) {
    if (pi < p.size() && p[pi] == '%') { star_p = pi++; star_t = ti; continue; }
    if (pi < p.size() && (p[pi] == '_' || lower_cp(p[pi]) == lower_cp(t[ti]))) { ++ti; ++pi; continue; }
    if (star_p == std::string::npos) return false;
    pi = star_p + 1;
    ti = ++star_t;
  }
  while (pi < p.size() && p[pi] == '%') ++pi;
  return pi == p.size();
}

// ---------------------------------------------------------------------------------------------- regex

inline bool regex_valid(std::string_view pattern) {
  detail::text::rx::Prog prog;
  return detail::text::rx::compile(pattern, prog);
}
inline bool regex_match(std::string_view s, std::string_view pattern) {
  using namespace detail::text::rx;
  Prog prog;
  if (!compile(pattern, prog)) return false;
  Matcher m(prog, s);
  return m.run(0, true);
}
inline bool regex_search(std::string_view s, std::string_view pattern) {
  using namespace detail::text::rx;
  Prog prog;
  if (!compile(pattern, prog)) return false;
  Matcher m(prog, s);
  return m.search(0);
}
inline std::string regex_find(std::string_view s, std::string_view pattern) {
  using namespace detail::text::rx;
  Prog prog;
  if (!compile(pattern, prog)) return {};
  Matcher m(prog, s);
  return m.search(0) ? std::string(m.group(0)) : std::string();
}
inline std::int64_t regex_find_index(std::string_view s, std::string_view pattern) {
  using namespace detail::text::rx;
  Prog prog;
  if (!compile(pattern, prog)) return -1;
  Matcher m(prog, s);
  if (!m.search(0)) return -1;
  return detail::text::index_of_byte(s, static_cast<std::size_t>(m.caps[0]));
}
inline std::vector<std::string> regex_find_all(std::string_view s, std::string_view pattern) {
  using namespace detail::text::rx;
  std::vector<std::string> out;
  Prog prog;
  if (!compile(pattern, prog)) return out;
  for_each_match(prog, s, [&](const Matcher& m) { out.emplace_back(m.group(0)); return true; });
  return out;
}
inline std::int64_t regex_count(std::string_view s, std::string_view pattern) {
  using namespace detail::text::rx;
  std::int64_t n = 0;
  Prog prog;
  if (!compile(pattern, prog)) return 0;
  for_each_match(prog, s, [&](const Matcher&) { ++n; return true; });
  return n;
}
inline std::string regex_group(std::string_view s, std::string_view pattern, std::int64_t n) {
  using namespace detail::text::rx;
  Prog prog;
  if (n < 0 || !compile(pattern, prog) || n >= prog.ncap) return {};
  Matcher m(prog, s);
  return m.search(0) ? std::string(m.group(static_cast<int>(n))) : std::string();
}
inline std::vector<std::string> regex_groups(std::string_view s, std::string_view pattern) {
  using namespace detail::text::rx;
  std::vector<std::string> out;
  Prog prog;
  if (!compile(pattern, prog)) return out;
  Matcher m(prog, s);
  if (!m.search(0)) return out;
  for (int g = 1; g < prog.ncap; ++g) out.emplace_back(m.group(g));
  return out;
}
inline std::string regex_replace(std::string_view s, std::string_view pattern, std::string_view replacement) {
  return detail::text::rx::replace_impl(s, pattern, replacement, false);
}
inline std::string regex_replace_first(std::string_view s, std::string_view pattern, std::string_view replacement) {
  return detail::text::rx::replace_impl(s, pattern, replacement, true);
}
inline std::vector<std::string> regex_split(std::string_view s, std::string_view pattern) {
  using namespace detail::text::rx;
  std::vector<std::string> out;
  Prog prog;
  if (!compile(pattern, prog)) { out.emplace_back(s); return out; }
  std::size_t last = 0;
  for_each_match(prog, s, [&](const Matcher& m) {
    const std::size_t b = static_cast<std::size_t>(m.caps[0]), e = static_cast<std::size_t>(m.caps[1]);
    if (e == b) return true;
    out.emplace_back(s.substr(last, b - last));
    last = e;
    return true;
  });
  out.emplace_back(s.substr(last));
  return out;
}
inline std::string regex_escape(std::string_view s) {
  std::string out;
  for (char ch : s) {
    if (std::string_view("\\.^$|?*+()[]{}-").find(ch) != std::string_view::npos) out.push_back('\\');
    out.push_back(ch);
  }
  return out;
}

}  // namespace scrub::math

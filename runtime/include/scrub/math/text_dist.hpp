// Text similarity and phonetics: edit distances, Jaro/Jaro-Winkler, bigram Dice, longest common
// subsequence/substring, n-grams, Soundex, a simplified Metaphone and fuzzy lookup. Distances count Unicode
// code points. Quadratic algorithms return -1 (or NaN for float results) beyond a work cap, documented per function.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "../core.hpp"
#include "text_ops.hpp"

namespace scrub::math {
namespace detail::text {

inline constexpr std::uint64_t kDpCap = std::uint64_t(1) << 36;     // max m*n for O(1)-memory DP
inline constexpr std::uint64_t kDpMatrixCap = std::uint64_t(1) << 24;  // max m*n for full-matrix DP

inline std::int64_t lev(const std::vector<cp_t>& a, const std::vector<cp_t>& b) {
  const std::size_t m = a.size(), n = b.size();
  if (m == 0) return static_cast<std::int64_t>(n);
  if (n == 0) return static_cast<std::int64_t>(m);
  std::vector<std::int64_t> prev(n + 1), cur(n + 1);
  for (std::size_t j = 0; j <= n; ++j) prev[j] = static_cast<std::int64_t>(j);
  for (std::size_t i = 1; i <= m; ++i) {
    cur[0] = static_cast<std::int64_t>(i);
    for (std::size_t j = 1; j <= n; ++j) {
      const std::int64_t sub = prev[j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1);
      cur[j] = std::min({sub, prev[j] + 1, cur[j - 1] + 1});
    }
    std::swap(prev, cur);
  }
  return prev[n];
}

inline double jaro_cps(const std::vector<cp_t>& a, const std::vector<cp_t>& b) {
  const std::size_t m = a.size(), n = b.size();
  if (m == 0 && n == 0) return 1.0;
  if (m == 0 || n == 0) return 0.0;
  const std::size_t span = std::max(m, n) / 2;
  const std::size_t window = span > 0 ? span - 1 : 0;
  std::vector<char> am(m, 0), bm(n, 0);
  std::size_t matches = 0;
  for (std::size_t i = 0; i < m; ++i) {
    const std::size_t lo = i > window ? i - window : 0;
    const std::size_t hi = std::min(n, i + window + 1);
    for (std::size_t j = lo; j < hi; ++j) {
      if (!bm[j] && a[i] == b[j]) { am[i] = bm[j] = 1; ++matches; break; }
    }
  }
  if (matches == 0) return 0.0;
  std::size_t k = 0, trans = 0;
  for (std::size_t i = 0; i < m; ++i) {
    if (!am[i]) continue;
    while (!bm[k]) ++k;
    if (a[i] != b[k]) ++trans;
    ++k;
  }
  const double mm = static_cast<double>(matches);
  return (mm / static_cast<double>(m) + mm / static_cast<double>(n) + (mm - static_cast<double>(trans) / 2.0) / mm) / 3.0;
}

inline std::vector<std::pair<cp_t, cp_t>> bigrams(const std::vector<cp_t>& v) {
  std::vector<std::pair<cp_t, cp_t>> out;
  for (std::size_t i = 0; i + 1 < v.size(); ++i) out.emplace_back(v[i], v[i + 1]);
  return out;
}

inline int soundex_code(char c) {
  switch (c) {
    case 'B': case 'F': case 'P': case 'V': return 1;
    case 'C': case 'G': case 'J': case 'K': case 'Q': case 'S': case 'X': case 'Z': return 2;
    case 'D': case 'T': return 3;
    case 'L': return 4;
    case 'M': case 'N': return 5;
    case 'R': return 6;
    default: return 0;  // vowels and Y
  }
}
inline bool is_vowel_letter(char c) { return c == 'A' || c == 'E' || c == 'I' || c == 'O' || c == 'U'; }

// Letters A-Z of the accent-stripped, upper-cased text.
inline std::string ascii_letters_upper(std::string_view s) {
  std::string out;
  for (char ch : remove_accents(s)) {
    if (ch >= 'a' && ch <= 'z') out.push_back(static_cast<char>(ch - 32));
    else if (ch >= 'A' && ch <= 'Z') out.push_back(ch);
  }
  return out;
}

}  // namespace detail::text

// ---------------------------------------------------------------------------------------------- edit distances

inline std::int64_t levenshtein(std::string_view a, std::string_view b) {
  using namespace detail::text;
  const auto x = to_cps(a), y = to_cps(b);
  if (static_cast<std::uint64_t>(x.size()) * y.size() > kDpCap) return -1;
  return lev(x, y);
}
inline std::int64_t osa_distance(std::string_view a, std::string_view b) {
  using namespace detail::text;
  const auto x = to_cps(a), y = to_cps(b);
  const std::size_t m = x.size(), n = y.size();
  if (static_cast<std::uint64_t>(m) * n > kDpCap) return -1;
  std::vector<std::int64_t> r0(n + 1), r1(n + 1), r2(n + 1);
  for (std::size_t j = 0; j <= n; ++j) r1[j] = static_cast<std::int64_t>(j);
  for (std::size_t i = 1; i <= m; ++i) {
    r2[0] = static_cast<std::int64_t>(i);
    for (std::size_t j = 1; j <= n; ++j) {
      std::int64_t v = std::min({r1[j] + 1, r2[j - 1] + 1, r1[j - 1] + (x[i - 1] == y[j - 1] ? 0 : 1)});
      if (i > 1 && j > 1 && x[i - 1] == y[j - 2] && x[i - 2] == y[j - 1]) v = std::min(v, r0[j - 2] + 1);
      r2[j] = v;
    }
    r0.swap(r1);
    r1.swap(r2);
  }
  return r1[n];
}
inline std::int64_t damerau_levenshtein(std::string_view a, std::string_view b) {
  using namespace detail::text;
  const auto x = to_cps(a), y = to_cps(b);
  const std::size_t m = x.size(), n = y.size();
  if (m == 0) return static_cast<std::int64_t>(n);
  if (n == 0) return static_cast<std::int64_t>(m);
  if (static_cast<std::uint64_t>(m) * n > kDpMatrixCap) return -1;
  std::vector<cp_t> alpha(x);
  alpha.insert(alpha.end(), y.begin(), y.end());
  std::sort(alpha.begin(), alpha.end());
  alpha.erase(std::unique(alpha.begin(), alpha.end()), alpha.end());
  auto id = [&](cp_t c) { return static_cast<std::size_t>(std::lower_bound(alpha.begin(), alpha.end(), c) - alpha.begin()); };
  const std::int64_t maxd = static_cast<std::int64_t>(m + n);
  const std::size_t w = n + 2;
  std::vector<std::int64_t> d((m + 2) * w);
  auto D = [&](std::size_t i, std::size_t j) -> std::int64_t& { return d[i * w + j]; };  // shifted by one
  D(0, 0) = maxd;
  for (std::size_t i = 0; i <= m; ++i) { D(i + 1, 0) = maxd; D(i + 1, 1) = static_cast<std::int64_t>(i); }
  for (std::size_t j = 0; j <= n; ++j) { D(0, j + 1) = maxd; D(1, j + 1) = static_cast<std::int64_t>(j); }
  std::vector<std::size_t> da(alpha.size(), 0);
  for (std::size_t i = 1; i <= m; ++i) {
    std::size_t db = 0;
    for (std::size_t j = 1; j <= n; ++j) {
      const std::size_t k = da[id(y[j - 1])], l = db;
      std::int64_t cost = 1;
      if (x[i - 1] == y[j - 1]) { cost = 0; db = j; }
      const std::int64_t trans = D(k, l) + static_cast<std::int64_t>(i - k - 1) + 1 + static_cast<std::int64_t>(j - l - 1);
      D(i + 1, j + 1) = std::min({D(i, j) + cost, D(i + 1, j) + 1, D(i, j + 1) + 1, trans});
    }
    da[id(x[i - 1])] = i;
  }
  return D(m + 1, n + 1);
}
inline std::int64_t hamming_text(std::string_view a, std::string_view b) {
  using namespace detail::text;
  const auto x = to_cps(a), y = to_cps(b);
  if (x.size() != y.size()) return -1;
  std::int64_t d = 0;
  for (std::size_t i = 0; i < x.size(); ++i) d += x[i] != y[i];
  return d;
}
inline double similarity_ratio(std::string_view a, std::string_view b) {
  using namespace detail::text;
  const auto x = to_cps(a), y = to_cps(b);
  const std::size_t mx = std::max(x.size(), y.size());
  if (mx == 0) return 1.0;
  if (static_cast<std::uint64_t>(x.size()) * y.size() > kDpCap) return NaN;
  return 1.0 - static_cast<double>(lev(x, y)) / static_cast<double>(mx);
}
inline double jaro(std::string_view a, std::string_view b) { return detail::text::jaro_cps(detail::text::to_cps(a), detail::text::to_cps(b)); }
inline double jaro_winkler(std::string_view a, std::string_view b, double prefix_scale = 0.1) {
  using namespace detail::text;
  if (!(prefix_scale >= 0.0 && prefix_scale <= 0.25)) return NaN;
  const auto x = to_cps(a), y = to_cps(b);
  const double j = jaro_cps(x, y);
  if (j <= 0.7) return j;
  std::size_t l = 0;
  while (l < 4 && l < x.size() && l < y.size() && x[l] == y[l]) ++l;
  return j + static_cast<double>(l) * prefix_scale * (1.0 - j);
}
inline double dice_coefficient(std::string_view a, std::string_view b) {
  using namespace detail::text;
  const auto x = to_cps(a), y = to_cps(b);
  if (x.size() < 2 || y.size() < 2) return x == y ? 1.0 : 0.0;
  auto ba = bigrams(x), bb = bigrams(y);
  const double total = static_cast<double>(ba.size() + bb.size());
  std::sort(ba.begin(), ba.end());
  std::sort(bb.begin(), bb.end());
  std::size_t i = 0, j = 0, common = 0;
  while (i < ba.size() && j < bb.size()) {
    if (ba[i] == bb[j]) { ++common; ++i; ++j; }
    else if (ba[i] < bb[j]) ++i;
    else ++j;
  }
  return 2.0 * static_cast<double>(common) / total;
}
inline std::int64_t lcs_length(std::string_view a, std::string_view b) {
  using namespace detail::text;
  const auto x = to_cps(a), y = to_cps(b);
  if (static_cast<std::uint64_t>(x.size()) * y.size() > kDpCap) return -1;
  std::vector<std::int64_t> prev(y.size() + 1, 0), cur(y.size() + 1, 0);
  for (std::size_t i = 1; i <= x.size(); ++i) {
    for (std::size_t j = 1; j <= y.size(); ++j)
      cur[j] = x[i - 1] == y[j - 1] ? prev[j - 1] + 1 : std::max(prev[j], cur[j - 1]);
    std::swap(prev, cur);
  }
  return prev[y.size()];
}
inline std::string longest_common_substring(std::string_view a, std::string_view b) {
  using namespace detail::text;
  const auto x = to_cps(a), y = to_cps(b);
  if (static_cast<std::uint64_t>(x.size()) * y.size() > kDpCap) return {};
  std::vector<std::size_t> prev(y.size() + 1, 0), cur(y.size() + 1, 0);
  std::size_t best = 0, end = 0;
  for (std::size_t i = 1; i <= x.size(); ++i) {
    for (std::size_t j = 1; j <= y.size(); ++j) {
      cur[j] = x[i - 1] == y[j - 1] ? prev[j - 1] + 1 : 0;
      if (cur[j] > best) { best = cur[j]; end = i; }
    }
    std::swap(prev, cur);
  }
  return from_cps(x.data() + (end - best), x.data() + end);
}
inline std::string common_prefix(std::string_view a, std::string_view b) {
  using namespace detail::text;
  const auto x = to_cps(a), y = to_cps(b);
  std::size_t k = 0;
  while (k < x.size() && k < y.size() && x[k] == y[k]) ++k;
  return from_cps(x.data(), x.data() + k);
}
inline std::string common_suffix(std::string_view a, std::string_view b) {
  using namespace detail::text;
  const auto x = to_cps(a), y = to_cps(b);
  std::size_t k = 0;
  while (k < x.size() && k < y.size() && x[x.size() - 1 - k] == y[y.size() - 1 - k]) ++k;
  return from_cps(x.data() + (x.size() - k), x.data() + x.size());
}
inline std::vector<std::string> ngrams(std::string_view s, std::int64_t n) {
  using namespace detail::text;
  std::vector<std::string> out;
  const auto v = to_cps(s);
  if (n < 1 || static_cast<std::uint64_t>(n) > v.size()) return out;
  const std::size_t k = static_cast<std::size_t>(n);
  for (std::size_t i = 0; i + k <= v.size(); ++i) out.push_back(from_cps(v.data() + i, v.data() + i + k));
  return out;
}
inline std::vector<std::string> word_ngrams(std::string_view s, std::int64_t n) {
  std::vector<std::string> out;
  const auto w = detail::text::split_ws(s);
  if (n < 1 || static_cast<std::uint64_t>(n) > w.size()) return out;
  const std::size_t k = static_cast<std::size_t>(n);
  for (std::size_t i = 0; i + k <= w.size(); ++i) {
    std::string g;
    for (std::size_t j = 0; j < k; ++j) { if (j) g.push_back(' '); g += w[i + j]; }
    out.push_back(std::move(g));
  }
  return out;
}

// ---------------------------------------------------------------------------------------------- phonetics

inline std::string soundex(std::string_view s) {
  using namespace detail::text;
  const std::string w = ascii_letters_upper(s);
  if (w.empty()) return {};
  std::string out(1, w[0]);
  int prev = soundex_code(w[0]);
  for (std::size_t i = 1; i < w.size() && out.size() < 4; ++i) {
    const char c = w[i];
    if (c == 'H' || c == 'W') continue;  // do not separate equal codes
    const int code = soundex_code(c);
    if (code != 0 && code != prev) out.push_back(static_cast<char>('0' + code));
    prev = code;
  }
  while (out.size() < 4) out.push_back('0');
  return out;
}
inline std::string metaphone_lite(std::string_view s) {
  using namespace detail::text;
  const std::string w = ascii_letters_upper(s);
  const std::size_t n = w.size();
  std::string out;
  if (n == 0) return out;
  auto at = [&](std::size_t i) -> char { return i < n ? w[i] : '\0'; };
  std::size_t i = 0;
  switch (w[0]) {
    case 'A': if (at(1) == 'E') { out.push_back('E'); i = 2; } else { out.push_back('A'); i = 1; } break;
    case 'G': case 'K': case 'P': if (at(1) == 'N') { out.push_back('N'); i = 2; } break;
    case 'W':
      if (at(1) == 'R') { out.push_back('R'); i = 2; }
      else if (at(1) == 'H' || is_vowel_letter(at(1))) { out.push_back('W'); i = 2; }
      break;
    case 'X': out.push_back('S'); i = 1; break;
    case 'E': case 'I': case 'O': case 'U': out.push_back(w[0]); i = 1; break;
    default: break;
  }
  for (; i < n; ++i) {
    const char c = w[i], nx = at(i + 1), af = at(i + 2), pv = i > 0 ? w[i - 1] : '\0';
    if (c == pv && c != 'C') continue;
    switch (c) {
      case 'B': if (!(pv == 'M' && i + 1 == n)) out.push_back('B'); break;
      case 'C':
        if (nx == 'I' || nx == 'E' || nx == 'Y') {
          if (nx == 'I' && af == 'A') out.push_back('X');
          else if (pv != 'S') out.push_back('S');
        } else if (nx == 'H') {
          out.push_back((af == 'R' || pv == 'S') ? 'K' : 'X');
          ++i;
        } else out.push_back('K');
        break;
      case 'D':
        if (nx == 'G' && (af == 'E' || af == 'I' || af == 'Y')) { out.push_back('J'); i += 2; }
        else out.push_back('T');
        break;
      case 'G':
        if (nx == 'H') {
          if (is_vowel_letter(af)) out.push_back('K');
          ++i;
        } else if (nx == 'N') {
          if (!(i + 2 == n || (af == 'E' && at(i + 3) == 'D' && i + 4 == n))) out.push_back('K');
        } else if ((nx == 'I' || nx == 'E' || nx == 'Y') && pv != 'G') out.push_back('J');
        else out.push_back('K');
        break;
      case 'H':
        if (is_vowel_letter(nx) && !(pv == 'C' || pv == 'G' || pv == 'P' || pv == 'S' || pv == 'T')) out.push_back('H');
        break;
      case 'K': if (pv != 'C') out.push_back('K'); break;
      case 'P': if (nx == 'H') { out.push_back('F'); ++i; } else out.push_back('P'); break;
      case 'Q': out.push_back('K'); break;
      case 'S':
        if (nx == 'I' && (af == 'O' || af == 'A')) out.push_back('X');
        else if (nx == 'H') { out.push_back('X'); ++i; }
        else if (nx == 'C' && af == 'H') { out += "SK"; i += 2; }
        else out.push_back('S');
        break;
      case 'T':
        if (nx == 'I' && (af == 'O' || af == 'A')) out.push_back('X');
        else if (nx == 'H') { out.push_back('0'); ++i; }
        else if (!(nx == 'C' && af == 'H')) out.push_back('T');
        break;
      case 'V': out.push_back('F'); break;
      case 'W': case 'Y': if (is_vowel_letter(nx)) out.push_back(c); break;
      case 'X': out += "KS"; break;
      case 'Z': out.push_back('S'); break;
      case 'F': case 'J': case 'L': case 'M': case 'N': case 'R': out.push_back(c); break;
      default: break;  // vowels after the first letter are dropped
    }
  }
  return out;
}
inline bool sounds_like(std::string_view a, std::string_view b) {
  const std::string x = soundex(a);
  return !x.empty() && x == soundex(b);
}

// ---------------------------------------------------------------------------------------------- fuzzy lookup

inline std::int64_t closest_index(std::string_view query, std::span<const std::string> choices) {
  const std::string q = lower(query);
  std::int64_t best = -1;
  double best_score = -1.0;
  for (std::size_t i = 0; i < choices.size(); ++i) {
    const double sc = similarity_ratio(q, lower(choices[i]));
    if (sc > best_score) { best_score = sc; best = static_cast<std::int64_t>(i); }
  }
  return best;
}
inline std::string closest_match(std::string_view query, std::span<const std::string> choices) {
  const std::int64_t k = closest_index(query, choices);
  return k < 0 ? std::string() : choices[static_cast<std::size_t>(k)];
}
inline bool is_similar(std::string_view a, std::string_view b, double threshold = 0.8) {
  const double r = similarity_ratio(a, b);
  return !is_nan(r) && r >= threshold;
}

}  // namespace scrub::math

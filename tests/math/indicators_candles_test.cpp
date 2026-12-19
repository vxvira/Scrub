// Tests for indicators_candles.hpp: candlestick patterns
// Expected values (first/last valid index, sampled values, checksums) come from the independent numpy/plain-Python reference at the
// end of this file; the OHLCV input is generated here by the same 64-bit LCG the reference replays. Each stream case checks warm-up/NaN
// structure, values, stream_apply == row-by-row, reset(), declared memory, memory replay, NaN handling and a constant series.
#include <scrub/math/indicators_candles.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
#include "check.hpp"
using namespace scrub;
using namespace scrub::math;


namespace {

struct Data {
  int n = 0;
  std::vector<double> o, h, l, c, v, f;
  const std::vector<double>& col(char k) const {
    switch (k) { case 'o': return o; case 'h': return h; case 'l': return l; case 'c': return c; case 'v': return v; default: return f; }
  }
};

// OHLCV on a 0.25 tick grid from a 64-bit LCG (all values exact binary fractions); the Python reference replays the same generator.
Data make_data(int n, bool flat) {
  Data d; d.n = n;
  std::uint64_t st = 0x2545F4914F6CDD1DULL;
  auto rnd = [&]() -> long long { st = st * 6364136223846793005ULL + 1442695040888963407ULL; return static_cast<long long>(st >> 33); };
  const int drift[4] = {1, 0, -1, 0};
  long long cp = 400;
  for (int i = 0; i < n; ++i) {
    if (flat) {
      d.o.push_back(100.0); d.h.push_back(100.0); d.l.push_back(100.0); d.c.push_back(100.0); d.v.push_back(1000.0);
    } else {
      long long gap = rnd() % 3 - 1;
      long long step = rnd() % 9 - 4;
      if (rnd() % 2 == 0) step += drift[(i / 40) % 4];
      long long up = rnd() % 5, dn = rnd() % 5, vol = 1000 + (rnd() % 400) * 10;
      long long oo = cp + gap, cc = oo + step;
      long long hh = (oo > cc ? oo : cc) + up, ll = (oo < cc ? oo : cc) - dn;
      d.o.push_back(static_cast<double>(oo) * 0.25); d.h.push_back(static_cast<double>(hh) * 0.25);
      d.l.push_back(static_cast<double>(ll) * 0.25); d.c.push_back(static_cast<double>(cc) * 0.25);
      d.v.push_back(static_cast<double>(vol));
      cp = cc;
    }
    d.f.push_back(i % 37 == 0 ? 1.0 : 0.0);
  }
  return d;
}

struct Exp { int first, nvalid; double vfirst, mid[3], tail[4], s0, s1, s2, scale; };

bool close_to(double a, double b, double rel, double abs_) {
  if (a != a || b != b) return a != a && b != b;
  if (std::isinf(a) || std::isinf(b)) return a == b;
  return std::fabs(a - b) <= rel * std::fabs(b) + abs_;
}
bool same(double a, double b) { return (a != a && b != b) || a == b; }

void fail(const char* label, const char* what, int i, double got, double want) {
  ++scrub_test::failures();
  std::printf("  %s: %s[%d] = %.17g, expected %.17g\n", label, what, i, got, want);
}
#define OKCHK(c) (++scrub_test::checks(), (c))

void check_exp(const char* label, int comp, const std::vector<double>& a, const Exp& e) {
  char tag[64];
  std::snprintf(tag, sizeof tag, "out%d", comp);
  const int n = static_cast<int>(a.size());
  int first = -1, nvalid = 0;
  double s0 = 0.0, s1 = 0.0, s2 = 0.0;
  for (int i = 0; i < n; ++i) if (a[i] == a[i]) { if (first < 0) first = i; ++nvalid; s0 += a[i]; s1 += a[i] * (i + 1); s2 += a[i] * a[i]; }
  if (!OKCHK(first == e.first)) fail(label, "first_valid", comp, first, e.first);
  if (!OKCHK(nvalid == e.nvalid)) fail(label, "n_valid", comp, nvalid, e.nvalid);
  const double ta = 1e-11 * e.scale, tr = 1e-9;
  if (first >= 0 && !OKCHK(close_to(a[first], e.vfirst, tr, ta))) fail(label, tag, first, a[first], e.vfirst);
  const int mi[3] = {n / 4, n / 2, (3 * n) / 4};
  for (int k = 0; k < 3; ++k) if (!OKCHK(close_to(a[mi[k]], e.mid[k], tr, ta))) fail(label, tag, mi[k], a[mi[k]], e.mid[k]);
  for (int k = 0; k < 4; ++k) if (!OKCHK(close_to(a[n - 4 + k], e.tail[k], tr, ta))) fail(label, tag, n - 4 + k, a[n - 4 + k], e.tail[k]);
  if (!OKCHK(close_to(s0, e.s0, 1e-9, 1e-10 * e.scale * n))) fail(label, "sum", comp, s0, e.s0);
  if (!OKCHK(close_to(s1, e.s1, 1e-9, 1e-10 * e.scale * n * n))) fail(label, "wsum", comp, s1, e.s1);
  if (!OKCHK(close_to(s2, e.s2, 1e-9, 1e-10 * e.scale * e.scale * n))) fail(label, "sumsq", comp, s2, e.s2);
}

template <class S, std::size_t... I>
auto push_i(S& s, const std::array<const double*, S::inputs>& c, int i, std::index_sequence<I...>) { return s.push(c[I][i]...); }
template <class S, std::size_t... I>
auto apply_cols(const S& s, const std::array<const std::vector<double>*, S::inputs>& c, std::index_sequence<I...>) { return stream_apply(s, *c[I]...); }

template <class S> using Outs = std::array<std::vector<double>, stream_outputs<S>>;

template <class S>
Outs<S> run_rows(S& s, const std::array<const double*, S::inputs>& in, int n) {
  constexpr std::size_t K = stream_outputs<S>;
  Outs<S> out;
  for (auto& v : out) v.assign(static_cast<std::size_t>(n), NaN);
  for (int i = 0; i < n; ++i) {
    auto r = push_i(s, in, i, std::make_index_sequence<S::inputs>{});
    if constexpr (K == 1) out[0][static_cast<std::size_t>(i)] = r;
    else [&]<std::size_t... J>(std::index_sequence<J...>) { ((out[J][static_cast<std::size_t>(i)] = std::get<J>(r)), ...); }(std::make_index_sequence<K>{});
  }
  return out;
}

template <class S, class R>
Outs<S> collect(R&& r) {
  constexpr std::size_t K = stream_outputs<S>;
  Outs<S> o;
  if constexpr (K == 1) o[0] = r;
  else [&]<std::size_t... J>(std::index_sequence<J...>) { ((o[J] = std::get<J>(r)), ...); }(std::make_index_sequence<K>{});
  return o;
}

const double TOLM = 1e-9;

// pol: 'W' windowed (NaN row -> NaN output, outputs recover `memexp` rows later), 'w' windowed recovery only,
//      'R' recursive (NaN row -> NaN output and the row is skipped), '-' no NaN test.
template <class S>
void check(const char* label, const S& proto, const char* feed, char pol, long memexp, std::initializer_list<Exp> exps, const Data& D,
           std::initializer_list<Exp> flat_exps = {}) {
  constexpr std::size_t K = stream_outputs<S>;
  constexpr std::size_t NI = S::inputs;
  if (!OKCHK(std::strlen(feed) == NI)) { fail(label, "feed length", 0, 0, NI); return; }
  if (!OKCHK(exps.size() == K)) { fail(label, "output count", 0, 0, K); return; }
  std::array<const std::vector<double>*, NI> cols{};
  std::array<const double*, NI> in{};
  for (std::size_t j = 0; j < NI; ++j) { cols[j] = &D.col(feed[j]); in[j] = cols[j]->data(); }
  const int n = D.n;
  S s = proto; s.reset();
  Outs<S> a = run_rows(s, in, n);
  { int k = 0; for (const Exp& e : exps) { check_exp(label, k, a[k], e); ++k; } }
  // stream_apply equals row by row
  { Outs<S> sa = collect<S>(apply_cols(proto, cols, std::make_index_sequence<NI>{}));
    for (std::size_t k = 0; k < K; ++k) {
      if (!OKCHK(sa[k].size() == a[k].size())) { fail(label, "stream_apply size", 0, sa[k].size(), a[k].size()); continue; }
      for (int i = 0; i < n; ++i) if (!OKCHK(same(sa[k][i], a[k][i]))) { fail(label, "stream_apply", i, sa[k][i], a[k][i]); break; } } }
  // reset() restores the initial state
  { s.reset(); Outs<S> b = run_rows(s, in, n);
    for (std::size_t k = 0; k < K; ++k) for (int i = 0; i < n; ++i) if (!OKCHK(same(b[k][i], a[k][i]))) { fail(label, "after reset", i, b[k][i], a[k][i]); break; } }
  // declared memory
  if (!OKCHK(static_cast<long>(stream_memory(proto)) == memexp)) fail(label, "memory", 0, static_cast<double>(stream_memory(proto)), static_cast<double>(memexp));
  // replaying only the last `memory` rows into a fresh instance reproduces the output
  if (memexp > 0 && memexp <= n) {
    const int ends[3] = {n - 1, n / 2 + 13, n / 3 + 7};
    for (int e : ends) {
      if (e - memexp + 1 < 0) continue;
      S t = proto; t.reset();
      std::array<const double*, NI> in2{};
      for (std::size_t j = 0; j < NI; ++j) in2[j] = in[j] + (e - memexp + 1);
      Outs<S> m = run_rows(t, in2, static_cast<int>(memexp));
      for (std::size_t k = 0; k < K; ++k) if (!OKCHK(close_to(m[k].back(), a[k][e], TOLM, 1e-11 * 100.0 * (1.0 + std::fabs(a[k][e]))))) { fail(label, "memory replay", e, m[k].back(), a[k][e]); break; }
    }
  }
  // NaN input handling: inject a NaN into the first and into the last non-flag column
  if (pol != '-') {
    std::size_t last = NI - 1;
    while (last > 0 && feed[last] == 'f') --last;
    const std::size_t targets[2] = {0, last};
    for (int ti = 0; ti < (last == 0 ? 1 : 2); ++ti) {
      const std::size_t tc = targets[ti];
      const int kx = n / 2 + 3 * ti;
      std::vector<double> bad = *cols[tc]; bad[static_cast<std::size_t>(kx)] = NaN;
      std::array<const double*, NI> inb = in; inb[tc] = bad.data();
      S t = proto; t.reset();
      Outs<S> c = run_rows(t, inb, n);
      // a NaN in the lead column must give NaN at its own row; in a lagged column (e.g. close in true range) it surfaces within `memory` rows
      if (pol == 'R' || (pol == 'W' && ti == 0))
        for (std::size_t k = 0; k < K; ++k) if (!OKCHK(c[k][static_cast<std::size_t>(kx)] != c[k][static_cast<std::size_t>(kx)])) fail(label, "NaN row output", kx, c[k][kx], NaN);
      if (pol == 'W' && memexp > 0)
        for (std::size_t k = 0; k < K; ++k) {
          bool any = false;
          for (int i = kx; i < kx + static_cast<int>(memexp) && i < n; ++i) any = any || c[k][static_cast<std::size_t>(i)] != c[k][static_cast<std::size_t>(i)];
          if (!OKCHK(any)) fail(label, "NaN never surfaces", kx, 0, NaN);
        }
      if (pol == 'W' || pol == 'w') {
        if (memexp > 0) for (std::size_t k = 0; k < K; ++k) for (int i = kx + static_cast<int>(memexp); i < n; ++i)
          if (!OKCHK(close_to(c[k][i], a[k][i], TOLM, 1e-11 * 100.0 * (1.0 + std::fabs(a[k][i]))))) { fail(label, "NaN recovery", i, c[k][i], a[k][i]); break; }
      } else if (pol == 'R') {
        std::vector<std::vector<double>> dcols(NI);
        std::array<const double*, NI> ind{};
        for (std::size_t j = 0; j < NI; ++j) { dcols[j] = *cols[j]; dcols[j].erase(dcols[j].begin() + kx); ind[j] = dcols[j].data(); }
        S u = proto; u.reset();
        Outs<S> d = run_rows(u, ind, n - 1);
        for (std::size_t k = 0; k < K; ++k) for (int i = 0; i < n; ++i) {
          if (i == kx) continue;
          double want = i < kx ? a[k][i] : d[k][i - 1];
          if (!OKCHK(close_to(c[k][i], want, TOLM, 1e-11 * 100.0 * (1.0 + std::fabs(want))))) { fail(label, "NaN skip", i, c[k][i], want); break; }
        }
      }
    }
  }
  // constant series
  if (flat_exps.size() > 0) {
    static const Data F = make_data(80, true);
    std::array<const double*, NI> inf{};
    for (std::size_t j = 0; j < NI; ++j) inf[j] = F.col(feed[j]).data();
    S t = proto; t.reset();
    Outs<S> r = run_rows(t, inf, F.n);
    if (!OKCHK(flat_exps.size() == K)) { fail(label, "flat output count", 0, 0, K); return; }
    int k = 0;
    for (const Exp& e : flat_exps) { char fl[96]; std::snprintf(fl, sizeof fl, "%s [flat]", label); check_exp(fl, k, r[k], e); ++k; }
  }
}

}  // namespace

namespace {
Data make_literal() {
  Data d; d.n = 400;
  d.o = {103.5, 101.5, 100.5, 101.25, 101.25, 102.5, 104.5, 102.25, 100.5, 99.75, 101.5, 99.5, 100.0, 99.5, 100.25, 102.0, 100.0, 101.0, 100.75, 101.25, 105.0, 102.25, 102.5, 99.75, 100.25, 100.0, 101.25, 102.0, 101.0, 99.25, 98.75, 99.0, 100.25, 98.25, 98.5, 100.75, 101.25, 99.0, 99.5, 98.0, 99.25, 98.5, 97.5, 97.75, 99.0, 97.5, 97.25, 97.5, 97.75, 98.5, 98.0, 96.75, 96.25, 96.75, 98.25, 96.5, 97.75, 97.0, 95.75, 97.25, 102.5, 105.0, 105.25, 98.5, 96.0, 96.25, 96.0, 97.5, 97.5, 96.75, 100.25, 96.5, 97.0, 99.5, 97.25, 99.0, 97.75, 100.0, 99.0, 98.25, 99.0, 97.75, 99.0, 97.0, 97.5, 97.0, 97.0, 96.25, 97.0, 97.0, 97.5, 94.5, 96.75, 94.75, 96.0, 95.75, 96.75, 97.75, 96.0, 95.0, 102.5, 103.0, 103.75, 97.5, 96.0, 96.0, 97.25, 96.25, 97.0, 97.25, 97.75, 97.25, 96.5, 98.5, 98.75, 99.5, 99.0, 97.5, 97.5, 96.75, 96.75, 97.5, 98.0, 99.5, 98.75, 100.25, 97.25, 97.25, 96.75, 97.5, 98.0, 98.5, 99.0, 97.75, 97.25, 97.25, 99.25, 99.75, 98.0, 96.5, 106.0, 105.25, 104.5, 96.5, 96.5, 95.75, 95.5, 97.5, 96.5, 96.75, 98.5, 97.25, 95.75, 96.5, 94.5, 95.5, 94.5, 95.75, 98.5, 97.75, 95.25, 95.25, 95.25, 95.0, 95.0, 97.5, 94.25, 94.25, 94.5, 96.25, 95.75, 95.75, 96.25, 95.75, 95.5, 95.75, 96.25, 96.75, 97.5, 96.75, 105.0, 102.5, 99.5, 99.0, 100.5, 100.0, 102.0, 100.25, 101.25, 99.25, 102.0, 98.75, 99.0, 98.75, 100.0, 99.75, 99.0, 100.0, 98.75, 97.25, 96.75, 97.25, 97.0, 98.25, 96.25, 96.0, 95.25, 95.75, 96.0, 97.5, 97.0, 96.25, 97.25, 98.25, 97.75, 99.75, 101.0, 99.75, 101.0, 99.75, 103.0, 105.5, 98.75, 100.25, 100.0, 101.0, 100.25, 101.0, 100.0, 101.5, 101.25, 100.75, 103.25, 101.75, 101.25, 102.0, 102.0, 101.0, 101.25, 102.25, 101.25, 101.75, 102.5, 105.25, 105.25, 106.25, 106.75, 103.25, 103.5, 105.5, 104.5, 105.0, 104.5, 105.0, 107.25, 104.25, 103.5, 103.75, 104.25, 104.75, 103.75, 102.75, 104.5, 105.5, 104.0, 106.25, 104.0, 103.75, 103.75, 102.75, 105.25, 102.5, 102.75, 100.75, 101.0, 101.25, 100.25, 102.75, 101.0, 101.0, 101.5, 103.5, 101.25, 101.0, 101.25, 102.25, 102.0, 101.5, 103.0, 103.0, 101.25, 102.25, 103.0, 101.5, 101.25, 100.25, 101.25, 104.0, 102.0, 101.25, 103.0, 104.0, 99.75, 99.5, 99.0, 101.75, 98.75, 98.75, 99.5, 99.0, 99.25, 99.0, 98.5, 98.5, 101.75, 100.0, 98.75, 99.0, 99.25, 100.0, 100.25, 101.5, 103.0, 101.25, 103.5, 103.0, 103.5, 102.75, 102.25, 101.5, 101.0, 101.0, 100.75, 101.0, 100.5, 100.75, 102.0, 101.25, 101.5, 101.75, 105.0, 103.0, 102.5, 104.25, 106.0, 103.5, 105.25, 105.0, 103.75, 104.0, 104.5, 103.0, 104.25, 105.5, 106.0, 104.75, 103.5, 106.5, 105.25, 103.75, 103.5, 105.25, 104.0, 105.75, 102.5, 103.0, 103.75, 105.5, 106.75, 105.25, 102.5, 104.5, 107.25, 106.25, 104.75, 105.5, 105.75, 105.0, 104.5, 107.25, 104.25, 106.75, 106.0, 105.25, 105.25, 104.5, 104.5, 104.75, 103.75, 104.5, 106.0, 104.75, 105.75, 108.5, 106.0, 109.0, 107.25, 107.5, 108.25, 105.75};
  d.h = {103.5, 104.0, 102.0, 101.75, 103.0, 103.5, 104.5, 102.75, 102.75, 101.25, 101.5, 100.25, 100.25, 100.5, 100.75, 102.0, 100.5, 102.0, 101.0, 101.25, 105.25, 102.625, 104.25, 99.75, 100.75, 101.5, 101.25, 102.0, 101.5, 99.25, 100.5, 99.0, 100.75, 100.75, 100.25, 100.75, 101.25, 101.25, 99.5, 99.75, 99.25, 99.75, 100.5, 99.5, 100.5, 99.25, 99.5, 98.0, 98.5, 98.75, 98.25, 96.75, 98.75, 98.75, 98.5, 99.5, 98.0, 97.0, 97.25, 98.0, 105.0, 105.5, 105.25, 98.5, 96.75, 96.25, 97.75, 98.0, 98.0, 98.25, 100.25, 99.25, 97.25, 99.5, 97.75, 99.75, 99.0, 100.5, 99.0, 101.25, 99.75, 100.0, 99.0, 100.0, 98.25, 98.5, 97.5, 97.25, 97.25, 97.0, 97.5, 95.25, 96.75, 96.0, 96.0, 96.25, 99.0, 98.75, 96.0, 95.5, 103.875, 104.875, 106.125, 97.5, 96.25, 96.25, 97.25, 98.25, 97.0, 98.25, 97.75, 99.25, 97.0, 98.75, 98.75, 99.5, 99.75, 97.5, 100.0, 99.0, 98.25, 99.0, 99.0, 100.25, 100.5, 100.25, 98.75, 97.5, 99.5, 99.5, 98.75, 98.75, 99.0, 98.75, 98.0, 99.25, 99.5, 99.75, 98.0, 96.75, 106.125, 105.375, 104.625, 96.75, 97.0, 96.25, 96.0, 97.75, 96.5, 97.25, 98.5, 97.25, 95.75, 96.5, 97.25, 95.5, 95.0, 97.0, 98.5, 97.75, 97.25, 97.25, 95.25, 95.5, 97.5, 97.5, 95.0, 95.25, 96.75, 97.0, 98.25, 97.0, 97.25, 97.25, 96.0, 96.25, 97.75, 98.0, 97.5, 97.0, 105.25, 104.5, 99.5, 100.75, 102.0, 100.25, 102.0, 100.5, 101.25, 99.75, 102.0, 101.75, 100.0, 99.5, 100.0, 100.0, 99.5, 100.0, 100.25, 100.0, 97.0, 98.75, 97.0, 99.25, 97.25, 96.0, 97.75, 96.25, 96.0, 97.5, 97.0, 96.25, 99.5, 98.75, 99.75, 99.75, 101.0, 100.75, 101.0, 100.0, 105.25, 105.625, 101.0, 100.5, 101.25, 102.25, 102.0, 102.0, 100.25, 102.25, 104.0, 103.25, 103.25, 104.0, 101.5, 103.25, 104.25, 101.0, 104.0, 102.25, 101.75, 104.75, 105.25, 105.5, 105.25, 106.25, 106.75, 103.5, 106.5, 106.75, 107.25, 107.0, 104.75, 105.75, 107.75, 104.5, 106.0, 104.25, 104.25, 105.5, 103.875, 104.25, 106.5, 105.75, 106.25, 106.25, 104.75, 105.0, 106.25, 104.0, 105.25, 103.0, 102.75, 102.25, 101.0, 101.5, 100.75, 102.75, 101.0, 102.25, 103.75, 103.5, 101.5, 102.75, 103.5, 102.25, 102.5, 101.75, 105.0, 103.5, 103.0, 103.75, 103.0, 101.75, 101.25, 101.25, 103.25, 104.0, 103.0, 101.5, 104.0, 104.25, 101.25, 99.5, 100.5, 101.75, 99.75, 101.75, 100.25, 101.75, 100.25, 101.0, 98.5, 99.25, 101.75, 100.0, 101.75, 99.75, 99.5, 100.5, 101.75, 101.5, 103.25, 103.0, 103.5, 103.0, 105.0, 102.75, 102.5, 104.25, 102.25, 102.25, 101.5, 102.0, 100.5, 100.75, 102.5, 103.5, 103.0, 104.0, 105.125, 104.625, 104.25, 105.75, 106.0, 104.25, 105.25, 105.0, 104.75, 104.5, 106.0, 104.25, 104.25, 106.25, 106.25, 105.0, 106.5, 106.5, 105.25, 106.25, 105.75, 105.25, 104.0, 106.0, 103.5, 103.0, 106.0, 106.25, 106.75, 105.5, 105.125, 104.75, 107.25, 107.75, 105.5, 107.0, 105.75, 106.25, 105.75, 107.25, 105.75, 107.5, 106.25, 105.5, 106.25, 104.5, 105.0, 105.0, 105.5, 104.75, 106.0, 105.0, 106.0, 108.5, 108.25, 109.0, 107.5, 108.25, 108.25, 107.5};
  d.l = {100.75, 101.0, 100.5, 101.25, 101.25, 102.0, 101.5, 101.25, 100.5, 99.75, 99.5, 99.5, 100.0, 99.5, 99.0, 99.5, 100.0, 100.5, 100.75, 100.25, 102.5, 102.0, 102.375, 99.0, 99.25, 100.0, 100.75, 100.0, 99.5, 98.75, 98.75, 98.75, 99.0, 98.25, 98.5, 99.25, 98.5, 99.0, 98.5, 98.0, 98.75, 98.25, 97.5, 97.75, 98.0, 97.25, 97.0, 97.5, 97.25, 97.0, 97.0, 96.25, 96.25, 96.75, 96.75, 96.5, 96.0, 96.0, 95.75, 96.25, 102.25, 104.875, 103.0, 95.5, 96.0, 96.0, 96.0, 96.5, 96.25, 96.75, 97.25, 96.5, 97.0, 96.5, 97.25, 98.0, 97.75, 98.5, 97.75, 98.25, 98.0, 97.75, 97.25, 97.0, 97.5, 97.0, 96.5, 95.75, 96.5, 95.75, 95.25, 94.5, 95.0, 94.5, 95.0, 95.5, 96.0, 95.75, 95.0, 95.0, 102.375, 102.875, 103.625, 95.25, 95.75, 95.75, 95.25, 95.5, 95.0, 95.75, 96.5, 97.25, 96.5, 97.25, 97.75, 98.25, 97.5, 96.75, 97.5, 96.75, 96.75, 97.5, 98.0, 98.0, 97.75, 97.75, 97.25, 97.0, 96.75, 96.5, 96.25, 95.75, 96.0, 96.0, 96.5, 97.25, 96.75, 97.5, 96.75, 96.0, 103.625, 102.875, 102.125, 96.0, 95.75, 95.75, 95.5, 96.25, 95.75, 96.0, 95.5, 95.5, 95.5, 94.75, 94.5, 94.75, 94.5, 95.0, 95.5, 95.25, 95.25, 94.5, 94.75, 95.0, 94.5, 94.5, 94.0, 93.75, 94.5, 95.25, 95.75, 95.75, 96.25, 95.5, 95.5, 95.75, 96.25, 96.25, 96.0, 96.75, 102.75, 102.5, 98.25, 99.0, 99.5, 99.25, 99.0, 99.5, 99.25, 99.25, 99.0, 98.75, 99.0, 98.75, 98.75, 99.0, 99.0, 98.75, 98.0, 97.25, 96.5, 96.5, 95.75, 96.5, 96.25, 95.5, 94.75, 95.0, 95.75, 95.25, 95.25, 95.75, 96.5, 96.75, 97.0, 97.75, 98.5, 97.75, 98.25, 98.0, 102.75, 103.5, 98.5, 99.0, 99.5, 99.5, 100.25, 99.75, 100.0, 100.5, 101.25, 100.75, 101.0, 101.5, 101.25, 101.25, 101.25, 100.5, 101.25, 101.0, 101.0, 101.75, 102.5, 103.0, 103.5, 103.5, 104.0, 103.25, 103.5, 103.75, 104.5, 104.0, 103.5, 104.25, 105.0, 104.25, 103.5, 103.75, 104.0, 103.5, 102.75, 102.625, 104.5, 104.0, 104.0, 103.75, 104.0, 103.25, 103.25, 102.75, 102.25, 101.75, 101.0, 100.75, 100.75, 100.75, 100.25, 99.75, 100.0, 100.75, 101.0, 101.0, 101.25, 101.0, 101.25, 101.75, 102.0, 101.5, 102.0, 101.75, 101.25, 102.0, 102.25, 101.5, 100.75, 100.25, 101.0, 101.5, 101.75, 101.25, 102.75, 102.75, 99.75, 99.0, 99.0, 98.75, 98.0, 98.75, 98.75, 98.75, 99.25, 99.0, 98.25, 98.5, 99.0, 99.25, 98.75, 98.5, 99.25, 100.0, 100.25, 100.25, 100.5, 101.25, 102.0, 102.5, 102.25, 102.5, 102.25, 101.5, 101.0, 101.0, 100.75, 101.0, 100.25, 100.25, 100.25, 100.75, 101.0, 101.75, 102.375, 102.875, 102.5, 103.0, 103.0, 103.0, 102.75, 103.0, 103.75, 104.0, 103.25, 103.0, 103.0, 103.75, 104.5, 104.0, 103.5, 104.0, 103.75, 103.75, 103.5, 104.25, 103.5, 103.0, 102.5, 102.75, 103.5, 104.0, 104.75, 105.25, 102.375, 102.75, 105.75, 105.25, 104.75, 105.5, 105.5, 105.0, 104.5, 104.25, 104.25, 105.0, 104.75, 104.0, 104.5, 103.75, 104.5, 104.0, 103.75, 104.5, 104.25, 104.75, 105.5, 106.0, 106.0, 106.25, 106.75, 106.75, 106.5, 105.75};
  d.c = {103.5, 101.0, 100.75, 101.5, 103.0, 103.5, 104.5, 102.75, 102.75, 101.25, 101.5, 99.5, 100.0, 100.5, 99.75, 102.0, 100.0, 101.5, 101.0, 100.25, 102.75, 102.5, 104.25, 99.5, 100.25, 100.5, 100.75, 102.0, 99.5, 98.75, 98.75, 98.75, 99.75, 100.5, 100.25, 99.25, 98.5, 99.25, 99.25, 99.25, 98.75, 99.5, 100.5, 97.75, 98.0, 99.25, 99.5, 97.5, 97.75, 98.5, 97.0, 96.25, 98.0, 98.75, 98.5, 97.75, 97.0, 97.0, 97.25, 98.0, 104.75, 105.25, 103.25, 96.75, 96.0, 96.0, 97.75, 98.0, 96.25, 98.25, 97.25, 96.5, 97.0, 99.5, 97.75, 98.25, 98.25, 100.5, 98.75, 99.25, 98.25, 97.75, 97.5, 100.0, 97.5, 97.5, 97.5, 95.75, 97.0, 96.75, 97.5, 94.5, 95.5, 94.5, 96.0, 95.5, 99.0, 97.25, 95.0, 95.0, 103.75, 104.75, 106.0, 97.5, 95.75, 96.25, 95.75, 98.25, 95.75, 98.25, 97.0, 99.25, 97.0, 98.75, 98.0, 99.5, 97.75, 97.25, 98.5, 98.5, 98.25, 98.75, 99.0, 99.0, 100.5, 98.0, 98.5, 97.0, 99.25, 99.5, 98.75, 97.0, 96.5, 96.25, 97.5, 97.75, 96.75, 97.5, 97.5, 96.0, 103.75, 103.0, 102.25, 96.75, 97.0, 95.75, 96.0, 96.25, 96.25, 96.0, 97.75, 96.25, 95.5, 96.5, 96.0, 94.75, 94.5, 96.25, 97.0, 95.25, 95.25, 97.25, 94.75, 95.0, 94.5, 97.5, 95.0, 95.25, 96.75, 95.5, 95.75, 97.0, 96.75, 95.5, 95.5, 95.75, 97.25, 97.5, 96.5, 97.0, 103.0, 104.25, 99.5, 100.5, 102.0, 99.25, 99.0, 100.5, 101.0, 99.25, 99.5, 101.0, 99.0, 98.75, 100.0, 100.0, 99.5, 99.5, 98.0, 100.0, 96.5, 98.75, 96.5, 96.5, 97.0, 95.5, 94.75, 96.25, 95.75, 95.25, 96.5, 95.75, 99.5, 98.75, 97.0, 99.75, 101.0, 97.75, 98.25, 99.75, 105.0, 103.75, 100.0, 99.0, 101.25, 100.25, 102.0, 102.0, 100.0, 101.75, 102.25, 103.25, 103.25, 103.25, 101.5, 103.25, 101.25, 101.0, 101.25, 101.5, 101.75, 103.5, 102.5, 105.5, 103.5, 104.75, 104.5, 103.25, 106.5, 106.75, 107.25, 106.25, 104.75, 105.0, 107.5, 104.25, 103.5, 104.25, 104.25, 103.5, 103.0, 104.0, 104.5, 105.25, 104.0, 106.25, 104.75, 103.5, 106.25, 104.0, 104.0, 102.0, 102.0, 101.25, 100.75, 101.0, 100.5, 99.75, 101.0, 102.25, 101.0, 101.75, 101.5, 101.75, 101.25, 102.0, 102.5, 101.5, 105.0, 101.75, 101.25, 102.0, 103.0, 101.5, 101.0, 101.25, 101.0, 101.5, 101.75, 101.5, 103.75, 102.875, 101.0, 99.5, 100.5, 100.0, 99.0, 101.75, 100.25, 101.75, 100.25, 99.0, 98.25, 98.5, 101.75, 100.0, 101.0, 98.75, 99.25, 100.5, 100.25, 101.5, 101.0, 101.25, 102.0, 103.0, 103.75, 102.5, 102.5, 101.5, 102.25, 101.25, 101.5, 101.25, 100.25, 100.75, 102.5, 101.75, 101.0, 104.0, 102.5, 104.5, 102.5, 105.0, 105.75, 104.25, 102.75, 103.75, 104.0, 104.5, 106.0, 104.25, 104.0, 106.25, 105.75, 104.25, 105.75, 105.0, 104.75, 106.0, 103.5, 104.5, 103.5, 106.0, 103.5, 102.75, 103.5, 105.75, 106.75, 105.5, 105.0, 103.0, 107.25, 107.75, 105.5, 105.5, 105.75, 105.25, 105.75, 105.75, 105.75, 107.5, 106.25, 104.0, 104.5, 104.5, 104.5, 104.0, 105.5, 104.75, 104.5, 105.0, 105.5, 107.25, 108.25, 108.75, 107.5, 108.25, 106.5, 107.5};
  d.v.assign(400, 1000.0); d.f.assign(400, 0.0);
  return d;
}
}  // namespace
static const Data Dbase = make_literal();


namespace {
template <class F>
void check_pure(const char* label, F f, const char* used, std::initializer_list<Exp> exps, const Data& D) {
  using R = decltype(f(0.0, 0.0, 0.0, 0.0));
  constexpr std::size_t K = [] { if constexpr (std::is_same_v<R, double>) return std::size_t{1}; else return std::tuple_size_v<R>; }();
  if (!OKCHK(exps.size() == K)) { fail(label, "output count", 0, 0, K); return; }
  std::vector<std::vector<double>> out(K, std::vector<double>(static_cast<std::size_t>(D.n)));
  auto store = [&](std::size_t i, const R& r) {
    if constexpr (K == 1) out[0][i] = r;
    else [&]<std::size_t... J>(std::index_sequence<J...>) { ((out[J][i] = std::get<J>(r)), ...); }(std::make_index_sequence<K>{});
  };
  for (int i = 0; i < D.n; ++i) store(static_cast<std::size_t>(i), f(D.o[i], D.h[i], D.l[i], D.c[i]));
  { int k = 0; for (const Exp& e : exps) { check_exp(label, k, out[static_cast<std::size_t>(k)], e); ++k; } }
  // a NaN in any input the function uses gives NaN in every output
  for (const char* u = used; *u; ++u) {
    double v[4] = {D.o[7], D.h[7], D.l[7], D.c[7]};
    v[*u == 'o' ? 0 : (*u == 'h' ? 1 : (*u == 'l' ? 2 : 3))] = NaN;
    R r = f(v[0], v[1], v[2], v[3]);
    std::vector<std::vector<double>> o1(K, std::vector<double>(1));
    if constexpr (K == 1) { if (!OKCHK(r != r)) fail(label, "NaN input", *u, r, NaN); }
    else [&]<std::size_t... J>(std::index_sequence<J...>) { ((OKCHK(std::get<J>(r) != std::get<J>(r)) ? void() : fail(label, "NaN input", *u, std::get<J>(r), NaN)), ...); }(std::make_index_sequence<K>{});
  }
}
}  // namespace

TEST(pure_doji_0_1_) {
  check_pure("doji(0.1)", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return doji(o, h, l, c); }, "ohlc", {{0, 400, 1.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 91.0, 18715.0, 91.0, 1.0}}, Dbase);
}

TEST(pure_doji_0_25_) {
  check_pure("doji(0.25)", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return doji(o, h, l, c, 0.25); }, "ohlc", {{0, 400, 1.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 136.0, 28354.0, 136.0, 1.0}}, Dbase);
}

TEST(pure_hammer) {
  check_pure("hammer", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return hammer(o, h, l, c); }, "ohlc", {{0, 400, 1.0, {0.0, 0.0, 0.0}, {1.0, 0.0, 0.0, 0.0}, 65.0, 13392.0, 65.0, 1.0}}, Dbase);
}

TEST(pure_hanging_man) {
  check_pure("hanging_man", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return hanging_man(o, h, l, c); }, "ohlc", {{0, 400, -1.0, {-0.0, -0.0, -0.0}, {-1.0, -0.0, -0.0, -0.0}, -65.0, -13392.0, 65.0, 1.0}}, Dbase);
}

TEST(pure_inverted_hammer) {
  check_pure("inverted_hammer", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return inverted_hammer(o, h, l, c); }, "ohlc", {{0, 400, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 72.0, 14394.0, 72.0, 1.0}}, Dbase);
}

TEST(pure_shooting_star) {
  check_pure("shooting_star", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return shooting_star(o, h, l, c); }, "ohlc", {{0, 400, -0.0, {-0.0, -0.0, -0.0}, {-0.0, -0.0, -0.0, -0.0}, -72.0, -14394.0, 72.0, 1.0}}, Dbase);
}

TEST(pure_marubozu) {
  check_pure("marubozu", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return marubozu(o, h, l, c); }, "ohlc", {{0, 400, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, -1.0, 1.0}, 19.0, 5659.0, 95.0, 1.0}}, Dbase);
}

TEST(pure_spinning_top) {
  check_pure("spinning_top", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return spinning_top(o, h, l, c); }, "ohlc", {{0, 400, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 761.0, 18.0, 1.0}}, Dbase);
}

TEST(pure_pin_bar_0_66_) {
  check_pure("pin_bar(0.66)", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return pin_bar(o, h, l, c); }, "ohlc", {{0, 400, 1.0, {0.0, 0.0, 0.0}, {1.0, 0.0, 0.0, 0.0}, -1.0, 101.0, 145.0, 1.0}}, Dbase);
}

TEST(pure_pin_bar_0_5_) {
  check_pure("pin_bar(0.5)", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return pin_bar(o, h, l, c, 0.5); }, "ohlc", {{0, 400, 1.0, {0.0, -1.0, 0.0}, {1.0, 1.0, 0.0, 0.0}, 7.0, 2191.0, 187.0, 1.0}}, Dbase);
}

TEST(pure_real_body) {
  check_pure("real_body", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return real_body(o, c); }, "oc", {{0, 400, 0.0, {1.25, 0.25, 0.75}, {0.25, 0.75, 1.75, 1.75}, 340.875, 66941.75, 555.953125, 3.0}}, Dbase);
}

TEST(pure_upper_shadow) {
  check_pure("upper_shadow", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return upper_shadow(o, h, c); }, "ohc", {{0, 400, 0.0, {0.125, 0.25, 0.25}, {0.0, 0.0, 0.0, 0.0}, 153.25, 30909.875, 221.25, 2.75}}, Dbase);
}

TEST(pure_lower_shadow) {
  check_pure("lower_shadow", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return lower_shadow(o, l, c); }, "olc", {{0, 400, 2.75, {0.125, 0.0, 0.25}, {0.5, 0.75, 0.0, 0.0}, 176.125, 35602.875, 256.578125, 3.0}}, Dbase);
}

TEST(engulfing) {
  check("engulfing()", Engulfing(), "ohlc", 'W', 2L, {{1, 399, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, -1.0, 0.0}, 6.0, 700.0, 28.0, 1.0}}, Dbase);
}

TEST(harami) {
  check("harami()", Harami(), "ohlc", 'W', 2L, {{1, 399, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, -2.0, -483.0, 14.0, 1.0}}, Dbase);
}

TEST(inside_bar) {
  check("inside_bar()", InsideBar(), "hl", 'W', 2L, {{1, 399, 0.0, {0.0, 0.0, 0.0}, {1.0, 0.0, 0.0, 0.0}, 53.0, 11798.0, 53.0, 1.0}}, Dbase);
}

TEST(outside_bar) {
  check("outside_bar()", OutsideBar(), "hl", 'W', 2L, {{1, 399, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 59.0, 10672.0, 59.0, 1.0}}, Dbase);
}

TEST(piercing_line) {
  check("piercing_line()", PiercingLine(), "ohlc", 'W', 2L, {{1, 399, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 1.0}, 3.0, 774.0, 3.0, 1.0}}, Dbase);
}

TEST(dark_cloud_cover) {
  check("dark_cloud_cover()", DarkCloudCover(), "ohlc", 'W', 2L, {{1, 399, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, -4.0, -670.0, 4.0, 1.0}}, Dbase);
}

TEST(morning_star) {
  check("morning_star()", MorningStar(), "ohlc", 'W', 3L, {{2, 398, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 3.0, 430.0, 3.0, 1.0}}, Dbase);
}

TEST(evening_star) {
  check("evening_star()", EveningStar(), "ohlc", 'W', 3L, {{2, 398, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, -1.0, -63.0, 1.0, 1.0}}, Dbase);
}

TEST(three_white_soldiers) {
  check("three_white_soldiers()", ThreeWhiteSoldiers(), "ohlc", 'W', 3L, {{2, 398, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 2.0, 226.0, 2.0, 1.0}}, Dbase);
}

TEST(three_black_crows) {
  check("three_black_crows()", ThreeBlackCrows(), "ohlc", 'W', 3L, {{2, 398, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, -1.0, -143.0, 1.0, 1.0}}, Dbase);
}


// ---- hand-computed values (worked out on paper) ----
namespace {
// push the rows into a copy of s and return the last result
template <class S, std::size_t... I>
auto push_row(S& s, const std::array<double, S::inputs>& row, std::index_sequence<I...>) { return s.push(row[I]...); }
template <class S>
auto feed(S s, std::initializer_list<std::array<double, S::inputs>> rows) {
  using Res = decltype(push_row(s, *rows.begin(), std::make_index_sequence<S::inputs>{}));
  Res last{};
  for (const auto& row : rows) last = push_row(s, row, std::make_index_sequence<S::inputs>{});
  return last;
}
}  // namespace

TEST(hand_candles) {
  CHECK_NEAR(hammer(9.5, 10, 6, 10), 1.0, 0);            // body .5, lower shadow 3.5 (>= 2 bodies, >= 60%), no upper shadow
  CHECK_NEAR(hammer(9.5, 10, 9, 10), 0.0, 0);            // lower shadow .5 is not 2 bodies
  CHECK_NEAR(hanging_man(9.5, 10, 6, 10), -1.0, 0);
  CHECK_NEAR(shooting_star(6.5, 10, 6, 6), -1.0, 0);
  CHECK_NEAR(inverted_hammer(6.5, 10, 6, 6), 1.0, 0);
  CHECK_NEAR(doji(10, 12, 8, 10.2), 1.0, 0);
  CHECK_NEAR(doji(10, 12, 8, 11), 0.0, 0);
  CHECK_NEAR(doji(10, 10, 10, 10), 0.0, 0);              // a zero-range bar is never a pattern
  CHECK_NEAR(marubozu(10, 14, 10, 14), 1.0, 0);
  CHECK_NEAR(marubozu(14, 14, 10, 10), -1.0, 0);
  CHECK_NEAR(marubozu(10, 14, 9, 14), 0.0, 0);
  CHECK_NEAR(spinning_top(10, 14, 6, 11), 1.0, 0);
  CHECK_NEAR(spinning_top(11, 14, 6, 10), -1.0, 0);
  CHECK_NEAR(pin_bar(9, 10, 2, 10), 1.0, 0);
  CHECK_NEAR(pin_bar(3, 10, 2, 2.5), -1.0, 0);
  CHECK_NEAR(real_body(10, 7.5), 2.5, 0);
  CHECK_NEAR(upper_shadow(10, 13, 11), 2.0, 0);
  CHECK_NEAR(lower_shadow(10, 6, 11), 4.0, 0);
  CHECK_NEAR(feed(Engulfing(), {{10, 10.5, 8, 8.5}, {8, 11.5, 7.5, 11}}), 1.0, 0);
  CHECK_NEAR(feed(Engulfing(), {{8, 10.5, 7.5, 10}, {10.5, 11, 7, 7.5}}), -1.0, 0);
  CHECK_NEAR(feed(Engulfing(), {{10, 10.5, 8, 8.5}, {8.5, 9.5, 8, 9}}), 0.0, 0);
  CHECK_NEAR(feed(Harami(), {{12, 12.5, 8, 8.5}, {9, 11, 8.8, 10}}), 1.0, 0);
  CHECK_NEAR(feed(InsideBar(), {{10, 5}, {9, 6}}), 1.0, 0);
  CHECK_NEAR(feed(InsideBar(), {{10, 5}, {11, 6}}), 0.0, 0);
  CHECK_NEAR(feed(OutsideBar(), {{10, 5}, {11, 4}}), 1.0, 0);
  CHECK_NEAR(feed(PiercingLine(), {{20, 20.5, 11, 12}, {10, 18, 10, 17}}), 1.0, 0);
  CHECK_NEAR(feed(DarkCloudCover(), {{12, 21, 11, 20}, {22, 22.5, 14, 15}}), -1.0, 0);
  CHECK_NEAR(feed(MorningStar(), {{20, 21, 10, 11}, {9, 10.5, 8, 10}, {10, 17, 9.5, 17}}), 1.0, 0);
  CHECK_NEAR(feed(EveningStar(), {{10, 20, 9, 19}, {20, 22, 19.5, 21}, {21, 21, 12, 13}}), -1.0, 0);
  CHECK_NEAR(feed(ThreeWhiteSoldiers(), {{10, 15.5, 9.5, 15}, {12, 19.5, 11.5, 19}, {15, 24.5, 14.5, 24}}), 1.0, 0);
  CHECK_NEAR(feed(ThreeBlackCrows(), {{24, 24.5, 14.5, 15}, {21, 21.5, 11.5, 12}, {18, 18.5, 8.5, 9}}), -1.0, 0);
  CHECK_NAN(feed(MorningStar(), {{20, 21, 10, 11}, {9, 10.5, 8, 10}}));
}

#if 0
"""Shared numpy/pure-python reference helpers for the indicator tests (inputs are generated by a 64-bit LCG so the
C++ tests and this reference see bit-identical OHLCV data)."""
import math
import numpy as np

NaN = float("nan")
MASK = (1 << 64) - 1


def gen_data(n=320, flat=False):
    """OHLCV on a 0.25 tick grid. All values are exact binary fractions, so C++ and Python see identical doubles."""
    if flat:
        o = np.full(n, 100.0); h = np.full(n, 100.0); l = np.full(n, 100.0); c = np.full(n, 100.0); v = np.full(n, 1000.0)
    else:
        st = 0x2545F4914F6CDD1D

        def rnd():
            nonlocal st
            st = (st * 6364136223846793005 + 1442695040888963407) & MASK
            return st >> 33

        drift = (1, 0, -1, 0)
        o = np.zeros(n); h = np.zeros(n); l = np.zeros(n); c = np.zeros(n); v = np.zeros(n)
        cp = 400
        for i in range(n):
            gap = rnd() % 3 - 1
            step = rnd() % 9 - 4
            if rnd() % 2 == 0:
                step += drift[(i // 40) % 4]
            up = rnd() % 5
            dn = rnd() % 5
            vol = 1000 + (rnd() % 400) * 10
            oo = cp + gap
            cc = oo + step
            hh = max(oo, cc) + up
            ll = min(oo, cc) - dn
            o[i], h[i], l[i], c[i], v[i] = oo * 0.25, hh * 0.25, ll * 0.25, cc * 0.25, float(vol)
            cp = cc
        assert (l > 0).all()
    f = np.array([1.0 if i % 37 == 0 else 0.0 for i in range(n)])
    return dict(n=n, o=o, h=h, l=l, c=c, v=v, f=f)


# ---------------------------------------------------------------- primitives
def nan_arr(n):
    return np.full(n, NaN)


def delay(x, k):
    out = nan_arr(len(x))
    if k < len(x):
        out[k:] = x[:len(x) - k]
    return out


def rolling(x, n, fn):
    out = nan_arr(len(x))
    for i in range(n - 1, len(x)):
        w = x[i - n + 1:i + 1]
        out[i] = NaN if np.isnan(w).any() else fn(w)
    return out


def sma(x, n):
    return rolling(x, n, lambda w: math.fsum(w) / n)


def rsum(x, n):
    return rolling(x, n, lambda w: math.fsum(w))


def rmax(x, n):
    return rolling(x, n, np.max)


def rmin(x, n):
    return rolling(x, n, np.min)


def rstd(x, n, ddof):
    return rolling(x, n, lambda w: float(np.std(w, ddof=ddof)))


def rvar(x, n, ddof):
    return rolling(x, n, lambda w: float(np.var(w, ddof=ddof)))


def smooth(x, alpha, seed):
    """y += alpha (x - y); the first `seed` valid values are averaged to start it; NaN rows are skipped (output NaN)"""
    out = nan_arr(len(x))
    cnt, acc, y = 0, [], None
    for i, v in enumerate(x):
        if np.isnan(v):
            continue
        if cnt < seed:
            acc.append(v)
            cnt += 1
            if cnt == seed:
                y = math.fsum(acc) / seed
                out[i] = y
        else:
            y = y + alpha * (v - y)
            out[i] = y
    return out


def ema(x, n):
    return smooth(x, 2.0 / (n + 1.0), n)


def wilder(x, n):
    return smooth(x, 1.0 / n, n)


def wma_lin(x, n):
    wts = np.arange(1, n + 1, dtype=float)
    return rolling(x, n, lambda w: float(np.dot(wts, w) / wts.sum()))


def swma4(x):
    return rolling(x, 4, lambda w: float((w[0] + 2 * w[1] + 2 * w[2] + w[3]) / 6.0))


def true_range(h, l, c):
    out = nan_arr(len(h))
    for i in range(1, len(h)):
        out[i] = max(h[i], c[i - 1]) - min(l[i], c[i - 1])
    return out


def atr(h, l, c, n):
    return wilder(true_range(h, l, c), n)


def roc_pct(x, k):
    xl = delay(x, k)
    out = nan_arr(len(x))
    for i in range(len(x)):
        if not np.isnan(xl[i]) and xl[i] != 0.0:
            out[i] = 100.0 * (x[i] - xl[i]) / xl[i]
    return out


def ratio(a, b):
    """a / b elementwise, NaN where b == 0"""
    out = nan_arr(len(a))
    for i in range(len(a)):
        if b[i] != 0 and not np.isnan(b[i]) and not np.isnan(a[i]):
            out[i] = a[i] / b[i]
    return out


def apply_skipnan(fn, x, *rest):
    """run fn on the compacted valid rows of x (and parallel arrays) and scatter the result back (skip semantics)"""
    x = np.asarray(x, float)
    keep = ~np.isnan(x)
    args = [x[keep]] + [np.asarray(r)[keep] if hasattr(r, "__len__") and len(r) == len(x) else r for r in rest]
    res = fn(*args)
    multi = isinstance(res, (list, tuple))
    outs = res if multi else [res]
    full = []
    for r in outs:
        o = nan_arr(len(x))
        o[keep] = r
        full.append(o)
    return full if multi else full[0]


# ---------------------------------------------------------------- expectation summaries
def fmt(x):
    x = float(x)
    if math.isnan(x):
        return "NaN"
    if math.isinf(x):
        return "Inf" if x > 0 else "-Inf"
    return repr(x)


def exp_of(a):
    a = np.asarray(a, float)
    n = len(a)
    valid = ~np.isnan(a)
    idx = np.nonzero(valid)[0]
    first = int(idx[0]) if len(idx) else -1
    nvalid = int(len(idx))
    vfirst = a[first] if first >= 0 else NaN
    mid = [a[n // 4], a[n // 2], a[(3 * n) // 4]]
    tail = list(a[n - 4:n])
    vals = a[valid]
    s0 = math.fsum(vals)
    s1 = math.fsum(vals * (idx + 1.0))
    s2 = math.fsum(vals * vals)
    scale = float(np.max(np.abs(vals))) if nvalid else 1.0
    if scale == 0.0:
        scale = 1.0
    return "{%d, %d, %s, {%s}, {%s}, %s, %s, %s, %s}" % (
        first, nvalid, fmt(vfirst), ", ".join(fmt(m) for m in mid), ", ".join(fmt(t) for t in tail), fmt(s0), fmt(s1), fmt(s2), fmt(scale))


"""Reference implementations for indicators_candles: straight textbook definitions on integer-tick bars."""
import math
import numpy as np
from ref_common import *

MASK64 = (1 << 64) - 1


def pattern_data(n=400):
    """Random bars on a 0.25 grid with many extreme shapes, plus scripted multi-bar patterns (all values exact in binary)."""
    st = 0x9E3779B97F4A7C15

    def rnd():
        nonlocal st
        st = (st * 6364136223846793005 + 1442695040888963407) & MASK64
        return st >> 33

    O, H, L, C = [], [], [], []
    base = 400
    for i in range(n):
        base += rnd() % 7 - 3
        rg = 1 + rnd() % 12
        lo, hi = base, base + rg

        def pick():
            k = rnd() % 4
            return lo if k == 0 else (hi if k == 1 else lo + rnd() % (rg + 1))
        o, c = pick(), pick()
        O.append(o); H.append(hi); L.append(lo); C.append(c)
    # scripted patterns: (start index, bars as (o, h, l, c) ticks relative to +400)
    scripts = [
        (20, [(20, 21, 10, 11), (9, 10.5, 8, 10), (10, 17, 9.5, 17)]),      # morning star
        (60, [(10, 20, 9, 19), (20, 22, 19.5, 21), (21, 21, 12, 13)]),      # evening star
        (100, [(10, 15.5, 9.5, 15), (12, 19.5, 11.5, 19), (15, 24.5, 14.5, 24)]),  # three white soldiers
        (140, [(24, 24.5, 14.5, 15), (21, 21.5, 11.5, 12), (18, 18.5, 8.5, 9)]),   # three black crows
        (180, [(20, 21, 11, 12), (10, 18, 10, 17)]),                         # piercing line
        (220, [(12, 21, 11, 20), (22, 22.5, 14, 15)]),                       # dark cloud cover
        (260, [(15, 15.5, 11, 12), (11, 17, 10.5, 16)]),                     # bullish engulfing
        (300, [(12, 16, 11, 15), (16, 17, 11, 11.5)]),                       # bearish engulfing
        (340, [(20, 20.5, 9.5, 10), (12, 18.5, 11.5, 18)]),                  # bullish harami
        (370, [(10, 20.5, 9.5, 20), (18, 19, 11, 12)]),                      # bearish harami
    ]
    for start, bars in scripts:
        for k, (o, h, l, c) in enumerate(bars):
            O[start + k], H[start + k], L[start + k], C[start + k] = (400 + o) , 400 + h, 400 + l, 400 + c
    arr = lambda v: np.array([x * 0.25 for x in v], float)
    return dict(n=n, o=arr(O), h=arr(H), l=arr(L), c=arr(C))


# ------------------------------------------------------------ single-bar patterns
def _ok(*v):
    return not any(math.isnan(x) for x in v)


def doji(o, h, l, c, pct=0.1):
    r = h - l
    return 1.0 if (r > 0 and abs(c - o) <= pct * r) else 0.0


def hammer(o, h, l, c):
    r = h - l
    body, lower, upper = abs(c - o), min(o, c) - l, h - max(o, c)
    return 1.0 if (r > 0 and lower >= 2 * body and lower >= 0.6 * r and upper <= 0.1 * r) else 0.0


def inverted_hammer(o, h, l, c):
    r = h - l
    body, lower, upper = abs(c - o), min(o, c) - l, h - max(o, c)
    return 1.0 if (r > 0 and upper >= 2 * body and upper >= 0.6 * r and lower <= 0.1 * r) else 0.0


def marubozu(o, h, l, c):
    r = h - l
    lower, upper = min(o, c) - l, h - max(o, c)
    if r > 0 and upper <= 0.05 * r and lower <= 0.05 * r:
        return 1.0 if c > o else (-1.0 if c < o else 0.0)
    return 0.0


def spinning_top(o, h, l, c):
    r = h - l
    body, lower, upper = abs(c - o), min(o, c) - l, h - max(o, c)
    if r > 0 and body > 0 and body <= 0.3 * r and upper >= body and lower >= body:
        return 1.0 if c > o else -1.0
    return 0.0


def pin_bar(o, h, l, c, tail=0.66):
    r = h - l
    if not r > 0:
        return 0.0
    lower, upper = min(o, c) - l, h - max(o, c)
    if lower >= tail * r:
        return 1.0
    if upper >= tail * r:
        return -1.0
    return 0.0


def over(fn, d, *cols):
    return np.array([fn(*[d[k][i] for k in cols]) for i in range(d["n"])])


# ------------------------------------------------------------ multi-bar patterns (output at the last bar of the pattern)
def two(fn, d):
    out = nan_arr(d["n"])
    for i in range(1, d["n"]):
        out[i] = fn((d["o"][i - 1], d["h"][i - 1], d["l"][i - 1], d["c"][i - 1]), (d["o"][i], d["h"][i], d["l"][i], d["c"][i]))
    return out


def three(fn, d):
    out = nan_arr(d["n"])
    B = lambda i: (d["o"][i], d["h"][i], d["l"][i], d["c"][i])
    for i in range(2, d["n"]):
        out[i] = fn(B(i - 2), B(i - 1), B(i))
    return out


def engulfing(p, b):
    po, ph, pl, pc = p
    o, h, l, c = b
    if c > o and pc < po and ((c >= po and o < pc) or (c > po and o <= pc)):
        return 1.0
    if c < o and pc > po and ((o >= pc and c < po) or (o > pc and c <= po)):
        return -1.0
    return 0.0


def harami(p, b):
    po, ph, pl, pc = p
    o, h, l, c = b
    if pc < po and c > o and o > pc and c < po:
        return 1.0
    if pc > po and c < o and o < pc and c > po:
        return -1.0
    return 0.0


def piercing(p, b):
    po, ph, pl, pc = p
    o, h, l, c = b
    return 1.0 if (pc < po and c > o and o < pl and c < po and c > (po + pc) / 2.0) else 0.0


def dark_cloud(p, b):
    po, ph, pl, pc = p
    o, h, l, c = b
    return -1.0 if (pc > po and c < o and o > ph and c > po and c < (po + pc) / 2.0) else 0.0


def morning_star(a, m, b):
    ao, ah, al, ac = a
    mo, mh, ml, mc = m
    o, h, l, c = b
    first = ac < ao and (ah - al) > 0 and (ao - ac) >= 0.6 * (ah - al)
    mid = abs(mc - mo) <= 0.3 * (ao - ac) and max(mo, mc) < ac
    last = c > o and c > (ao + ac) / 2.0
    return 1.0 if (first and mid and last) else 0.0


def evening_star(a, m, b):
    ao, ah, al, ac = a
    mo, mh, ml, mc = m
    o, h, l, c = b
    first = ac > ao and (ah - al) > 0 and (ac - ao) >= 0.6 * (ah - al)
    mid = abs(mc - mo) <= 0.3 * (ac - ao) and min(mo, mc) > ac
    last = c < o and c < (ao + ac) / 2.0
    return -1.0 if (first and mid and last) else 0.0


def soldiers(a, m, b):
    strong = lambda x: x[3] > x[0] and x[1] - x[2] > 0 and x[3] - x[0] >= 0.6 * (x[1] - x[2])
    ok = (strong(a) and strong(m) and strong(b) and m[3] > a[3] and m[0] > a[0] and m[0] < a[3]
          and b[3] > m[3] and b[0] > m[0] and b[0] < m[3])
    return 1.0 if ok else 0.0


def crows(a, m, b):
    strong = lambda x: x[3] < x[0] and x[1] - x[2] > 0 and x[0] - x[3] >= 0.6 * (x[1] - x[2])
    ok = (strong(a) and strong(m) and strong(b) and m[3] < a[3] and m[0] < a[0] and m[0] > a[3]
          and b[3] < m[3] and b[0] < m[0] and b[0] > m[3])
    return -1.0 if ok else 0.0


def inside_bar(d):
    out = nan_arr(d["n"])
    for i in range(1, d["n"]):
        out[i] = 1.0 if (d["h"][i] < d["h"][i - 1] and d["l"][i] > d["l"][i - 1]) else 0.0
    return out


def outside_bar(d):
    out = nan_arr(d["n"])
    for i in range(1, d["n"]):
        out[i] = 1.0 if (d["h"][i] > d["h"][i - 1] and d["l"][i] < d["l"][i - 1]) else 0.0
    return out


def pure():
    """(group, label, C++ call on o,h,l,c, python fn(d)->array, used inputs)"""
    P = []
    P.append(("doji", "doji(0.1)", "doji(o, h, l, c)", lambda d: over(doji, d, "o", "h", "l", "c"), "ohlc"))
    P.append(("doji", "doji(0.25)", "doji(o, h, l, c, 0.25)", lambda d: over(lambda a, b, c_, e: doji(a, b, c_, e, 0.25), d, "o", "h", "l", "c"), "ohlc"))
    P.append(("hammer", "hammer", "hammer(o, h, l, c)", lambda d: over(hammer, d, "o", "h", "l", "c"), "ohlc"))
    P.append(("hanging_man", "hanging_man", "hanging_man(o, h, l, c)", lambda d: -over(hammer, d, "o", "h", "l", "c"), "ohlc"))
    P.append(("inverted_hammer", "inverted_hammer", "inverted_hammer(o, h, l, c)", lambda d: over(inverted_hammer, d, "o", "h", "l", "c"), "ohlc"))
    P.append(("shooting_star", "shooting_star", "shooting_star(o, h, l, c)", lambda d: -over(inverted_hammer, d, "o", "h", "l", "c"), "ohlc"))
    P.append(("marubozu", "marubozu", "marubozu(o, h, l, c)", lambda d: over(marubozu, d, "o", "h", "l", "c"), "ohlc"))
    P.append(("spinning_top", "spinning_top", "spinning_top(o, h, l, c)", lambda d: over(spinning_top, d, "o", "h", "l", "c"), "ohlc"))
    P.append(("pin_bar", "pin_bar(0.66)", "pin_bar(o, h, l, c)", lambda d: over(pin_bar, d, "o", "h", "l", "c"), "ohlc"))
    P.append(("pin_bar", "pin_bar(0.5)", "pin_bar(o, h, l, c, 0.5)", lambda d: over(lambda a, b, c_, e: pin_bar(a, b, c_, e, 0.5), d, "o", "h", "l", "c"), "ohlc"))
    P.append(("real_body", "real_body", "real_body(o, c)", lambda d: np.abs(d["c"] - d["o"]), "oc"))
    P.append(("upper_shadow", "upper_shadow", "upper_shadow(o, h, c)", lambda d: d["h"] - np.maximum(d["o"], d["c"]), "ohc"))
    P.append(("lower_shadow", "lower_shadow", "lower_shadow(o, l, c)", lambda d: np.minimum(d["o"], d["c"]) - d["l"], "olc"))
    return P


def cases():
    cs = []

    def add(group, label, ctor, feed, pol, mem, fn):
        cs.append(dict(group=group, label=label, ctor=ctor, feed=feed, pol=pol, mem=mem, fn=fn))

    add("engulfing", "engulfing()", "Engulfing()", "ohlc", 'W', 2, lambda d: [two(engulfing, d)])
    add("harami", "harami()", "Harami()", "ohlc", 'W', 2, lambda d: [two(harami, d)])
    add("inside_bar", "inside_bar()", "InsideBar()", "hl", 'W', 2, lambda d: [inside_bar(d)])
    add("outside_bar", "outside_bar()", "OutsideBar()", "hl", 'W', 2, lambda d: [outside_bar(d)])
    add("piercing_line", "piercing_line()", "PiercingLine()", "ohlc", 'W', 2, lambda d: [two(piercing, d)])
    add("dark_cloud_cover", "dark_cloud_cover()", "DarkCloudCover()", "ohlc", 'W', 2, lambda d: [two(dark_cloud, d)])
    add("morning_star", "morning_star()", "MorningStar()", "ohlc", 'W', 3, lambda d: [three(morning_star, d)])
    add("evening_star", "evening_star()", "EveningStar()", "ohlc", 'W', 3, lambda d: [three(evening_star, d)])
    add("three_white_soldiers", "three_white_soldiers()", "ThreeWhiteSoldiers()", "ohlc", 'W', 3, lambda d: [three(soldiers, d)])
    add("three_black_crows", "three_black_crows()", "ThreeBlackCrows()", "ohlc", 'W', 3, lambda d: [three(crows, d)])
    return cs

#endif

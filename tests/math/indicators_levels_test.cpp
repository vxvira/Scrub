// Tests for indicators_levels.hpp: price transforms, pivot levels and Heikin-Ashi
// Expected values (first/last valid index, sampled values, checksums) come from the independent numpy/plain-Python reference at the
// end of this file; the OHLCV input is generated here by the same 64-bit LCG the reference replays. Each stream case checks warm-up/NaN
// structure, values, stream_apply == row-by-row, reset(), declared memory, memory replay, NaN handling and a constant series.
#include <scrub/math/indicators_levels.hpp>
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

static const Data Dbase = make_data(320, false);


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

TEST(pure_typical_price) {
  check_pure("typical_price", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return typical_price(h, l, c); }, "hlc", {{0, 320, 99.33333333333333, {117.0, 112.75, 110.25}, {96.75, 96.83333333333333, 96.75, 96.66666666666667}, 34699.166666666664, 5527066.25, 3773942.2777777775, 117.75}}, Dbase);
}

TEST(pure_median_price) {
  check_pure("median_price", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return median_price(h, l); }, "hl", {{0, 320, 99.5, {116.875, 112.5, 110.25}, {96.625, 96.625, 96.75, 96.375}, 34700.125, 5527648.125, 3774142.546875, 117.625}}, Dbase);
}

TEST(pure_weighted_close) {
  check_pure("weighted_close", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return weighted_close(h, l, c); }, "hlc", {{0, 320, 99.25, {117.0625, 112.875, 110.25}, {96.8125, 96.9375, 96.75, 96.8125}, 34698.6875, 5526775.3125, 3773846.57421875, 117.8125}}, Dbase);
}

TEST(pure_ohlc4) {
  check_pure("ohlc4", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return ohlc4(o, h, l, c); }, "ohlc", {{0, 320, 99.5, {116.9375, 112.5625, 110.375}, {96.6875, 96.8125, 96.8125, 96.625}, 34699.0, 5527649.6875, 3773876.8046875, 117.6875}}, Dbase);
}

TEST(pure_classic_pivots) {
  check_pure("classic_pivots", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return classic_pivots(h, l, c); }, "hlc", {{0, 320, 99.33333333333333, {117.0, 112.75, 110.25}, {96.75, 96.83333333333333, 96.75, 96.66666666666667}, 34699.166666666664, 5527066.25, 3773942.2777777775, 117.75}, {0, 320, 99.91666666666666, {117.5, 114.0, 111.0}, {97.75, 97.66666666666666, 97.75, 97.83333333333334}, 34944.083333333336, 5566288.25, 3827293.298611111, 118.75}, {0, 320, 100.83333333333333, {117.75, 114.75, 111.75}, {98.5, 98.08333333333333, 98.75, 98.41666666666667}, 35190.916666666664, 5606674.0, 3881451.048611111, 119.5}, {0, 320, 101.41666666666666, {118.25, 116.0, 112.5}, {99.5, 98.91666666666666, 99.75, 99.58333333333334}, 35435.833333333336, 5645896.0, 3935654.6527777775, 120.75}, {0, 320, 98.41666666666666, {116.75, 112.0, 109.5}, {96.0, 96.41666666666666, 95.75, 96.08333333333334}, 34452.333333333336, 5486680.5, 3720641.8194444445, 117.0}, {0, 320, 97.83333333333333, {116.25, 110.75, 108.75}, {95.0, 95.58333333333333, 94.75, 94.91666666666667}, 34207.416666666664, 5447458.5, 3668143.3819444445, 116.5}, {0, 320, 96.91666666666666, {116.0, 110.0, 108.0}, {94.25, 95.16666666666666, 93.75, 94.33333333333334}, 33960.583333333336, 5407072.75, 3615700.2152777775, 116.0}}, Dbase);
}

TEST(pure_fibonacci_pivots) {
  check_pure("fibonacci_pivots", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return fibonacci_pivots(h, l, c); }, "hlc", {{0, 320, 99.33333333333333, {117.0, 112.75, 110.25}, {96.75, 96.83333333333333, 96.75, 96.66666666666667}, 34699.166666666664, 5527066.25, 3773942.2777777775, 117.75}, {0, 320, 99.90633333333332, {117.2865, 113.514, 110.823}, {97.4185, 97.31083333333333, 97.514, 97.33516666666667}, 34887.015166666664, 5557476.4105, 3814808.798010861, 118.4185}, {0, 320, 100.26033333333334, {117.4635, 113.986, 111.177}, {97.8315, 97.60583333333332, 97.986, 97.74816666666668}, 35003.068166666664, 5576263.8395, 3840180.867927528, 118.8315}, {0, 320, 100.83333333333333, {117.75, 114.75, 111.75}, {98.5, 98.08333333333333, 98.75, 98.41666666666667}, 35190.916666666664, 5606674.0, 3881451.048611111, 119.5}, {0, 320, 98.76033333333334, {116.7135, 111.986, 109.677}, {96.0815, 96.35583333333332, 95.986, 95.99816666666668}, 34511.318166666664, 5496656.0895, 3733325.2693441943, 117.118}, {0, 320, 98.40633333333332, {116.5365, 111.514, 109.323}, {95.6685, 96.06083333333333, 95.514, 95.58516666666667}, 34395.265166666664, 5477868.6605, 3708356.7299275277, 116.882}, {0, 320, 97.83333333333333, {116.25, 110.75, 108.75}, {95.0, 95.58333333333333, 94.75, 94.91666666666667}, 34207.416666666664, 5447458.5, 3668143.3819444445, 116.5}}, Dbase);
}

TEST(pure_woodie_pivots) {
  check_pure("woodie_pivots", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return woodie_pivots(h, l, c); }, "hlc", {{0, 320, 99.25, {117.0625, 112.875, 110.25}, {96.8125, 96.9375, 96.75, 96.8125}, 34698.6875, 5526775.3125, 3773846.57421875, 117.8125}, {0, 320, 99.75, {117.625, 114.25, 111.0}, {97.875, 97.875, 97.75, 98.125}, 34943.125, 5565706.375, 3827115.484375, 118.875}, {0, 320, 100.75, {117.8125, 114.875, 111.75}, {98.5625, 98.1875, 98.75, 98.5625}, 35190.4375, 5606383.0625, 3881354.16796875, 119.5625}, {0, 320, 98.25, {116.875, 112.25, 109.5}, {96.125, 96.625, 95.75, 96.375}, 34451.375, 5486098.625, 3720466.359375, 117.125}, {0, 320, 97.75, {116.3125, 110.875, 108.75}, {95.0625, 95.6875, 94.75, 95.0625}, 34206.9375, 5447167.5625, 3668048.85546875, 116.5}}, Dbase);
}

TEST(pure_camarilla_pivots) {
  check_pure("camarilla_pivots", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return camarilla_pivots(h, l, c); }, "hlc", {{0, 320, 99.33333333333333, {117.0, 112.75, 110.25}, {96.75, 96.83333333333333, 96.75, 96.66666666666667}, 34699.166666666664, 5527066.25, 3773942.2777777775, 117.75}, {0, 320, 99.1375, {117.31875, 113.43333333333334, 110.3875}, {97.16041666666666, 97.36458333333333, 96.93333333333334, 97.41041666666666}, 34742.32708333333, 5533199.877083333, 3783360.541141493, 118.16041666666666}, {0, 320, 99.275, {117.3875, 113.61666666666666, 110.525}, {97.32083333333334, 97.47916666666667, 97.11666666666666, 97.57083333333334}, 34787.40416666667, 5540497.254166666, 3793158.262482639, 118.32083333333334}, {0, 320, 99.4125, {117.45625, 113.8, 110.6625}, {97.48125, 97.59375, 97.3, 97.73125}, 34832.48125, 5547794.63125, 3802970.3515234375, 118.48125}, {0, 320, 99.825, {117.6625, 114.35, 111.075}, {97.9625, 97.9375, 97.85, 98.2125}, 34967.7125, 5569686.7625, 3832492.82484375, 118.9625}, {0, 320, 98.8625, {117.18125, 113.06666666666666, 110.1125}, {96.83958333333334, 97.13541666666667, 96.56666666666666, 97.08958333333334}, 34652.17291666667, 5518605.122916667, 3763808.2015581597, 117.83958333333334}, {0, 320, 98.725, {117.1125, 112.88333333333334, 109.975}, {96.67916666666666, 97.02083333333333, 96.38333333333334, 96.92916666666666}, 34607.09583333333, 5511307.745833334, 3754053.5833159722, 117.67916666666666}, {0, 320, 98.5875, {117.04375, 112.7, 109.8375}, {96.51875, 96.90625, 96.2, 96.76875}, 34562.01875, 5504010.36875, 3744313.3327734377, 117.51875}, {0, 320, 98.175, {116.8375, 112.15, 109.425}, {96.0375, 96.5625, 95.65, 96.2875}, 34426.7875, 5482118.2375, 3715178.78734375, 117.0375}}, Dbase);
}

TEST(pure_demark_pivots) {
  check_pure("demark_pivots", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return demark_pivots(o, h, l, c); }, "ohlc", {{0, 320, 99.1875, {117.0625, 112.9375, 110.0625}, {96.9375, 96.9375, 96.5, 96.8125}, 34698.0625, 5526213.75, 3773770.96484375, 117.9375}, {0, 320, 99.625, {117.625, 114.375, 110.625}, {98.125, 97.875, 97.25, 98.125}, 34941.875, 5564583.25, 3826986.296875, 119.125}, {0, 320, 98.125, {116.875, 112.375, 109.125}, {96.375, 96.625, 95.25, 96.375}, 34450.125, 5484975.5, 3720343.859375, 117.375}}, Dbase);
}

TEST(pure_central_pivot_range) {
  check_pure("central_pivot_range", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return central_pivot_range(h, l, c); }, "hl", {{0, 320, 99.5, {116.875, 112.5, 110.25}, {96.625, 96.625, 96.75, 96.375}, 34700.125, 5527648.125, 3774142.546875, 117.625}, {0, 320, 99.33333333333333, {117.0, 112.75, 110.25}, {96.75, 96.83333333333333, 96.75, 96.66666666666667}, 34699.166666666664, 5527066.25, 3773942.2777777775, 117.75}, {0, 320, 99.16666666666666, {117.125, 113.0, 110.25}, {96.875, 97.04166666666666, 96.75, 96.95833333333334}, 34698.208333333336, 5526484.375, 3773753.8246527775, 117.875}}, Dbase);
}

TEST(pure_fibonacci_retracement) {
  check_pure("fibonacci_retracement", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return fibonacci_retracement(h, l, 0.618); }, "hl", {{0, 320, 99.323, {116.7865, 112.264, 110.073}, {96.4185, 96.4775, 96.514, 96.1685}, 34642.0985, 5518254.4105, 3761569.02089975, 117.4185}}, Dbase);
}

TEST(pure_fibonacci_extension) {
  check_pure("fibonacci_extension", [](double o, double h, double l, double c) { (void)o; (void)h; (void)l; (void)c; return fibonacci_extension(l, h, c, 1.618); }, "hlc", {{0, 320, 101.427, {118.4635, 116.486, 112.677}, {99.8315, 99.2725, 99.986, 100.0815}, 35492.9015, 5654707.8395, 3948373.63314975, 121.1405}}, Dbase);
}

TEST(heikin_ashi) {
  check("heikin_ashi()", HeikinAshi(), "ohlc", 'R', -1L, {{0, 320, 99.5, {116.56121884532297, 112.03830689393351, 110.88890213085367}, {97.35476815913839, 97.0211340795692, 96.9168170397846, 96.8646585198923}, 34704.510341480105, 5535142.017456595, 3774854.79833248, 117.43733985566537}, {0, 320, 100.25, {117.25, 113.5, 111.0}, {97.5, 97.25, 97.75, 97.25}, 34974.1445625846, 5572445.577307412, 3833871.152003871, 118.5}, {0, 320, 98.75, {116.5, 111.5, 109.5}, {95.75, 96.0, 95.75, 95.5}, 34423.88853307581, 5484623.271583961, 3714416.9675870403, 116.98003848310785}, {0, 320, 99.5, {116.9375, 112.5625, 110.375}, {96.6875, 96.8125, 96.8125, 96.625}, 34699.0, 5527649.6875, 3773876.8046875, 117.6875}}, Dbase, {{0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}, {0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}, {0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}, {0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}});
}

TEST(ha_open) {
  check("ha_open()", HaOpen(), "ohlc", 'R', -1L, {{0, 320, 99.5, {116.56121884532297, 112.03830689393351, 110.88890213085367}, {97.35476815913839, 97.0211340795692, 96.9168170397846, 96.8646585198923}, 34704.510341480105, 5535142.017456595, 3774854.79833248, 117.43733985566537}}, Dbase, {{0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}});
}

TEST(ha_high) {
  check("ha_high()", HaHigh(), "ohlc", 'R', -1L, {{0, 320, 100.25, {117.25, 113.5, 111.0}, {97.5, 97.25, 97.75, 97.25}, 34974.1445625846, 5572445.577307412, 3833871.152003871, 118.5}}, Dbase, {{0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}});
}

TEST(ha_low) {
  check("ha_low()", HaLow(), "ohlc", 'R', -1L, {{0, 320, 98.75, {116.5, 111.5, 109.5}, {95.75, 96.0, 95.75, 95.5}, 34423.88853307581, 5484623.271583961, 3714416.9675870403, 116.98003848310785}}, Dbase, {{0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}});
}

TEST(ha_close) {
  check("ha_close()", HaClose(), "ohlc", 'R', -1L, {{0, 320, 99.5, {116.9375, 112.5625, 110.375}, {96.6875, 96.8125, 96.8125, 96.625}, 34699.0, 5527649.6875, 3773876.8046875, 117.6875}}, Dbase, {{0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}});
}

// hand-computed values
TEST(hand_typical_price) {
  CHECK_NEAR(typical_price(12, 8, 10), 10.0, 1e-15);
  CHECK_NAN(typical_price(NaN, 8, 10));
}

TEST(hand_median_price) {
  CHECK_NEAR(median_price(12, 8), 10.0, 1e-15);
  CHECK_NAN(median_price(1, NaN));
}

TEST(hand_weighted_close) {
  CHECK_NEAR(weighted_close(12, 8, 11), 10.5, 1e-15);
  CHECK_NAN(weighted_close(1, 2, NaN));
}

TEST(hand_ohlc4) {
  CHECK_NEAR(ohlc4(9, 12, 8, 11), 10.0, 1e-15);
}

TEST(hand_classic_pivots) {
  { auto t = classic_pivots(110, 100, 105); CHECK_NEAR(std::get<0>(t), 105, 1e-15); CHECK_NEAR(std::get<1>(t), 110, 1e-15); CHECK_NEAR(std::get<2>(t), 115, 1e-15); CHECK_NEAR(std::get<3>(t), 120, 1e-15); CHECK_NEAR(std::get<4>(t), 100, 1e-15); CHECK_NEAR(std::get<5>(t), 95, 1e-15); CHECK_NEAR(std::get<6>(t), 90, 1e-15); }
}

TEST(hand_fibonacci_pivots) {
  { auto t = fibonacci_pivots(110, 100, 105); CHECK_NEAR(std::get<0>(t), 105, 1e-15); CHECK_NEAR(std::get<1>(t), 108.82, 1e-12); CHECK_NEAR(std::get<2>(t), 111.18, 1e-12); CHECK_NEAR(std::get<3>(t), 115, 1e-15); CHECK_NEAR(std::get<4>(t), 101.18, 1e-12); CHECK_NEAR(std::get<5>(t), 98.82, 1e-12); CHECK_NEAR(std::get<6>(t), 95, 1e-15); }
}

TEST(hand_woodie_pivots) {
  { auto t = woodie_pivots(110, 100, 106); CHECK_NEAR(std::get<0>(t), 105.5, 1e-15); CHECK_NEAR(std::get<1>(t), 111, 1e-15); CHECK_NEAR(std::get<2>(t), 115.5, 1e-15); CHECK_NEAR(std::get<3>(t), 101, 1e-15); CHECK_NEAR(std::get<4>(t), 95.5, 1e-15); }
}

TEST(hand_camarilla_pivots) {
  { auto t = camarilla_pivots(110, 100, 105); CHECK_NEAR(std::get<0>(t), 105, 1e-15); CHECK_NEAR(std::get<1>(t), 105.9166666666666667, 1e-12); CHECK_NEAR(std::get<4>(t), 110.5, 1e-12); CHECK_NEAR(std::get<5>(t), 104.0833333333333333, 1e-12); CHECK_NEAR(std::get<8>(t), 99.5, 1e-12); }
}

TEST(hand_demark_pivots) {
  { auto t = demark_pivots(104, 110, 100, 102); CHECK_NEAR(std::get<0>(t), 103.0, 1e-15); CHECK_NEAR(std::get<1>(t), 106.0, 1e-15); CHECK_NEAR(std::get<2>(t), 96.0, 1e-15); }
  { auto t = demark_pivots(100, 110, 100, 105); CHECK_NEAR(std::get<0>(t), 106.25, 1e-15); CHECK_NEAR(std::get<1>(t), 112.5, 1e-15); CHECK_NEAR(std::get<2>(t), 102.5, 1e-15); }
  { auto t = demark_pivots(105, 110, 100, 105); CHECK_NEAR(std::get<0>(t), 105.0, 1e-15); }
}

TEST(hand_central_pivot_range) {
  { auto t = central_pivot_range(110, 100, 106); CHECK_NEAR(std::get<0>(t), 105, 1e-15); CHECK_NEAR(std::get<1>(t), 105.3333333333333333, 1e-12); CHECK_NEAR(std::get<2>(t), 105.6666666666666667, 1e-12); }
}

TEST(hand_fibonacci_retracement) {
  CHECK_NEAR(fibonacci_retracement(110, 100, 0.5), 105, 1e-15);
}

TEST(hand_fibonacci_extension) {
  CHECK_NEAR(fibonacci_extension(100, 110, 105, 1.0), 115, 1e-15);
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


"""Reference implementations for indicators_levels (numpy) and the test case table."""
import numpy as np
from ref_common import *


def classic(h, l, c):
    p = (h + l + c) / 3.0
    r = h - l
    return [p, 2 * p - l, p + r, h + 2 * (p - l), 2 * p - h, p - r, l - 2 * (h - p)]


def fib(h, l, c):
    p = (h + l + c) / 3.0
    r = h - l
    return [p, p + 0.382 * r, p + 0.618 * r, p + r, p - 0.382 * r, p - 0.618 * r, p - r]


def woodie(h, l, c):
    p = (h + l + 2 * c) / 4.0
    return [p, 2 * p - l, p + h - l, 2 * p - h, p - h + l]


def camarilla(h, l, c):
    k = 1.1 * (h - l)
    return [(h + l + c) / 3.0, c + k / 12, c + k / 6, c + k / 4, c + k / 2, c - k / 12, c - k / 6, c - k / 4, c - k / 2]


def demark(o, h, l, c):
    x = np.where(c < o, h + 2 * l + c, np.where(c > o, 2 * h + l + c, h + l + 2 * c))
    return [x / 4.0, x / 2.0 - l, x / 2.0 - h]


def cpr(h, l, c):
    bc = (h + l) / 2.0
    p = (h + l + c) / 3.0
    return [bc, p, 2 * p - bc]


def heikin_ashi(o, h, l, c):
    N = len(o)
    ho, hh, hl, hc = (np.zeros(N) for _ in range(4))
    for i in range(N):
        hc[i] = (o[i] + h[i] + l[i] + c[i]) / 4.0
        ho[i] = (o[i] + c[i]) / 2.0 if i == 0 else (ho[i - 1] + hc[i - 1]) / 2.0
        hh[i] = max(h[i], ho[i], hc[i])
        hl[i] = min(l[i], ho[i], hc[i])
    return [ho, hh, hl, hc]


def pure():
    ps = []

    def add(group, label, expr, fn, extra=(), used=None):
        ps.append(dict(group=group, label=label, expr=expr, fn=fn, extra=list(extra), used=used))

    add("typical_price", "typical_price", "typical_price(h, l, c)", lambda d: [(d["h"] + d["l"] + d["c"]) / 3.0],
        ["CHECK_NEAR(typical_price(12, 8, 10), 10.0, 1e-15);", "CHECK_NAN(typical_price(NaN, 8, 10));"])
    add("median_price", "median_price", "median_price(h, l)", lambda d: [(d["h"] + d["l"]) / 2.0],
        ["CHECK_NEAR(median_price(12, 8), 10.0, 1e-15);", "CHECK_NAN(median_price(1, NaN));"])
    add("weighted_close", "weighted_close", "weighted_close(h, l, c)", lambda d: [(d["h"] + d["l"] + 2 * d["c"]) / 4.0],
        ["CHECK_NEAR(weighted_close(12, 8, 11), 10.5, 1e-15);", "CHECK_NAN(weighted_close(1, 2, NaN));"])
    add("ohlc4", "ohlc4", "ohlc4(o, h, l, c)", lambda d: [(d["o"] + d["h"] + d["l"] + d["c"]) / 4.0],
        ["CHECK_NEAR(ohlc4(9, 12, 8, 11), 10.0, 1e-15);"])
    add("classic_pivots", "classic_pivots", "classic_pivots(h, l, c)", lambda d: classic(d["h"], d["l"], d["c"]),
        ["{ auto t = classic_pivots(110, 100, 105); CHECK_NEAR(std::get<0>(t), 105, 1e-15); CHECK_NEAR(std::get<1>(t), 110, 1e-15); CHECK_NEAR(std::get<2>(t), 115, 1e-15); CHECK_NEAR(std::get<3>(t), 120, 1e-15); CHECK_NEAR(std::get<4>(t), 100, 1e-15); CHECK_NEAR(std::get<5>(t), 95, 1e-15); CHECK_NEAR(std::get<6>(t), 90, 1e-15); }"])
    add("fibonacci_pivots", "fibonacci_pivots", "fibonacci_pivots(h, l, c)", lambda d: fib(d["h"], d["l"], d["c"]),
        ["{ auto t = fibonacci_pivots(110, 100, 105); CHECK_NEAR(std::get<0>(t), 105, 1e-15); CHECK_NEAR(std::get<1>(t), 108.82, 1e-12); CHECK_NEAR(std::get<2>(t), 111.18, 1e-12); CHECK_NEAR(std::get<3>(t), 115, 1e-15); CHECK_NEAR(std::get<4>(t), 101.18, 1e-12); CHECK_NEAR(std::get<5>(t), 98.82, 1e-12); CHECK_NEAR(std::get<6>(t), 95, 1e-15); }"])
    add("woodie_pivots", "woodie_pivots", "woodie_pivots(h, l, c)", lambda d: woodie(d["h"], d["l"], d["c"]),
        ["{ auto t = woodie_pivots(110, 100, 106); CHECK_NEAR(std::get<0>(t), 105.5, 1e-15); CHECK_NEAR(std::get<1>(t), 111, 1e-15); CHECK_NEAR(std::get<2>(t), 115.5, 1e-15); CHECK_NEAR(std::get<3>(t), 101, 1e-15); CHECK_NEAR(std::get<4>(t), 95.5, 1e-15); }"])
    add("camarilla_pivots", "camarilla_pivots", "camarilla_pivots(h, l, c)", lambda d: camarilla(d["h"], d["l"], d["c"]),
        ["{ auto t = camarilla_pivots(110, 100, 105); CHECK_NEAR(std::get<0>(t), 105, 1e-15); CHECK_NEAR(std::get<1>(t), 105.9166666666666667, 1e-12); CHECK_NEAR(std::get<4>(t), 110.5, 1e-12); CHECK_NEAR(std::get<5>(t), 104.0833333333333333, 1e-12); CHECK_NEAR(std::get<8>(t), 99.5, 1e-12); }"])
    add("demark_pivots", "demark_pivots", "demark_pivots(o, h, l, c)", lambda d: demark(d["o"], d["h"], d["l"], d["c"]),
        ["{ auto t = demark_pivots(104, 110, 100, 102); CHECK_NEAR(std::get<0>(t), 103.0, 1e-15); CHECK_NEAR(std::get<1>(t), 106.0, 1e-15); CHECK_NEAR(std::get<2>(t), 96.0, 1e-15); }",
         "{ auto t = demark_pivots(100, 110, 100, 105); CHECK_NEAR(std::get<0>(t), 106.25, 1e-15); CHECK_NEAR(std::get<1>(t), 112.5, 1e-15); CHECK_NEAR(std::get<2>(t), 102.5, 1e-15); }",
         "{ auto t = demark_pivots(105, 110, 100, 105); CHECK_NEAR(std::get<0>(t), 105.0, 1e-15); }"])
    add("central_pivot_range", "central_pivot_range", "central_pivot_range(h, l, c)", lambda d: cpr(d["h"], d["l"], d["c"]),
        ["{ auto t = central_pivot_range(110, 100, 106); CHECK_NEAR(std::get<0>(t), 105, 1e-15); CHECK_NEAR(std::get<1>(t), 105.3333333333333333, 1e-12); CHECK_NEAR(std::get<2>(t), 105.6666666666666667, 1e-12); }"], used="hl")
    add("fibonacci_retracement", "fibonacci_retracement", "fibonacci_retracement(h, l, 0.618)", lambda d: [d["h"] - 0.618 * (d["h"] - d["l"])],
        ["CHECK_NEAR(fibonacci_retracement(110, 100, 0.5), 105, 1e-15);"])
    add("fibonacci_extension", "fibonacci_extension", "fibonacci_extension(l, h, c, 1.618)", lambda d: [d["c"] + 1.618 * (d["h"] - d["l"])],
        ["CHECK_NEAR(fibonacci_extension(100, 110, 105, 1.0), 115, 1e-15);"])
    return ps


def cases():
    cs = []

    def add(group, label, ctor, feed, pol, mem, fn):
        cs.append(dict(group=group, label=label, ctor=ctor, feed=feed, pol=pol, mem=mem, fn=fn))

    add("heikin_ashi", "heikin_ashi()", "HeikinAshi()", "ohlc", 'R', -1, lambda d: heikin_ashi(d["o"], d["h"], d["l"], d["c"]))
    for name, cls, k in (("ha_open", "HaOpen", 0), ("ha_high", "HaHigh", 1), ("ha_low", "HaLow", 2), ("ha_close", "HaClose", 3)):
        add(name, f"{name}()", f"{cls}()", "ohlc", 'R', -1, lambda d, k=k: [heikin_ashi(d["o"], d["h"], d["l"], d["c"])[k]])
    return cs

#endif

// Tests for indicators_volume.hpp: volume indicators (OBV, A/D, MFI, VWAP, Klinger, ...)
// Expected values (first/last valid index, sampled values, checksums) come from the independent numpy/plain-Python reference at the
// end of this file; the OHLCV input is generated here by the same 64-bit LCG the reference replays. Each stream case checks warm-up/NaN
// structure, values, stream_apply == row-by-row, reset(), declared memory, memory replay, NaN handling and a constant series.
#include <scrub/math/indicators_volume.hpp>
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

TEST(obv) {
  check("obv()", Obv(), "cv", 'R', -1L, {{0, 320, 3740.0, {56130.0, 49770.0, 41470.0}, {12180.0, 14450.0, 11020.0, 12740.0}, 11588430.0, 1804291770.0, 489326251900.0, 62980.0}}, Dbase, {{0, 80, 1000.0, {1000.0, 1000.0, 1000.0}, {1000.0, 1000.0, 1000.0, 1000.0}, 80000.0, 3240000.0, 80000000.0, 1000.0}});
}

TEST(ad_line) {
  check("ad_line()", AdLine(), "hlcv", 'R', -1L, {{0, 320, -2493.333333333333, {28798.34776334776, 13889.492784992774, 794.6356421356302}, {-29683.176046176057, -27413.176046176057, -27413.176046176057, -25693.176046176057}, 1921991.18253968, 14034108.545453995, 76215079151.72832, 30615.009379509396}}, Dbase, {{0, 80, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
}

TEST(chaikin_money_flow) {
  check("chaikin_money_flow(20)", ChaikinMoneyFlow(20), "hlcv", 'W', 20L, {{19, 301, 0.18307128712400542, {0.13833060143739756, 0.19855614719122996, -0.1665093733221413}, {0.004545739348370932, 0.059959425717852684, -0.004649057075059318, 0.046423557937723334}, -10.73093765858949, -3601.509190953945, 6.711110038807536, 0.3817957140325561}}, Dbase, {{19, 61, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
  check("chaikin_money_flow(5)", ChaikinMoneyFlow(5), "hlcv", 'W', 5L, {{4, 316, -0.11625720351834999, {0.3714476572192003, 0.022020725388601035, 0.08444832266821796}, {-0.6035447362801623, -0.08507700477960702, 0.017268190785656258, 0.41775530271105493}, -8.127760361685288, -3352.897351591923, 29.57794997881031, 0.8742610571736785}}, Dbase, {{4, 76, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
  check("chaikin_money_flow(50)", ChaikinMoneyFlow(50), "hlcv", 'W', 50L, {{49, 271, 0.13445819310266557, {0.1291559968321762, 0.03549438829163606, -0.07658465830877394}, {-0.16710195815415368, -0.1472986551753675, -0.13599824186031081, -0.12794557407910462}, -10.161787706691799, -3257.6635772699296, 2.8359814740675833, 0.21270600414078675}}, Dbase, {{49, 31, 0.0, {NaN, NaN, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
}

TEST(mfi) {
  check("mfi(20)", Mfi(20), "hlcv", 'W', 21L, {{20, 300, 74.72159556799086, {70.0964717211528, 86.91791773973351, 21.82567187926132}, {46.432454996191744, 50.653313440283554, 43.975519575858215, 39.25942890241203}, 15423.006508244363, 2484005.33771369, 890596.6197577263, 91.8421649480418}}, Dbase, {{-1, 0, NaN, {NaN, NaN, NaN}, {NaN, NaN, NaN, NaN}, 0.0, 0.0, 0.0, 1.0}});
  check("mfi(5)", Mfi(5), "hlcv", 'W', 6L, {{5, 315, 75.60199469516553, {100.0, 100.0, 22.19167527623584}, {36.713280691358094, 21.002485831081326, 18.406437165966643, 22.335689904678677}, 16251.663575932496, 2458253.1181001407, 1089441.11171563, 100.00000000000001}}, Dbase, {{-1, 0, NaN, {NaN, NaN, NaN}, {NaN, NaN, NaN, NaN}, 0.0, 0.0, 0.0, 1.0}});
  check("mfi(50)", Mfi(50), "hlcv", 'W', 51L, {{50, 270, 67.61568775184497, {66.3133755007895, 55.379183150113754, 53.85680631164713}, {39.15827277005083, 40.955784913298075, 41.35961181492025, 41.91813358897668}, 13776.664031436012, 2454932.371132, 739498.4576695155, 69.77945138731125}}, Dbase, {{-1, 0, NaN, {NaN, NaN, NaN}, {NaN, NaN, NaN, NaN}, 0.0, 0.0, 0.0, 1.0}});
}

TEST(rolling_vwap) {
  check("rolling_vwap(20)", RollingVwap(20), "hlcv", 'W', 20L, {{19, 301, 101.38918176825919, {113.87699813670687, 110.31294763414348, 112.18855539674979}, {97.6265820802005, 97.64299313358302, 97.64871362557761, 97.61539688616641}, 32811.35558869627, 5539863.34003914, 3585399.5974783185, 115.85263829534664}}, Dbase, {{19, 61, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 6100.0, 305000.0, 610000.0, 100.0}});
  check("rolling_vwap(5)", RollingVwap(5), "hlcv", 'W', 5L, {{4, 316, 100.43174097664543, {116.60983077265642, 112.11238588699727, 110.73686251696724}, {97.63932486297958, 97.26750309789342, 97.01144056322772, 96.76769911504425}, 34307.45624547898, 5533538.413074391, 3735453.479815075, 117.20538922155689}}, Dbase, {{4, 76, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 7600.0, 323000.0, 760000.0, 100.0}});
  check("rolling_vwap(50)", RollingVwap(50), "hlcv", 'W', 50L, {{49, 271, 104.75040895726949, {111.41134946828015, 107.21359826806422, 113.73246351505745}, {99.1150464880788, 98.96272081546054, 98.73678741437362, 98.58050449562177}, 29767.949670035898, 5484208.553703953, 3274334.08255012, 114.8151214847655}}, Dbase, {{49, 31, 100.0, {NaN, NaN, 100.0}, {100.0, 100.0, 100.0, 100.0}, 3100.0, 201500.0, 310000.0, 100.0}});
}

TEST(relative_volume) {
  check("relative_volume(20)", RelativeVolume(20), "v", 'W', 20L, {{19, 301, 1.0214168039538716, {1.009120329508679, 1.2786192321239873, 1.2228045100841671}, {0.42857142857142855, 0.850187265917603, 1.2851255151742225, 0.6584992343032159}, 299.5422937152482, 50716.62919829798, 337.1487216118068, 1.9729514717581544}}, Dbase, {{19, 61, 1.0, {1.0, 1.0, 1.0}, {1.0, 1.0, 1.0, 1.0}, 61.0, 3050.0, 61.0, 1.0}});
  check("relative_volume(5)", RelativeVolume(5), "v", 'W', 5L, {{4, 316, 0.5159235668789809, {1.14562458249833, 1.3434492968171725, 1.1198371146015125}, {0.4260089686098655, 1.054832713754647, 1.3931762794476035, 0.8456243854473943}, 314.73481083278546, 51178.16805336147, 348.983074652698, 2.0284995808885165}}, Dbase, {{4, 76, 1.0, {1.0, 1.0, 1.0}, {1.0, 1.0, 1.0, 1.0}, 76.0, 3230.0, 76.0, 1.0}});
  check("relative_volume(50)", RelativeVolume(50), "v", 'W', 50L, {{49, 271, 0.9218117912328403, {1.109816864039345, 1.1671275159153753, 1.2449071978270712}, {0.39353769676884837, 0.7852497578524975, 1.1947056774642981, 0.6056764560884569}, 269.1592708342132, 49533.681746595925, 302.4013894164258, 1.7174515235457064}}, Dbase, {{49, 31, 1.0, {NaN, NaN, 1.0}, {1.0, 1.0, 1.0, 1.0}, 31.0, 2015.0, 31.0, 1.0}});
}

TEST(chaikin_oscillator) {
  check("chaikin_oscillator(3, 10)", ChaikinOscillator(3, 10), "hlcv", 'R', -1L, {{9, 311, 4009.040426587302, {1887.5314466665768, 128.7326913751367, -1024.5427222969538}, {-2671.516027570302, -1573.369444174903, -981.094074224522, -102.33650704259344}, -82621.59357202599, -37090044.46361365, 1260291029.5508258, 5288.60170444297}}, Dbase, {{9, 71, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
  check("chaikin_oscillator(5, 20)", ChaikinOscillator(5, 20), "hlcv", 'R', -1L, {{19, 301, 6045.356656649997, {3397.025644057456, 1310.0635019440888, -2872.33922683806}, {-3231.0379878509702, -2708.9679972411614, -2308.0696537863187, -1583.4620925346244}, -208234.85768163216, -77117758.68781707, 2744635156.8286147, 6778.832788159174}}, Dbase, {{19, 61, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
}

TEST(vwap) {
  check("vwap()", Vwap(), "hlcv", 'R', -1L, {{0, 320, 99.33333333333333, {108.16827334188447, 108.46879715751638, 110.3663607934442}, {108.54192366492691, 108.51396748429254, 108.47167810791447, 108.45043607743027}, 34538.74625325938, 5607661.500947754, 3730385.8992546825, 110.38073532182645}}, Dbase, {{0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}});
}

TEST(vwap_price) {
  check("vwap_price()", VwapPrice(), "cv", 'R', -1L, {{0, 320, 99.0, {108.22350489017155, 108.4832239278953, 110.37352256385674}, {108.53374716642944, 108.50680536856278, 108.46454173872033, 108.44436220406541}, 34545.66832528052, 5608227.973916535, 3731856.174657764, 110.38743082120651}}, Dbase, {{0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}});
}

TEST(vwap_anchored) {
  check("vwap_anchored()", VwapAnchored(), "hlcvf", 'R', -1L, {{0, 320, 99.33333333333333, {116.21353446952249, 111.0146658152405, 111.97250931887494}, {97.54073946294062, 97.5140825586543, 97.47292026595468, 97.45171280012237}, 34696.6542031045, 5552350.90451312, 3771800.1639004084, 116.53187453243561}}, Dbase, {{0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}});
}

TEST(vwap_bands) {
  check("vwap_bands(1.0)", VwapBands(1.0), "hlcv", 'R', -1L, {{0, 320, 99.33333333333333, {113.27460766274245, 112.90245806323722, 114.9991007534419}, {114.36816126494301, 114.36123531861158, 114.35073710175205, 114.34547232038095}, 35922.4941771505, 5852668.076603531, 4037373.7141124397, 115.09236516519577}, {0, 320, 99.33333333333333, {108.16827334188444, 108.46879715751639, 110.36636079344426}, {108.54192366492698, 108.51396748429259, 108.47167810791454, 108.45043607743034}, 34538.746253259385, 5607661.500947756, 3730385.8992546843, 110.38073532182652}, {0, 320, 99.33333333333333, {103.06193902102643, 104.03513625179556, 105.73362083344662}, {102.71568606491095, 102.66669964997361, 102.59261911407704, 102.55539983447973}, 33154.998329368274, 5362654.925291982, 3436224.0295523372, 105.86662311190433}}, Dbase, {{0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}, {0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}, {0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}});
  check("vwap_bands(2.0)", VwapBands(2.0), "hlcv", 'R', -1L, {{0, 320, 99.33333333333333, {118.38094198360048, 117.33611896895805, 119.63184071343953}, {120.19439886495906, 120.20850315293056, 120.22979609558956, 120.24050856333156}, 37306.2421010416, 6097674.652259306, 4357187.474125603, 120.24050856333156}, {0, 320, 99.33333333333333, {108.16827334188444, 108.46879715751639, 110.36636079344426}, {108.54192366492698, 108.51396748429259, 108.47167810791454, 108.45043607743034}, 34538.746253259385, 5607661.500947756, 3730385.8992546843, 110.38073532182652}, {0, 320, 99.33333333333333, {97.95560470016841, 99.60147534607474, 101.10088087344899}, {96.88944846489491, 96.81943181565462, 96.71356012023952, 96.66036359152912}, 31771.250405477163, 5117648.349636206, 3154888.105005399, 101.38128119291217}}, Dbase, {{0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}, {0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}, {0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}});
}

TEST(force_index) {
  check("force_index(13)", ForceIndex(13), "cv", 'R', -1L, {{13, 307, 1185.0, {955.4979919400429, 1167.9874129379004, -677.6340612665243}, {-372.1190261170465, -237.88773667175414, -448.903774290075, -261.9175208200643}, 12809.005124920383, -6395912.8241510345, 163856514.3804339, 1868.6235275077142}}, Dbase, {{13, 67, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
  check("force_index(1)", ForceIndex(1), "cv", 'R', -1L, {{1, 319, 1912.5, {1715.0, 4537.5, -2887.5}, {285.0, 567.5, -1715.0, 860.0}, 18347.5, -6952592.5, 1529460893.75, 5625.0}}, Dbase, {{1, 79, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
  check("force_index(5)", ForceIndex(5), "cv", 'R', -1L, {{5, 315, 1037.0, {990.3544597716415, 1758.4119302134754, -868.944639829613}, {-552.4327967987315, -179.12186453248768, -691.0812430216583, -174.05416201443893}, 16621.608324028883, -6799095.511338672, 358611446.9268097, 2683.132796138719}}, Dbase, {{5, 75, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
}

TEST(ease_of_movement) {
  check("ease_of_movement(14, 10000.0)", EaseOfMovement(14, 10000.0), "hlv", 'W', 15L, {{14, 306, -0.16020354334826395, {2.8935441660538896, 1.0456687625716712, -1.3698484008756826}, {-0.275337358243954, -0.4054156133222091, -0.9954772600105182, -1.3897595765312067}, -66.20874770426407, -34385.525611646975, 1043.608744848656, 5.5502043082502235}}, Dbase, {{14, 66, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
  check("ease_of_movement(5, 1000000.0)", EaseOfMovement(5, 1000000.0), "hlv", 'W', 6L, {{5, 315, -75.08334052893849, {193.5716833189752, 173.73389817689454, -120.74697952090426}, {-321.9442983532152, -332.1692472284708, -300.9696473277202, -328.70265732892517}, -8534.53814424252, -3749542.1806910196, 22412790.791582692, 890.9150137291102}}, Dbase, {{5, 75, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
}

TEST(volume_price_trend) {
  check("volume_price_trend()", VolumePriceTrend(), "cv", 'R', -1L, {{0, 320, 0.0, {569.5178395890393, 508.8539375229541, 468.5920926162548}, {190.93391615286137, 196.7844316167789, 179.1494701771902, 188.0383590660791}, 125251.8820797246, 20370457.958513282, 55597883.35258112, 629.0648924548169}}, Dbase, {{0, 80, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
}

TEST(nvi) {
  check("nvi(1000.0)", Nvi(1000.0), "cv", 'R', -1L, {{0, 320, 1000.0, {1080.6785499509315, 1052.9808857780124, 1023.930530468214}, {937.0950506989526, 937.0950506989526, 937.0950506989526, 941.937919178017}, 329510.50113418675, 52459737.6929603, 339718616.46700835, 1087.591205920767}}, Dbase, {{0, 80, 1000.0, {1000.0, 1000.0, 1000.0}, {1000.0, 1000.0, 1000.0, 1000.0}, 80000.0, 3240000.0, 80000000.0, 1000.0}});
  check("nvi(100.0)", Nvi(100.0), "cv", 'R', -1L, {{0, 320, 100.0, {108.06785499509309, 105.29808857780118, 102.39305304682134}, {93.70950506989522, 93.70950506989522, 93.70950506989522, 94.19379191780165}, 32951.050113418656, 5245973.769296027, 3397186.1646700795, 108.75912059207663}}, Dbase, {{0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}});
}

TEST(pvi) {
  check("pvi(1000.0)", Pvi(1000.0), "cv", 'R', -1L, {{0, 320, 1000.0, {1095.9257351755623, 1086.3819176491286, 1087.609296235294}, {1045.5694745876397, 1048.2642412747211, 1042.874707900558, 1042.874707900558}, 340167.3821658168, 54608706.37838677, 361856338.39314324, 1119.7391415017494}}, Dbase, {{0, 80, 1000.0, {1000.0, 1000.0, 1000.0}, {1000.0, 1000.0, 1000.0, 1000.0}, 80000.0, 3240000.0, 80000000.0, 1000.0}});
  check("pvi(100.0)", Pvi(100.0), "cv", 'R', -1L, {{0, 320, 100.0, {109.5925735175562, 108.63819176491283, 108.76092962352934}, {104.5569474587639, 104.82642412747205, 104.28747079005575, 104.28747079005575}, 34016.73821658167, 5460870.637838675, 3618563.3839314296, 111.97391415017486}}, Dbase, {{0, 80, 100.0, {100.0, 100.0, 100.0}, {100.0, 100.0, 100.0, 100.0}, 8000.0, 324000.0, 800000.0, 100.0}});
}

TEST(volume_oscillator) {
  check("volume_oscillator(5, 10)", VolumeOscillator(5, 10), "v", 'R', -1L, {{9, 311, 16.865144397101126, {1.1386669972274779, 0.6029413171616586, 5.239180297984146}, {-12.038641936991247, -9.550114958594362, -0.31997007297702895, -5.829351351312278}, -138.5912784382026, -34439.835182707255, 14490.023434849349, 18.801790446074744}}, Dbase, {{9, 71, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
  check("volume_oscillator(3, 20)", VolumeOscillator(3, 20), "v", 'R', -1L, {{19, 301, 7.211297007460696, {5.402438183079197, 3.2790902430759763, 15.004939910211535}, {-31.799700598347354, -22.39914791569195, 0.8939871638298966, -14.906382881595919}, -247.25596967741976, -56561.652612419544, 85877.48062830321, 48.7883725474397}}, Dbase, {{19, 61, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
}

TEST(klinger) {
  check("klinger(34, 55, 13)", Klinger(34, 55, 13), "hlcv", 'R', -1L, {{55, 265, -2270.6975815376572, {7697.730969878292, 21441.516833802285, -22961.5191024757}, {3624.775939721083, 4995.737176564733, 3725.1292362012573, 3152.7504973180985}, -875031.0379053405, -161155933.2489523, 58245935859.52878, 34329.06973861191}, {67, 253, -7940.688607191675, {5872.918630527898, 18520.31168127975, -19706.19002705654}, {4245.419529243768, 4352.607764575335, 4262.96797480761, 4104.365478023394}, -852013.0991303308, -171185672.46641874, 41688401336.88754, 22400.778691774594}}, Dbase, {{55, 25, 0.0, {NaN, NaN, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}, {67, 13, 0.0, {NaN, NaN, NaN}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
  check("klinger(5, 10, 3)", Klinger(5, 10, 3), "hlcv", 'R', -1L, {{10, 310, 3483.668427972385, {-16692.36920222184, 12632.123254700069, -10450.743788388048}, {-12103.169774216985, 2833.233008623669, -6916.679517497934, -7640.795749799821}, -175063.49792080207, -21508564.6264613, 315318860334.0147, 90635.99923224279}, {12, 308, 895.1852311138888, {-13798.340131028268, 5416.739043568865, 4658.168864119807}, {-9036.421874552796, -3101.5944329645636, -5009.136975231249, -6324.966362515535}, -169633.71678940044, -19651882.807395812, 212038339553.35367, 76240.34337294605}}, Dbase, {{10, 70, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}, {12, 68, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
}

TEST(williams_ad) {
  check("williams_ad()", WilliamsAd(), "hlc", 'R', -1L, {{0, 320, 0.0, {21.5, 15.0, 12.25}, {-5.25, -4.0, -5.0, -3.25}, 3242.0, 451725.25, 49521.25, 22.75}}, Dbase, {{0, 80, 0.0, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 1.0}});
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

TEST(hand_volume) {
  // OBV: first row = volume, then +/- volume with the close direction
  CHECK_NEAR(feed(Obv(), {{10, 5}, {11, 3}, {10, 2}, {10, 4}}), 6.0, 1e-15);
  // accumulation / distribution: close at the high -> +volume; close at the low -> -volume
  CHECK_NEAR(feed(AdLine(), {{10, 8, 10, 100}}), 100.0, 1e-15);
  CHECK_NEAR(feed(AdLine(), {{10, 8, 10, 100}, {10, 8, 8, 40}}), 60.0, 1e-15);
  // Chaikin money flow(2): money flow multipliers +1 and -1 with equal volume -> 0
  CHECK_ABS(feed(ChaikinMoneyFlow(2), {{10, 8, 10, 100}, {10, 8, 8, 100}}), 0.0, 1e-15);
  // VWAP: (10 * 1 + 20 * 3) / 4 (h = l = c)
  CHECK_NEAR(feed(Vwap(), {{10, 10, 10, 1}, {20, 20, 20, 3}}), 17.5, 1e-14);
  // MFI(2): typical prices 10, 11, 10.5 with volume 1: positive flow 11, negative flow 10.5 -> 100 * 11 / 21.5
  CHECK_NEAR(feed(Mfi(2), {{10, 10, 10, 1}, {11, 11, 11, 1}, {10.5, 10.5, 10.5, 1}}), 100.0 * 11.0 / 21.5, 1e-13);
  // on-balance style indices start at their initial value
  CHECK_NEAR(feed(Nvi(1000.0), {{10, 5}}), 1000.0, 1e-15);
  CHECK_NEAR(feed(Pvi(1000.0), {{10, 5}, {11, 6}}), 1100.0, 1e-13);
  CHECK_NEAR(feed(Nvi(1000.0), {{10, 5}, {11, 6}}), 1000.0, 1e-13);
  // volume price trend: + volume * relative price change
  CHECK_NEAR(feed(VolumePriceTrend(), {{10, 5}, {11, 6}}), 0.6, 1e-13);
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


"""Reference implementations for indicators_volume (numpy / plain python loops) and the test case table."""
import math
import numpy as np
from ref_common import *


def clv(h, l, c):
    r = h - l
    return np.where(r > 0, ((c - l) - (h - c)) / np.where(r > 0, r, 1.0), 0.0)


def obv(c, v):
    out = np.zeros(len(c))
    out[0] = v[0]
    for i in range(1, len(c)):
        out[i] = out[i - 1] + (v[i] if c[i] > c[i - 1] else (-v[i] if c[i] < c[i - 1] else 0.0))
    return out


def ad_line(h, l, c, v):
    return np.cumsum(clv(h, l, c) * v)


def cmf(h, l, c, v, n):
    return rsum(clv(h, l, c) * v, n) / rsum(v, n)


def chaikin_osc(h, l, c, v, f, s):
    ad = ad_line(h, l, c, v)
    return ema(ad, f) - ema(ad, s)


def mfi(h, l, c, v, n):
    tp = (h + l + c) / 3.0
    fl = tp * v
    pos, neg = nan_arr(len(h)), nan_arr(len(h))
    for i in range(1, len(h)):
        pos[i] = fl[i] if tp[i] > tp[i - 1] else 0.0
        neg[i] = fl[i] if tp[i] < tp[i - 1] else 0.0
    sp, sn = rsum(pos, n), rsum(neg, n)
    out = nan_arr(len(h))
    for i in range(len(h)):
        if not np.isnan(sp[i]) and sp[i] + sn[i] > 0:
            out[i] = 100.0 * sp[i] / (sp[i] + sn[i])
    return out


def vwap(h, l, c, v):
    tp = (h + l + c) / 3.0
    return np.cumsum(tp * v) / np.cumsum(v)


def vwap_price(x, v):
    return np.cumsum(x * v) / np.cumsum(v)


def vwap_anchored(h, l, c, v, f):
    tp = (h + l + c) / 3.0
    out = nan_arr(len(h))
    pv = vv = 0.0
    for i in range(len(h)):
        if f[i] != 0:
            pv = vv = 0.0
        pv += tp[i] * v[i]
        vv += v[i]
        out[i] = pv / vv if vv > 0 else NaN
    return out


def vwap_bands(h, l, c, v, k):
    tp = (h + l + c) / 3.0
    N = len(h)
    m, u, lo = nan_arr(N), nan_arr(N), nan_arr(N)
    for i in range(N):
        w = v[:i + 1]
        mean = float(np.sum(tp[:i + 1] * w) / np.sum(w))
        sd = math.sqrt(max(float(np.sum(w * (tp[:i + 1] - mean) ** 2) / np.sum(w)), 0.0))
        m[i], u[i], lo[i] = mean, mean + k * sd, mean - k * sd
    return [u, m, lo]


def rolling_vwap(h, l, c, v, n):
    tp = (h + l + c) / 3.0
    return rsum(tp * v, n) / rsum(v, n)


def force_index(c, v, n):
    d = nan_arr(len(c))
    d[1:] = np.diff(c) * v[1:]
    return ema(d, n)


def ease_of_movement(h, l, v, n, scale):
    mid = (h + l) / 2.0
    dm = mid - delay(mid, 1)
    return sma(dm * (h - l) * scale / v, n)


def vpt(c, v):
    out = np.zeros(len(c))
    for i in range(1, len(c)):
        out[i] = out[i - 1] + v[i] * (c[i] - c[i - 1]) / c[i - 1]
    return out


def nvi(c, v, start, neg):
    out = np.zeros(len(c))
    out[0] = start
    for i in range(1, len(c)):
        move = (v[i] < v[i - 1]) if neg else (v[i] > v[i - 1])
        out[i] = out[i - 1] + (out[i - 1] * (c[i] - c[i - 1]) / c[i - 1] if move else 0.0)
    return out


def volume_oscillator(v, f, s):
    ef, es = ema(v, f), ema(v, s)
    return 100.0 * (ef - es) / es


def klinger(h, l, c, v, f, s, g):
    N = len(h)
    hlc, dm = h + l + c, h - l
    vf = nan_arr(N)
    trend_prev, cm_prev = None, 0.0
    for i in range(1, N):
        trend = 1.0 if hlc[i] > hlc[i - 1] else -1.0
        cm = (cm_prev + dm[i]) if (trend_prev is not None and trend == trend_prev) else (dm[i - 1] + dm[i])
        vf[i] = v[i] * abs(2.0 * (dm[i] / cm if cm != 0 else 0.0) - 1.0) * trend * 100.0
        trend_prev, cm_prev = trend, cm
    kvo = ema(vf, f) - ema(vf, s)
    return [kvo, smooth(kvo, 2.0 / (g + 1.0), g)]


def relative_volume(v, n):
    m = sma(v, n)
    return v / m


def williams_ad(h, l, c):
    out = np.zeros(len(c))
    for i in range(1, len(c)):
        if c[i] > c[i - 1]:
            out[i] = out[i - 1] + c[i] - min(l[i], c[i - 1])
        elif c[i] < c[i - 1]:
            out[i] = out[i - 1] + c[i] - max(h[i], c[i - 1])
        else:
            out[i] = out[i - 1]
    return out


def cases():
    cs = []

    def add(group, label, ctor, feed, pol, mem, fn):
        cs.append(dict(group=group, label=label, ctor=ctor, feed=feed, pol=pol, mem=mem, fn=fn))

    add("obv", "obv()", "Obv()", "cv", 'R', -1, lambda d: [obv(d["c"], d["v"])])
    add("ad_line", "ad_line()", "AdLine()", "hlcv", 'R', -1, lambda d: [ad_line(d["h"], d["l"], d["c"], d["v"])])
    for n in (20, 5, 50):
        add("chaikin_money_flow", f"chaikin_money_flow({n})", f"ChaikinMoneyFlow({n})", "hlcv", 'W', n, lambda d, n=n: [cmf(d["h"], d["l"], d["c"], d["v"], n)])
        add("mfi", f"mfi({n})", f"Mfi({n})", "hlcv", 'W', n + 1, lambda d, n=n: [mfi(d["h"], d["l"], d["c"], d["v"], n)])
        add("rolling_vwap", f"rolling_vwap({n})", f"RollingVwap({n})", "hlcv", 'W', n, lambda d, n=n: [rolling_vwap(d["h"], d["l"], d["c"], d["v"], n)])
        add("relative_volume", f"relative_volume({n})", f"RelativeVolume({n})", "v", 'W', n, lambda d, n=n: [relative_volume(d["v"], n)])
    for f, s in ((3, 10), (5, 20)):
        add("chaikin_oscillator", f"chaikin_oscillator({f}, {s})", f"ChaikinOscillator({f}, {s})", "hlcv", 'R', -1, lambda d, f=f, s=s: [chaikin_osc(d["h"], d["l"], d["c"], d["v"], f, s)])
    add("vwap", "vwap()", "Vwap()", "hlcv", 'R', -1, lambda d: [vwap(d["h"], d["l"], d["c"], d["v"])])
    add("vwap_price", "vwap_price()", "VwapPrice()", "cv", 'R', -1, lambda d: [vwap_price(d["c"], d["v"])])
    add("vwap_anchored", "vwap_anchored()", "VwapAnchored()", "hlcvf", 'R', -1, lambda d: [vwap_anchored(d["h"], d["l"], d["c"], d["v"], d["f"])])
    for k in (1.0, 2.0):
        add("vwap_bands", f"vwap_bands({k})", f"VwapBands({k})", "hlcv", 'R', -1, lambda d, k=k: vwap_bands(d["h"], d["l"], d["c"], d["v"], k))
    for n in (13, 1, 5):
        add("force_index", f"force_index({n})", f"ForceIndex({n})", "cv", 'R', -1, lambda d, n=n: [force_index(d["c"], d["v"], n)])
    for n, sc in ((14, 10000.0), (5, 1000000.0)):
        add("ease_of_movement", f"ease_of_movement({n}, {sc})", f"EaseOfMovement({n}, {sc})", "hlv", 'W', n + 1, lambda d, n=n, sc=sc: [ease_of_movement(d["h"], d["l"], d["v"], n, sc)])
    add("volume_price_trend", "volume_price_trend()", "VolumePriceTrend()", "cv", 'R', -1, lambda d: [vpt(d["c"], d["v"])])
    for st in (1000.0, 100.0):
        add("nvi", f"nvi({st})", f"Nvi({st})", "cv", 'R', -1, lambda d, st=st: [nvi(d["c"], d["v"], st, True)])
        add("pvi", f"pvi({st})", f"Pvi({st})", "cv", 'R', -1, lambda d, st=st: [nvi(d["c"], d["v"], st, False)])
    for f, s in ((5, 10), (3, 20)):
        add("volume_oscillator", f"volume_oscillator({f}, {s})", f"VolumeOscillator({f}, {s})", "v", 'R', -1, lambda d, f=f, s=s: [volume_oscillator(d["v"], f, s)])
    for f, s, g in ((34, 55, 13), (5, 10, 3)):
        add("klinger", f"klinger({f}, {s}, {g})", f"Klinger({f}, {s}, {g})", "hlcv", 'R', -1, lambda d, f=f, s=s, g=g: klinger(d["h"], d["l"], d["c"], d["v"], f, s, g))
    add("williams_ad", "williams_ad()", "WilliamsAd()", "hlc", 'R', -1, lambda d: [williams_ad(d["h"], d["l"], d["c"])])
    return cs

#endif

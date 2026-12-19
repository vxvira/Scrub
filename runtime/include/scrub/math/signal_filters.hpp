// Digital filters and signal conditioning: window functions, FIR design (windowed sinc), RBJ biquad designs, Butterworth / Chebyshev I / II
// IIR design as second-order sections, lfilter / filtfilt / sosfilt, frequency response and group delay, median / Gaussian / Wiener
// smoothing, matched filter, peak finding (height, distance, prominence, width), zero crossings, resampling and envelopes.
//
// Conventions (namespace scrub::math::sig)
//  * Window functions: symmetric = true is the "filter design" window (scipy fftbins = False, first and last values mirror each other);
//    symmetric = false is the periodic window for spectral analysis (the symmetric window of length n + 1 without its last value).
//  * Filters are given as transfer-function coefficients b (numerator) and a (denominator), a[0] != 0, or as second-order sections:
//    a matrix with one row [b0 b1 b2 a0 a1 a2] per section.  Digital frequencies are in Hz with sampling rate fs (default 2: cutoffs are
//    then fractions of the Nyquist frequency, as in scipy).
//  * Series filters return a series of the input length and propagate NaN through the recursion; bad arguments give an empty series (or an
//    empty matrix) and never throw.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "../core.hpp"
#include "bits.hpp"
#include "constants.hpp"

namespace scrub::math::sig {

using scrub::f64;
using scrub::i64;
using scrub::Inf;
using scrub::Matrix;
using scrub::NaN;
using scrub::Span;
using scrub::Vec;

namespace detail {

constexpr f64 kPiF = scrub::math::constants::pi;
inline Vec nanv(std::size_t n) { return Vec(n, NaN); }
inline bool finite_all(Span x) {
  for (const f64 v : x)
    if (!scrub::is_finite(v)) return false;
  return true;
}
inline f64 nsinc(f64 x) {  // sin(pi x) / (pi x)
  if (x == 0.0) return 1.0;
  const f64 t = kPiF * x;
  return std::sin(t) / t;
}
// modified Bessel function of the first kind, order 0 (power series; converges quickly for the beta values used by Kaiser windows)
inline f64 bessel_i0(f64 x) {
  const f64 q = 0.25 * x * x;
  f64 term = 1.0, sum = 1.0;
  for (int k = 1; k < 500; ++k) {
    term *= q / (static_cast<f64>(k) * static_cast<f64>(k));
    sum += term;
    if (term < sum * 1e-17) break;
  }
  return sum;
}

// ---------------------------------------------------------------- windows (symmetric windows of length M >= 2)
inline Vec general_cosine(i64 M, std::initializer_list<f64> a) {
  Vec w(static_cast<std::size_t>(M), 0.0);
  const f64 step = 2.0 * kPiF / static_cast<f64>(M - 1);
  for (i64 n = 0; n < M; ++n) {
    const f64 fac = -kPiF + static_cast<f64>(n) * step;
    f64 s = 0.0;
    int k = 0;
    for (const f64 c : a) s += c * std::cos(static_cast<f64>(k++) * fac);
    w[static_cast<std::size_t>(n)] = s;
  }
  return w;
}
inline std::string lower_name(std::string_view s) {
  std::string r;
  for (const char c : s) r.push_back((c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c);
  return r;
}
// "kaiser(8.6)" -> kind "kaiser", parameter 8.6
inline bool split_window_name(std::string_view s, std::string& kind, f64& p, bool& has_p) {
  has_p = false;
  p = 0.0;
  const auto open = s.find('(');
  std::string_view name = s;
  if (open != std::string_view::npos) {
    if (s.empty() || s.back() != ')') return false;
    name = s.substr(0, open);
    const std::string num(s.substr(open + 1, s.size() - open - 2));
    char* end = nullptr;
    p = std::strtod(num.c_str(), &end);
    if (num.empty() || end == num.c_str() || *end != '\0') return false;
    has_p = true;
  }
  kind = lower_name(name);
  std::string k2;
  for (const char c : kind)
    if (c != ' ' && c != '-' && c != '_') k2.push_back(c);
  kind = k2;
  if (kind == "hanning") kind = "hann";
  else if (kind == "blackmanharris") kind = "blackmanharris";
  else if (kind == "triang") kind = "triangular";
  else if (kind == "boxcar" || kind == "rect" || kind == "ones") kind = "rectangular";
  else if (kind == "bartlet") kind = "bartlett";
  return true;
}
// symmetric window of length M >= 2; returns empty for an unknown kind or a missing / invalid parameter
inline Vec window_sym(const std::string& kind, i64 M, f64 p, bool has_p) {
  Vec w;
  const f64 Mf = static_cast<f64>(M);
  if (kind == "hann") return general_cosine(M, {0.5, 0.5});
  if (kind == "hamming") return general_cosine(M, {0.54, 0.46});
  if (kind == "blackman") return general_cosine(M, {0.42, 0.50, 0.08});
  if (kind == "blackmanharris") return general_cosine(M, {0.35875, 0.48829, 0.14128, 0.01168});
  if (kind == "nuttall") return general_cosine(M, {0.3635819, 0.4891775, 0.1365995, 0.0106411});
  if (kind == "flattop") return general_cosine(M, {0.21557895, 0.41663158, 0.277263158, 0.083578947, 0.006947368});
  w.assign(static_cast<std::size_t>(M), 1.0);
  if (kind == "rectangular") return w;
  if (kind == "bartlett") {
    for (i64 n = 0; n < M; ++n) {
      const f64 nf = static_cast<f64>(n);
      w[static_cast<std::size_t>(n)] = (nf <= (Mf - 1.0) / 2.0) ? 2.0 * nf / (Mf - 1.0) : 2.0 - 2.0 * nf / (Mf - 1.0);
    }
    return w;
  }
  if (kind == "triangular") {
    for (i64 n = 1; n <= (M + 1) / 2; ++n) {
      const f64 v = (M % 2 == 0) ? (2.0 * static_cast<f64>(n) - 1.0) / Mf : 2.0 * static_cast<f64>(n) / (Mf + 1.0);
      w[static_cast<std::size_t>(n - 1)] = v;
      w[static_cast<std::size_t>(M - n)] = v;
    }
    return w;
  }
  if (kind == "cosine") {
    for (i64 n = 0; n < M; ++n) w[static_cast<std::size_t>(n)] = std::sin(kPiF * (static_cast<f64>(n) + 0.5) / Mf);
    return w;
  }
  if (kind == "lanczos") {
    for (i64 n = 0; n < M; ++n) w[static_cast<std::size_t>(n)] = nsinc(2.0 * static_cast<f64>(n) / (Mf - 1.0) - 1.0);
    return w;
  }
  if (kind == "bohman") {
    w.assign(static_cast<std::size_t>(M), 0.0);
    for (i64 n = 1; n + 1 < M; ++n) {
      const f64 fac = std::fabs(-1.0 + 2.0 * static_cast<f64>(n) / (Mf - 1.0));
      w[static_cast<std::size_t>(n)] = (1.0 - fac) * std::cos(kPiF * fac) + std::sin(kPiF * fac) / kPiF;
    }
    return w;
  }
  if (kind == "parzen") {
    for (i64 i = 0; i < M; ++i) {
      const f64 n = -(Mf - 1.0) / 2.0 + static_cast<f64>(i);
      const f64 an = std::fabs(n) / (Mf / 2.0);
      w[static_cast<std::size_t>(i)] = std::fabs(n) <= (Mf - 1.0) / 4.0 ? 1.0 - 6.0 * an * an + 6.0 * an * an * an : 2.0 * std::pow(1.0 - an, 3.0);
    }
    return w;
  }
  if (kind == "kaiser") {
    if (!has_p || !(p >= 0.0)) return Vec{};
    const f64 alpha = (Mf - 1.0) / 2.0, den = bessel_i0(p);
    for (i64 n = 0; n < M; ++n) {
      const f64 r = (static_cast<f64>(n) - alpha) / alpha;
      w[static_cast<std::size_t>(n)] = bessel_i0(p * std::sqrt(std::max(0.0, 1.0 - r * r))) / den;
    }
    return w;
  }
  if (kind == "gaussian") {
    if (!has_p || !(p > 0.0)) return Vec{};
    for (i64 n = 0; n < M; ++n) {
      const f64 t = static_cast<f64>(n) - (Mf - 1.0) / 2.0;
      w[static_cast<std::size_t>(n)] = std::exp(-t * t / (2.0 * p * p));
    }
    return w;
  }
  if (kind == "tukey") {
    const f64 alpha = has_p ? p : 0.5;
    if (!(alpha == alpha)) return Vec{};
    if (alpha <= 0.0) return w;
    if (alpha >= 1.0) return general_cosine(M, {0.5, 0.5});
    const i64 width = static_cast<i64>(std::floor(alpha * (Mf - 1.0) / 2.0));
    for (i64 n = 0; n < M; ++n) {
      const f64 nf = static_cast<f64>(n);
      f64 v = 1.0;
      if (n <= width) v = 0.5 * (1.0 + std::cos(kPiF * (-1.0 + 2.0 * nf / alpha / (Mf - 1.0))));
      else if (n >= M - width - 1) v = 0.5 * (1.0 + std::cos(kPiF * (-2.0 / alpha + 1.0 + 2.0 * nf / alpha / (Mf - 1.0))));
      w[static_cast<std::size_t>(n)] = v;
    }
    return w;
  }
  return Vec{};
}
inline Vec make_window_kp(const std::string& kind, i64 n, bool symmetric, f64 p, bool has_p) {
  if (has_p && kind != "kaiser" && kind != "gaussian" && kind != "tukey") return Vec{};  // only these take a parameter
  if (n < 0) return Vec{};
  if (n == 0) return Vec{};
  if (n == 1) return window_sym(kind, 2, p, has_p).empty() ? Vec{} : Vec{1.0};
  Vec w = window_sym(kind, symmetric ? n : n + 1, p, has_p);
  if (!symmetric && !w.empty()) w.pop_back();
  return w;
}
inline Vec make_window(std::string_view spec, i64 n, bool symmetric) {
  std::string kind;
  f64 p;
  bool has_p;
  if (!split_window_name(spec, kind, p, has_p)) return Vec{};
  return make_window_kp(kind, n, symmetric, p, has_p);
}

}  // namespace detail

// ===============================================================================================================
// Window functions
// ===============================================================================================================
inline Vec hann_window(i64 n, bool symmetric = true) { return detail::make_window("hann", n, symmetric); }
inline Vec hamming_window(i64 n, bool symmetric = true) { return detail::make_window("hamming", n, symmetric); }
inline Vec blackman_window(i64 n, bool symmetric = true) { return detail::make_window("blackman", n, symmetric); }
inline Vec blackman_harris_window(i64 n, bool symmetric = true) { return detail::make_window("blackmanharris", n, symmetric); }
inline Vec nuttall_window(i64 n, bool symmetric = true) { return detail::make_window("nuttall", n, symmetric); }
inline Vec flattop_window(i64 n, bool symmetric = true) { return detail::make_window("flattop", n, symmetric); }
inline Vec bartlett_window(i64 n, bool symmetric = true) { return detail::make_window("bartlett", n, symmetric); }
inline Vec triangular_window(i64 n, bool symmetric = true) { return detail::make_window("triangular", n, symmetric); }
inline Vec rectangular_window(i64 n, bool symmetric = true) { return detail::make_window("rectangular", n, symmetric); }
inline Vec cosine_window(i64 n, bool symmetric = true) { return detail::make_window("cosine", n, symmetric); }
inline Vec bohman_window(i64 n, bool symmetric = true) { return detail::make_window("bohman", n, symmetric); }
inline Vec parzen_window(i64 n, bool symmetric = true) { return detail::make_window("parzen", n, symmetric); }
inline Vec lanczos_window(i64 n, bool symmetric = true) { return detail::make_window("lanczos", n, symmetric); }
inline Vec kaiser_window(i64 n, f64 beta, bool symmetric = true) {
  if (!(beta >= 0.0) || !scrub::is_finite(beta)) return Vec{};
  return detail::make_window_kp("kaiser", n, symmetric, beta, true);
}
inline Vec tukey_window(i64 n, f64 alpha = 0.5, bool symmetric = true) {
  if (!(alpha == alpha)) return Vec{};
  return detail::make_window_kp("tukey", n, symmetric, alpha, true);
}
inline Vec gaussian_window(i64 n, f64 std_dev, bool symmetric = true) {
  if (!(std_dev > 0.0) || !scrub::is_finite(std_dev)) return Vec{};
  return detail::make_window_kp("gaussian", n, symmetric, std_dev, true);
}
// window by name: "hann", "hamming", "blackman", "blackmanharris", "nuttall", "flattop", "bartlett", "triangular", "rectangular", "cosine",
// "bohman", "parzen", "lanczos", "kaiser(beta)", "gaussian(std)", "tukey(alpha)" (tukey alone means alpha 0.5)
inline Vec window_function(std::string_view name, i64 n, bool symmetric = true) { return detail::make_window(name, n, symmetric); }
// multiply a series by a window (periodic form by default, the right choice before an FFT); the series length sets the window length
inline Vec apply_window(Span x, std::string_view name, bool symmetric = false) {
  const Vec w = detail::make_window(name, static_cast<i64>(x.size()), symmetric);
  if (w.size() != x.size()) return Vec{};
  Vec out(x.size());
  for (std::size_t i = 0; i < x.size(); ++i) out[i] = x[i] * w[i];
  return out;
}
// coherent gain of a window: mean(w) (the amplitude scaling of a sine at a bin centre)
inline f64 window_coherent_gain(Span w) {
  if (w.empty() || !detail::finite_all(w)) return NaN;
  f64 s = 0.0;
  for (const f64 v : w) s += v;
  return s / static_cast<f64>(w.size());
}
// equivalent noise bandwidth in bins: N sum(w^2) / sum(w)^2
inline f64 window_enbw(Span w) {
  if (w.empty() || !detail::finite_all(w)) return NaN;
  f64 s = 0.0, s2 = 0.0;
  for (const f64 v : w) {
    s += v;
    s2 += v * v;
  }
  return s == 0.0 ? NaN : static_cast<f64>(w.size()) * s2 / (s * s);
}

// ===============================================================================================================
// FIR design (scipy.signal.firwin)
// ===============================================================================================================
namespace detail {
// bands: pairs (left, right) of normalised frequencies (1 = Nyquist); scale: normalise the gain at the passband reference frequency to 1
inline Vec firwin_core(i64 numtaps, const std::vector<std::pair<f64, f64>>& bands, std::string_view window) {
  const Vec win = make_window(window, numtaps, true);
  if (win.size() != static_cast<std::size_t>(numtaps)) return Vec{};
  const f64 alpha = 0.5 * static_cast<f64>(numtaps - 1);
  Vec h(static_cast<std::size_t>(numtaps), 0.0);
  for (i64 i = 0; i < numtaps; ++i) {
    const f64 m = static_cast<f64>(i) - alpha;
    f64 s = 0.0;
    for (const auto& [l, r] : bands) s += r * nsinc(r * m) - l * nsinc(l * m);
    h[static_cast<std::size_t>(i)] = s * win[static_cast<std::size_t>(i)];
  }
  const f64 left = bands[0].first, right = bands[0].second;
  const f64 sf = left == 0.0 ? 0.0 : (right == 1.0 ? 1.0 : 0.5 * (left + right));
  f64 s = 0.0;
  for (i64 i = 0; i < numtaps; ++i) s += h[static_cast<std::size_t>(i)] * std::cos(kPiF * (static_cast<f64>(i) - alpha) * sf);
  for (auto& v : h) v /= s;
  return h;
}
}  // namespace detail

// windowed-sinc low-pass FIR filter with numtaps coefficients; cutoff in Hz (fs default 2: fraction of Nyquist); window name as window_function
inline Vec firwin_lowpass(i64 numtaps, f64 cutoff, f64 fs = 2.0, std::string_view window = "hamming") {
  const f64 nyq = fs / 2.0;
  if (numtaps < 1 || !(fs > 0.0) || !(cutoff > 0.0) || !(cutoff < nyq)) return Vec{};
  return detail::firwin_core(numtaps, {{0.0, cutoff / nyq}}, window);
}
// high-pass FIR (numtaps must be odd)
inline Vec firwin_highpass(i64 numtaps, f64 cutoff, f64 fs = 2.0, std::string_view window = "hamming") {
  const f64 nyq = fs / 2.0;
  if (numtaps < 1 || numtaps % 2 == 0 || !(fs > 0.0) || !(cutoff > 0.0) || !(cutoff < nyq)) return Vec{};
  return detail::firwin_core(numtaps, {{cutoff / nyq, 1.0}}, window);
}
inline Vec firwin_bandpass(i64 numtaps, f64 low, f64 high, f64 fs = 2.0, std::string_view window = "hamming") {
  const f64 nyq = fs / 2.0;
  if (numtaps < 1 || !(fs > 0.0) || !(low > 0.0) || !(high > low) || !(high < nyq)) return Vec{};
  return detail::firwin_core(numtaps, {{low / nyq, high / nyq}}, window);
}
// band-stop FIR (numtaps must be odd)
inline Vec firwin_bandstop(i64 numtaps, f64 low, f64 high, f64 fs = 2.0, std::string_view window = "hamming") {
  const f64 nyq = fs / 2.0;
  if (numtaps < 1 || numtaps % 2 == 0 || !(fs > 0.0) || !(low > 0.0) || !(high > low) || !(high < nyq)) return Vec{};
  return detail::firwin_core(numtaps, {{0.0, low / nyq}, {high / nyq, 1.0}}, window);
}
// Kaiser window beta for a stop-band attenuation in dB
inline f64 kaiser_beta(f64 atten_db) {
  if (!(atten_db >= 0.0) || !scrub::is_finite(atten_db)) return NaN;
  if (atten_db > 50.0) return 0.1102 * (atten_db - 8.7);
  if (atten_db > 21.0) return 0.5842 * std::pow(atten_db - 21.0, 0.4) + 0.07886 * (atten_db - 21.0);
  return 0.0;
}
// Kaiser design rule (scipy.signal.kaiserord): (numtaps, beta) for a ripple / attenuation in dB (>= 8) and a transition width as a fraction of Nyquist
inline std::tuple<std::int64_t, f64> kaiserord(f64 ripple_db, f64 width) {
  const f64 A = std::fabs(ripple_db);
  if (!(A >= 8.0) || !(width > 0.0) || !scrub::is_finite(A) || !scrub::is_finite(width)) return {scrub::math::int_invalid, NaN};
  const f64 numtaps = (A - 7.95) / 2.285 / (detail::kPiF * width) + 1.0;
  return {static_cast<std::int64_t>(std::ceil(numtaps)), kaiser_beta(A)};
}

// ===============================================================================================================
// RBJ audio-EQ cookbook biquads: (b, a) with a[0] = 1; f0 centre / corner frequency in Hz, fs sampling rate
// ===============================================================================================================
namespace detail {
inline bool biquad_ok(f64 f0, f64 fs, f64 q) { return fs > 0.0 && f0 > 0.0 && f0 < fs / 2.0 && q > 0.0 && scrub::is_finite(f0) && scrub::is_finite(fs) && scrub::is_finite(q); }
inline std::tuple<Vec, Vec> biquad_norm(f64 b0, f64 b1, f64 b2, f64 a0, f64 a1, f64 a2) {
  return {Vec{b0 / a0, b1 / a0, b2 / a0}, Vec{1.0, a1 / a0, a2 / a0}};
}
}  // namespace detail
inline std::tuple<Vec, Vec> biquad_lowpass(f64 f0, f64 fs, f64 q = 0.7071067811865476) {
  if (!detail::biquad_ok(f0, fs, q)) return {};
  const f64 w = 2.0 * detail::kPiF * f0 / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
  return detail::biquad_norm((1.0 - c) / 2.0, 1.0 - c, (1.0 - c) / 2.0, 1.0 + al, -2.0 * c, 1.0 - al);
}
inline std::tuple<Vec, Vec> biquad_highpass(f64 f0, f64 fs, f64 q = 0.7071067811865476) {
  if (!detail::biquad_ok(f0, fs, q)) return {};
  const f64 w = 2.0 * detail::kPiF * f0 / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
  return detail::biquad_norm((1.0 + c) / 2.0, -(1.0 + c), (1.0 + c) / 2.0, 1.0 + al, -2.0 * c, 1.0 - al);
}
// band-pass with constant skirt gain (peak gain = q)
inline std::tuple<Vec, Vec> biquad_bandpass(f64 f0, f64 fs, f64 q = 0.7071067811865476) {
  if (!detail::biquad_ok(f0, fs, q)) return {};
  const f64 w = 2.0 * detail::kPiF * f0 / fs, c = std::cos(w), s = std::sin(w), al = s / (2.0 * q);
  return detail::biquad_norm(s / 2.0, 0.0, -s / 2.0, 1.0 + al, -2.0 * c, 1.0 - al);
}
// band-pass with 0 dB peak gain
inline std::tuple<Vec, Vec> biquad_bandpass_0db(f64 f0, f64 fs, f64 q = 0.7071067811865476) {
  if (!detail::biquad_ok(f0, fs, q)) return {};
  const f64 w = 2.0 * detail::kPiF * f0 / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
  return detail::biquad_norm(al, 0.0, -al, 1.0 + al, -2.0 * c, 1.0 - al);
}
inline std::tuple<Vec, Vec> biquad_notch(f64 f0, f64 fs, f64 q = 0.7071067811865476) {
  if (!detail::biquad_ok(f0, fs, q)) return {};
  const f64 w = 2.0 * detail::kPiF * f0 / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
  return detail::biquad_norm(1.0, -2.0 * c, 1.0, 1.0 + al, -2.0 * c, 1.0 - al);
}
inline std::tuple<Vec, Vec> biquad_allpass(f64 f0, f64 fs, f64 q = 0.7071067811865476) {
  if (!detail::biquad_ok(f0, fs, q)) return {};
  const f64 w = 2.0 * detail::kPiF * f0 / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
  return detail::biquad_norm(1.0 - al, -2.0 * c, 1.0 + al, 1.0 + al, -2.0 * c, 1.0 - al);
}
// peaking EQ with gain_db at f0
inline std::tuple<Vec, Vec> biquad_peak(f64 f0, f64 fs, f64 q, f64 gain_db) {
  if (!detail::biquad_ok(f0, fs, q) || !scrub::is_finite(gain_db)) return {};
  const f64 A = std::pow(10.0, gain_db / 40.0), w = 2.0 * detail::kPiF * f0 / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
  return detail::biquad_norm(1.0 + al * A, -2.0 * c, 1.0 - al * A, 1.0 + al / A, -2.0 * c, 1.0 - al / A);
}
inline std::tuple<Vec, Vec> biquad_lowshelf(f64 f0, f64 fs, f64 gain_db, f64 q = 0.7071067811865476) {
  if (!detail::biquad_ok(f0, fs, q) || !scrub::is_finite(gain_db)) return {};
  const f64 A = std::pow(10.0, gain_db / 40.0), w = 2.0 * detail::kPiF * f0 / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q), t = 2.0 * std::sqrt(A) * al;
  return detail::biquad_norm(A * ((A + 1.0) - (A - 1.0) * c + t), 2.0 * A * ((A - 1.0) - (A + 1.0) * c), A * ((A + 1.0) - (A - 1.0) * c - t),
                             (A + 1.0) + (A - 1.0) * c + t, -2.0 * ((A - 1.0) + (A + 1.0) * c), (A + 1.0) + (A - 1.0) * c - t);
}
inline std::tuple<Vec, Vec> biquad_highshelf(f64 f0, f64 fs, f64 gain_db, f64 q = 0.7071067811865476) {
  if (!detail::biquad_ok(f0, fs, q) || !scrub::is_finite(gain_db)) return {};
  const f64 A = std::pow(10.0, gain_db / 40.0), w = 2.0 * detail::kPiF * f0 / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q), t = 2.0 * std::sqrt(A) * al;
  return detail::biquad_norm(A * ((A + 1.0) + (A - 1.0) * c + t), -2.0 * A * ((A - 1.0) + (A + 1.0) * c), A * ((A + 1.0) + (A - 1.0) * c - t),
                             (A + 1.0) - (A - 1.0) * c + t, 2.0 * ((A - 1.0) - (A + 1.0) * c), (A + 1.0) - (A - 1.0) * c - t);
}

// ===============================================================================================================
// IIR design: Butterworth / Chebyshev I / Chebyshev II as second-order sections (scipy.signal.iirfilter, output = "sos")
// ===============================================================================================================
namespace detail {

using Z = std::complex<f64>;
struct Zpk {
  std::vector<Z> z, p;
  f64 k = 1.0;
};
inline bool isreal(Z v) { return v.imag() == 0.0; }
inline Z cprod_neg(const std::vector<Z>& v) {  // prod(-v)
  Z r(1.0, 0.0);
  for (const Z& e : v) r *= -e;
  return r;
}
inline Zpk buttap(int N) {
  Zpk r;
  for (int m = -N + 1; m < N; m += 2) r.p.push_back(-std::exp(Z(0.0, kPiF * m / (2.0 * N))));
  return r;
}
inline Zpk cheb1ap(int N, f64 rp) {
  Zpk r;
  const f64 eps = std::sqrt(std::pow(10.0, 0.1 * rp) - 1.0), mu = std::asinh(1.0 / eps) / N;
  for (int m = -N + 1; m < N; m += 2) {
    const f64 theta = kPiF / 2.0 * m / N;
    r.p.push_back(-std::sinh(Z(mu, theta)));
  }
  r.k = cprod_neg(r.p).real();
  if (N % 2 == 0) r.k /= std::sqrt(1.0 + eps * eps);
  return r;
}
inline Zpk cheb2ap(int N, f64 rs) {
  Zpk r;
  const f64 de = 1.0 / std::sqrt(std::pow(10.0, 0.1 * rs) - 1.0), mu = std::asinh(1.0 / de) / N;
  std::vector<int> m;
  if (N % 2) {
    for (int v = -N + 1; v < 0; v += 2) m.push_back(v);
    for (int v = 2; v < N; v += 2) m.push_back(v);
  } else {
    for (int v = -N + 1; v < N; v += 2) m.push_back(v);
  }
  for (const int v : m) r.z.push_back(-std::conj(Z(0.0, 1.0) / std::sin(v * kPiF / (2.0 * N))));
  for (int v = -N + 1; v < N; v += 2) {
    const Z p = -std::exp(Z(0.0, kPiF * v / (2.0 * N)));
    r.p.push_back(1.0 / Z(std::sinh(mu) * p.real(), std::cosh(mu) * p.imag()));
  }
  r.k = (cprod_neg(r.p) / cprod_neg(r.z)).real();
  return r;
}
inline Zpk lp2lp(Zpk s, f64 wo) {
  const std::size_t degree = s.p.size() - s.z.size();
  for (auto& v : s.z) v *= wo;
  for (auto& v : s.p) v *= wo;
  s.k *= std::pow(wo, static_cast<f64>(degree));
  return s;
}
inline Zpk lp2hp(Zpk s, f64 wo) {
  const std::size_t degree = s.p.size() - s.z.size();
  const Z kk = cprod_neg(s.z) / cprod_neg(s.p);
  for (auto& v : s.z) v = wo / v;
  for (auto& v : s.p) v = wo / v;
  for (std::size_t i = 0; i < degree; ++i) s.z.push_back(Z(0.0, 0.0));
  s.k *= kk.real();
  return s;
}
inline Zpk lp2bp(Zpk s, f64 wo, f64 bw) {
  const std::size_t degree = s.p.size() - s.z.size();
  std::vector<Z> zl, pl;
  for (const Z& v : s.z) zl.push_back(v * (bw / 2.0));
  for (const Z& v : s.p) pl.push_back(v * (bw / 2.0));
  Zpk r;
  for (const Z& v : zl) r.z.push_back(v + std::sqrt(v * v - wo * wo));
  for (const Z& v : zl) r.z.push_back(v - std::sqrt(v * v - wo * wo));
  for (const Z& v : pl) r.p.push_back(v + std::sqrt(v * v - wo * wo));
  for (const Z& v : pl) r.p.push_back(v - std::sqrt(v * v - wo * wo));
  for (std::size_t i = 0; i < degree; ++i) r.z.push_back(Z(0.0, 0.0));
  r.k = s.k * std::pow(bw, static_cast<f64>(degree));
  return r;
}
inline Zpk lp2bs(Zpk s, f64 wo, f64 bw) {
  const std::size_t degree = s.p.size() - s.z.size();
  const Z kk = cprod_neg(s.z) / cprod_neg(s.p);
  std::vector<Z> zh, ph;
  for (const Z& v : s.z) zh.push_back((bw / 2.0) / v);
  for (const Z& v : s.p) ph.push_back((bw / 2.0) / v);
  Zpk r;
  for (const Z& v : zh) r.z.push_back(v + std::sqrt(v * v - wo * wo));
  for (const Z& v : zh) r.z.push_back(v - std::sqrt(v * v - wo * wo));
  for (const Z& v : ph) r.p.push_back(v + std::sqrt(v * v - wo * wo));
  for (const Z& v : ph) r.p.push_back(v - std::sqrt(v * v - wo * wo));
  for (std::size_t i = 0; i < degree; ++i) r.z.push_back(Z(0.0, wo));
  for (std::size_t i = 0; i < degree; ++i) r.z.push_back(Z(0.0, -wo));
  r.k = s.k * kk.real();
  return r;
}
inline Zpk bilinear(Zpk s) {  // fs = 2 (normalised): fs2 = 4
  const f64 fs2 = 4.0;
  const std::size_t degree = s.p.size() - s.z.size();
  Z num(1.0, 0.0), den(1.0, 0.0);
  for (const Z& v : s.z) num *= (fs2 - v);
  for (const Z& v : s.p) den *= (fs2 - v);
  Zpk r;
  for (const Z& v : s.z) r.z.push_back((fs2 + v) / (fs2 - v));
  for (std::size_t i = 0; i < degree; ++i) r.z.push_back(Z(-1.0, 0.0));
  for (const Z& v : s.p) r.p.push_back((fs2 + v) / (fs2 - v));
  r.k = s.k * (num / den).real();
  return r;
}

// scipy.signal._cplxreal: complex conjugate pairs (one member, positive imaginary part, sorted by real part) followed by the real values
inline void cplxreal(std::vector<Z> z, std::vector<Z>& zc, std::vector<Z>& zr) {
  zc.clear();
  zr.clear();
  const f64 tol = 100.0 * 2.220446049250313e-16;
  std::stable_sort(z.begin(), z.end(), [](const Z& a, const Z& b) { return a.real() != b.real() ? a.real() < b.real() : std::fabs(a.imag()) < std::fabs(b.imag()); });
  std::vector<Z> zp, zn;
  for (const Z& v : z) {
    if (std::fabs(v.imag()) <= tol * std::abs(v)) zr.push_back(Z(v.real(), 0.0));
    else if (v.imag() > 0) zp.push_back(v);
    else zn.push_back(v);
  }
  // runs of (approximately) equal real part sorted by |imag|
  auto sort_runs = [&](std::vector<Z>& v) {
    std::size_t i = 0;
    while (i < v.size()) {
      std::size_t j = i + 1;
      while (j < v.size() && std::fabs(v[j].real() - v[j - 1].real()) <= tol * std::abs(v[j - 1])) ++j;
      std::stable_sort(v.begin() + static_cast<std::ptrdiff_t>(i), v.begin() + static_cast<std::ptrdiff_t>(j), [](const Z& a, const Z& b) { return std::fabs(a.imag()) < std::fabs(b.imag()); });
      i = j;
    }
  };
  sort_runs(zp);
  sort_runs(zn);
  for (std::size_t i = 0; i < zp.size() && i < zn.size(); ++i) zc.push_back((zp[i] + std::conj(zn[i])) / 2.0);
}
inline std::size_t nearest_idx(const std::vector<Z>& fro, Z to, int which) {  // 0 real, 1 complex, 2 any
  std::vector<std::size_t> order(fro.size());
  for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
  std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return std::abs(fro[a] - to) < std::abs(fro[b] - to); });
  if (which == 2) return order[0];
  for (const auto i : order)
    if ((which == 0) == isreal(fro[i])) return i;
  return order[0];
}
inline void poly2(const std::vector<Z>& r, f64 out[3], std::size_t& len) {  // real monic polynomial with the given (<= 2) roots, coefficients high to low
  len = r.size() + 1;
  if (r.empty()) { out[0] = 1.0; }
  else if (r.size() == 1) { out[0] = 1.0; out[1] = -r[0].real(); }
  else { out[0] = 1.0; out[1] = -(r[0] + r[1]).real(); out[2] = (r[0] * r[1]).real(); }
}
inline void single_sos(const std::vector<Z>& z, const std::vector<Z>& p, f64 row[6]) {
  f64 b[3] = {0, 0, 0}, a[3] = {0, 0, 0};
  std::size_t lb, la;
  poly2(z, b, lb);
  poly2(p, a, la);
  for (int i = 0; i < 6; ++i) row[i] = 0.0;
  for (std::size_t i = 0; i < lb; ++i) row[3 - lb + i] = b[i];
  for (std::size_t i = 0; i < la; ++i) row[6 - la + i] = a[i];
}
inline std::size_t count_real(const std::vector<Z>& v) {
  std::size_t c = 0;
  for (const Z& e : v) c += isreal(e) ? 1 : 0;
  return c;
}
inline void erase_at(std::vector<Z>& v, std::size_t i) { v.erase(v.begin() + static_cast<std::ptrdiff_t>(i)); }

// scipy.signal.zpk2sos with pairing = "nearest" (digital filters)
inline Matrix zpk2sos(Zpk s) {
  std::vector<Z> p = s.p, z = s.z;
  while (z.size() < p.size()) z.push_back(Z(0.0, 0.0));
  while (p.size() < z.size()) p.push_back(Z(0.0, 0.0));
  const std::size_t n_sections = (std::max(p.size(), z.size()) + 1) / 2;
  if (p.size() % 2 == 1) {
    p.push_back(Z(0.0, 0.0));
    z.push_back(Z(0.0, 0.0));
  }
  std::vector<Z> c, r;
  cplxreal(z, c, r);
  z = c;
  z.insert(z.end(), r.begin(), r.end());
  cplxreal(p, c, r);
  p = c;
  p.insert(p.end(), r.begin(), r.end());
  Matrix sos(static_cast<i64>(n_sections), 6, 0.0);
  for (std::size_t si = n_sections; si-- > 0;) {
    if (p.empty()) return Matrix{};
    std::size_t p1_idx = 0;
    f64 best = Inf;
    for (std::size_t i = 0; i < p.size(); ++i) {
      const f64 d = std::fabs(1.0 - std::abs(p[i]));
      if (d < best) { best = d; p1_idx = i; }
    }
    const Z p1 = p[p1_idx];
    erase_at(p, p1_idx);
    f64 row[6];
    if (isreal(p1) && count_real(p) == 0) {
      const std::size_t z1_idx = nearest_idx(z, p1, 0);
      const Z z1 = z[z1_idx];
      erase_at(z, z1_idx);
      single_sos({z1, Z(0.0, 0.0)}, {p1, Z(0.0, 0.0)}, row);
    } else if (p.size() + 1 == z.size() && !isreal(p1) && count_real(p) == 1 && count_real(z) == 1) {
      const std::size_t z1_idx = nearest_idx(z, p1, 1);
      const Z z1 = z[z1_idx];
      erase_at(z, z1_idx);
      single_sos({z1, std::conj(z1)}, {p1, std::conj(p1)}, row);
    } else {
      Z p2;
      if (isreal(p1)) {
        std::size_t best_i = 0;
        f64 bd = Inf;
        for (std::size_t i = 0; i < p.size(); ++i)
          if (isreal(p[i])) {
            const f64 d = std::fabs(std::fabs(p[i].real()) - 1.0);
            if (d < bd) { bd = d; best_i = i; }
          }
        p2 = p[best_i];
        erase_at(p, best_i);
      } else {
        p2 = std::conj(p1);
      }
      if (!z.empty()) {
        const std::size_t z1_idx = nearest_idx(z, p1, 2);
        const Z z1 = z[z1_idx];
        erase_at(z, z1_idx);
        if (!isreal(z1)) {
          single_sos({z1, std::conj(z1)}, {p1, p2}, row);
        } else if (!z.empty()) {
          const std::size_t z2_idx = nearest_idx(z, p1, 0);
          const Z z2 = z[z2_idx];
          erase_at(z, z2_idx);
          single_sos({z1, z2}, {p1, p2}, row);
        } else {
          single_sos({z1}, {p1, p2}, row);
        }
      } else {
        single_sos({}, {p1, p2}, row);
      }
    }
    for (int j = 0; j < 6; ++j) sos(static_cast<i64>(si), j) = row[j];
  }
  for (int j = 0; j < 3; ++j) sos(0, j) *= s.k;
  return sos;
}

// family 0 butter, 1 cheby1, 2 cheby2; btype 0 lowpass, 1 highpass, 2 bandpass, 3 bandstop; w1 (and w2) in Hz
inline Matrix design_sos(int family, i64 order, f64 ripple, f64 w1, f64 w2, f64 fs, int btype) {
  if (order < 1 || order > 40 || !(fs > 0.0) || !scrub::is_finite(w1) || !scrub::is_finite(fs)) return Matrix{};
  if (family != 0 && !(ripple > 0.0 && scrub::is_finite(ripple))) return Matrix{};
  const f64 nyq = fs / 2.0;
  const bool band = btype >= 2;
  const f64 n1 = w1 / nyq, n2 = w2 / nyq;
  if (!(n1 > 0.0 && n1 < 1.0)) return Matrix{};
  if (band && !(n2 > n1 && n2 < 1.0)) return Matrix{};
  const int N = static_cast<int>(order);
  Zpk proto = family == 0 ? buttap(N) : (family == 1 ? cheb1ap(N, ripple) : cheb2ap(N, ripple));
  const f64 wa1 = 4.0 * std::tan(kPiF * n1 / 2.0), wa2 = band ? 4.0 * std::tan(kPiF * n2 / 2.0) : 0.0;
  Zpk a;
  switch (btype) {
    case 0: a = lp2lp(proto, wa1); break;
    case 1: a = lp2hp(proto, wa1); break;
    case 2: a = lp2bp(proto, std::sqrt(wa1 * wa2), wa2 - wa1); break;
    default: a = lp2bs(proto, std::sqrt(wa1 * wa2), wa2 - wa1); break;
  }
  return zpk2sos(bilinear(a));
}
inline int parse_btype(std::string_view s, bool band) {
  const std::string k = lower_name(s);
  if (!band) return k == "lowpass" || k == "low" || k == "lp" ? 0 : (k == "highpass" || k == "high" || k == "hp" ? 1 : -1);
  return k == "bandpass" || k == "band" || k == "bp" ? 2 : (k == "bandstop" || k == "stop" || k == "bandreject" || k == "bs" ? 3 : -1);
}
}  // namespace detail

// Butterworth low-pass / high-pass (btype "lowpass" or "highpass") as second-order sections; cutoff = -3 dB frequency in Hz (fs default 2: fraction of Nyquist)
inline Matrix butter_sos(i64 order, f64 cutoff, f64 fs = 2.0, std::string_view btype = "lowpass") {
  const int t = detail::parse_btype(btype, false);
  return t < 0 ? Matrix{} : detail::design_sos(0, order, 0.0, cutoff, 0.0, fs, t);
}
// Butterworth band-pass / band-stop (btype "bandpass" or "bandstop") between the -3 dB frequencies low and high
inline Matrix butter_band_sos(i64 order, f64 low, f64 high, f64 fs = 2.0, std::string_view btype = "bandpass") {
  const int t = detail::parse_btype(btype, true);
  return t < 0 ? Matrix{} : detail::design_sos(0, order, 0.0, low, high, fs, t);
}
// Chebyshev type I (pass-band ripple in dB, equiripple pass band, monotone stop band); cutoff = pass-band edge
inline Matrix cheby1_sos(i64 order, f64 ripple_db, f64 cutoff, f64 fs = 2.0, std::string_view btype = "lowpass") {
  const int t = detail::parse_btype(btype, false);
  return t < 0 ? Matrix{} : detail::design_sos(1, order, ripple_db, cutoff, 0.0, fs, t);
}
inline Matrix cheby1_band_sos(i64 order, f64 ripple_db, f64 low, f64 high, f64 fs = 2.0, std::string_view btype = "bandpass") {
  const int t = detail::parse_btype(btype, true);
  return t < 0 ? Matrix{} : detail::design_sos(1, order, ripple_db, low, high, fs, t);
}
// Chebyshev type II (stop-band attenuation in dB, monotone pass band, equiripple stop band); cutoff = stop-band edge
inline Matrix cheby2_sos(i64 order, f64 atten_db, f64 cutoff, f64 fs = 2.0, std::string_view btype = "lowpass") {
  const int t = detail::parse_btype(btype, false);
  return t < 0 ? Matrix{} : detail::design_sos(2, order, atten_db, cutoff, 0.0, fs, t);
}
inline Matrix cheby2_band_sos(i64 order, f64 atten_db, f64 low, f64 high, f64 fs = 2.0, std::string_view btype = "bandpass") {
  const int t = detail::parse_btype(btype, true);
  return t < 0 ? Matrix{} : detail::design_sos(2, order, atten_db, low, high, fs, t);
}
// convert second-order sections to one transfer function (b, a) by polynomial multiplication (scipy sos2tf)
inline std::tuple<Vec, Vec> sos_to_tf(const Matrix& sos) {
  if (sos.empty() || sos.cols != 6) return {};
  Vec b{1.0}, a{1.0};
  auto mul = [](const Vec& p, const f64* q0) {  // numpy.polymul: leading zeros of the section are dropped
    int lead = 0;
    while (lead < 2 && q0[lead] == 0.0) ++lead;
    const f64* q = q0 + lead;
    const std::size_t lq = static_cast<std::size_t>(3 - lead);
    Vec r(p.size() + lq - 1, 0.0);
    for (std::size_t i = 0; i < p.size(); ++i)
      for (std::size_t j = 0; j < lq; ++j) r[i + j] += p[i] * q[j];
    return r;
  };
  for (i64 s = 0; s < sos.rows; ++s) {
    const f64 row[6] = {sos(s, 0), sos(s, 1), sos(s, 2), sos(s, 3), sos(s, 4), sos(s, 5)};
    b = mul(b, row);
    a = mul(a, row + 3);
  }
  const f64 a0 = a[0];
  if (a0 == 0.0 || a0 != a0) return {detail::nanv(b.size()), detail::nanv(a.size())};
  for (auto& v : b) v /= a0;
  for (auto& v : a) v /= a0;
  return {b, a};
}

// ===============================================================================================================
// Filtering: lfilter / filtfilt / sosfilt, frequency response
// ===============================================================================================================
namespace detail {

// direct form II transposed; zi (size max(na, nb) - 1) optional initial state
inline Vec lfilter_core(Span b, Span a, Span x, const Vec* zi) {
  const std::size_t nb = b.size(), na = a.size(), n = std::max(nb, na);
  Vec bb(n, 0.0), aa(n, 0.0);
  for (std::size_t i = 0; i < nb; ++i) bb[i] = b[i] / a[0];
  for (std::size_t i = 0; i < na; ++i) aa[i] = a[i] / a[0];
  Vec z(n > 0 ? n - 1 : 0, 0.0);
  if (zi && zi->size() == z.size()) z = *zi;
  Vec y(x.size());
  for (std::size_t i = 0; i < x.size(); ++i) {
    const f64 xi = x[i];
    const f64 yi = (n > 1 ? z[0] : 0.0) + bb[0] * xi;
    for (std::size_t j = 0; j + 1 < n; ++j) {  // terms beyond the length of b / a are skipped (0 * NaN must not poison the state)
      f64 v = j + 2 < n ? z[j + 1] : 0.0;
      if (j + 1 < nb) v += bb[j + 1] * xi;
      if (j + 1 < na) v -= aa[j + 1] * yi;
      z[j] = v;
    }
    y[i] = yi;
  }
  return y;
}
inline bool tf_ok(Span b, Span a) {
  if (b.empty() || a.empty() || a[0] == 0.0 || a[0] != a[0]) return false;
  return finite_all(b) && finite_all(a);
}
// steady-state initial conditions for a unit step (scipy.signal.lfilter_zi); solves (I - C^T) zi = b[1:] - a[1:] b[0]
inline Vec lfilter_zi_core(Span b, Span a) {
  const std::size_t n = std::max(b.size(), a.size());
  if (n < 2) return Vec{};
  Vec bb(n, 0.0), aa(n, 0.0);
  for (std::size_t i = 0; i < b.size(); ++i) bb[i] = b[i] / a[0];
  for (std::size_t i = 0; i < a.size(); ++i) aa[i] = a[i] / a[0];
  const std::size_t m = n - 1;
  std::vector<Vec> M(m, Vec(m + 1, 0.0));
  for (std::size_t i = 0; i < m; ++i) {
    M[i][i] += 1.0;
    M[i][0] += aa[i + 1];
    if (i + 1 < m) M[i][i + 1] -= 1.0;
    M[i][m] = bb[i + 1] - aa[i + 1] * bb[0];
  }
  for (std::size_t c = 0; c < m; ++c) {  // Gaussian elimination with partial pivoting
    std::size_t piv = c;
    for (std::size_t r = c + 1; r < m; ++r)
      if (std::fabs(M[r][c]) > std::fabs(M[piv][c])) piv = r;
    if (M[piv][c] == 0.0) return nanv(m);
    std::swap(M[c], M[piv]);
    for (std::size_t r = c + 1; r < m; ++r) {
      const f64 f = M[r][c] / M[c][c];
      for (std::size_t k = c; k <= m; ++k) M[r][k] -= f * M[c][k];
    }
  }
  Vec zi(m);
  for (std::size_t r = m; r-- > 0;) {
    f64 acc = M[r][m];
    for (std::size_t k = r + 1; k < m; ++k) acc -= M[r][k] * zi[k];
    zi[r] = acc / M[r][r];
  }
  return zi;
}
inline Vec odd_ext(Span x, std::size_t edge) {
  Vec e;
  e.reserve(x.size() + 2 * edge);
  const std::size_t n = x.size();
  for (std::size_t i = edge; i >= 1; --i) e.push_back(2.0 * x[0] - x[i]);
  for (const f64 v : x) e.push_back(v);
  for (std::size_t i = 1; i <= edge; ++i) e.push_back(2.0 * x[n - 1] - x[n - 1 - i]);
  return e;
}
inline bool sos_ok(const Matrix& sos) {
  if (sos.empty() || sos.cols != 6) return false;
  for (i64 r = 0; r < sos.rows; ++r) {
    if (sos(r, 3) == 0.0 || sos(r, 3) != sos(r, 3)) return false;
    for (i64 c = 0; c < 6; ++c)
      if (!scrub::is_finite(sos(r, c))) return false;
  }
  return true;
}
// cascade of biquads (direct form II transposed); zi: per section 2 states, scaled by zscale
inline Vec sosfilt_core(const Matrix& sos, Span x, const std::vector<std::array<f64, 2>>* zi, f64 zscale) {
  Vec y(x.begin(), x.end());
  for (i64 s = 0; s < sos.rows; ++s) {
    const f64 a0 = sos(s, 3);
    const f64 b0 = sos(s, 0) / a0, b1 = sos(s, 1) / a0, b2 = sos(s, 2) / a0, a1 = sos(s, 4) / a0, a2 = sos(s, 5) / a0;
    f64 z0 = 0.0, z1 = 0.0;
    if (zi) {
      z0 = (*zi)[static_cast<std::size_t>(s)][0] * zscale;
      z1 = (*zi)[static_cast<std::size_t>(s)][1] * zscale;
    }
    for (auto& v : y) {
      const f64 xi = v;
      const f64 yi = b0 * xi + z0;
      z0 = b1 * xi - a1 * yi + z1;
      z1 = b2 * xi - a2 * yi;
      v = yi;
    }
  }
  return y;
}
inline std::vector<std::array<f64, 2>> sosfilt_zi_core(const Matrix& sos) {
  std::vector<std::array<f64, 2>> zi(static_cast<std::size_t>(sos.rows));
  f64 scale = 1.0;
  for (i64 s = 0; s < sos.rows; ++s) {
    const f64 b[3] = {sos(s, 0), sos(s, 1), sos(s, 2)}, a[3] = {sos(s, 3), sos(s, 4), sos(s, 5)};
    const Vec z = lfilter_zi_core(Span(b, 3), Span(a, 3));
    zi[static_cast<std::size_t>(s)] = {scale * z[0], scale * z[1]};
    scale *= (b[0] + b[1] + b[2]) / (a[0] + a[1] + a[2]);
  }
  return zi;
}
}  // namespace detail

// filter a series with the transfer function b / a (direct form II transposed, zero initial state; scipy.signal.lfilter)
inline Vec lfilter(Span b, Span a, Span x) {
  if (!detail::tf_ok(b, a)) return Vec{};
  return detail::lfilter_core(b, a, x, nullptr);
}
// initial state that makes lfilter start in steady state for a constant (unit step) input (scipy.signal.lfilter_zi); max(len(a), len(b)) - 1 values
inline Vec lfilter_zi(Span b, Span a) {
  if (!detail::tf_ok(b, a)) return Vec{};
  return detail::lfilter_zi_core(b, a);
}
// zero-phase forward-backward filtering with odd-extension padding (scipy.signal.filtfilt, padtype "odd", method "pad"); padlen < 0 means
// 3 * max(len(a), len(b)). The series must be longer than padlen, otherwise the result is all NaN.
inline Vec filtfilt(Span b, Span a, Span x, i64 padlen = -1) {
  if (!detail::tf_ok(b, a)) return Vec{};
  const std::size_t edge = padlen < 0 ? 3 * std::max(a.size(), b.size()) : static_cast<std::size_t>(padlen);
  if (x.size() <= edge) return detail::nanv(x.size());
  const Vec ext = edge > 0 ? detail::odd_ext(x, edge) : Vec(x.begin(), x.end());
  const Vec zi0 = detail::lfilter_zi_core(b, a);
  Vec zi = zi0;
  for (auto& v : zi) v *= ext[0];
  Vec y = detail::lfilter_core(b, a, ext, &zi);
  std::reverse(y.begin(), y.end());
  zi = zi0;
  for (auto& v : zi) v *= y[0];
  y = detail::lfilter_core(b, a, y, &zi);
  std::reverse(y.begin(), y.end());
  return Vec(y.begin() + static_cast<std::ptrdiff_t>(edge), y.end() - static_cast<std::ptrdiff_t>(edge));
}
// filter with second-order sections (rows [b0 b1 b2 a0 a1 a2]), zero initial state (scipy.signal.sosfilt)
inline Vec sosfilt(const Matrix& sos, Span x) {
  if (!detail::sos_ok(sos)) return Vec{};
  return detail::sosfilt_core(sos, x, nullptr, 0.0);
}
// zero-phase second-order-section filtering (scipy.signal.sosfiltfilt); padlen < 0 means the scipy default 3 * (2 sections + 1 - zero-order terms)
inline Vec sosfiltfilt(const Matrix& sos, Span x, i64 padlen = -1) {
  if (!detail::sos_ok(sos)) return Vec{};
  std::size_t edge;
  if (padlen < 0) {
    i64 z2 = 0, z5 = 0;
    for (i64 r = 0; r < sos.rows; ++r) {
      z2 += sos(r, 2) == 0.0 ? 1 : 0;
      z5 += sos(r, 5) == 0.0 ? 1 : 0;
    }
    edge = static_cast<std::size_t>(3 * (2 * sos.rows + 1 - std::min(z2, z5)));
  } else {
    edge = static_cast<std::size_t>(padlen);
  }
  if (x.size() <= edge) return detail::nanv(x.size());
  const Vec ext = edge > 0 ? detail::odd_ext(x, edge) : Vec(x.begin(), x.end());
  const auto zi = detail::sosfilt_zi_core(sos);
  Vec y = detail::sosfilt_core(sos, ext, &zi, ext[0]);
  std::reverse(y.begin(), y.end());
  y = detail::sosfilt_core(sos, y, &zi, y[0]);
  std::reverse(y.begin(), y.end());
  return Vec(y.begin() + static_cast<std::ptrdiff_t>(edge), y.end() - static_cast<std::ptrdiff_t>(edge));
}
// the first n samples of the response to a unit impulse
inline Vec impulse_response(Span b, Span a, i64 n) {
  if (n < 0 || !detail::tf_ok(b, a)) return Vec{};
  Vec d(static_cast<std::size_t>(n), 0.0);
  if (n > 0) d[0] = 1.0;
  return detail::lfilter_core(b, a, d, nullptr);
}

namespace detail {
inline std::complex<f64> poly_at(Span c, std::complex<f64> zm1) {  // sum c[k] zm1^k
  std::complex<f64> acc(0.0, 0.0), pw(1.0, 0.0);
  for (const f64 v : c) {
    acc += v * pw;
    pw *= zm1;
  }
  return acc;
}
}  // namespace detail
// frequency response H(e^{jw}) = B / A on w_k = pi k / n, k = 0..n-1 (scipy.signal.freqz with worN = n); returns (w in rad/sample, re, im)
inline std::tuple<Vec, Vec, Vec> freqz(Span b, Span a, i64 n = 512) {
  if (n < 1 || !detail::tf_ok(b, a)) return {};
  Vec w(static_cast<std::size_t>(n)), re(w.size()), im(w.size());
  for (std::size_t k = 0; k < w.size(); ++k) {
    w[k] = detail::kPiF * static_cast<f64>(k) / static_cast<f64>(n);
    const std::complex<f64> zm1 = std::exp(std::complex<f64>(0.0, -w[k]));
    const std::complex<f64> h = detail::poly_at(b, zm1) / detail::poly_at(a, zm1);
    re[k] = h.real();
    im[k] = h.imag();
  }
  return {w, re, im};
}
inline Vec freqz_magnitude(Span b, Span a, i64 n = 512) {
  const auto [w, re, im] = freqz(b, a, n);
  Vec m(re.size());
  for (std::size_t i = 0; i < m.size(); ++i) m[i] = std::hypot(re[i], im[i]);
  return m;
}
// phase of the frequency response in radians (principal value)
inline Vec freqz_phase(Span b, Span a, i64 n = 512) {
  const auto [w, re, im] = freqz(b, a, n);
  Vec m(re.size());
  for (std::size_t i = 0; i < m.size(); ++i) m[i] = std::atan2(im[i], re[i]);
  return m;
}
// group delay in samples on the same grid as freqz (scipy.signal.group_delay); frequencies where |A| is numerically zero give 0
inline Vec group_delay(Span b, Span a, i64 n = 512) {
  if (n < 1 || !detail::tf_ok(b, a)) return Vec{};
  Vec c(b.size() + a.size() - 1, 0.0);  // c = b * reverse(a)
  for (std::size_t i = 0; i < b.size(); ++i)
    for (std::size_t j = 0; j < a.size(); ++j) c[i + j] += b[i] * a[a.size() - 1 - j];
  Vec cr(c.size());
  for (std::size_t i = 0; i < c.size(); ++i) cr[i] = c[i] * static_cast<f64>(i);
  Vec gd(static_cast<std::size_t>(n));
  for (std::size_t k = 0; k < gd.size(); ++k) {
    const f64 w = detail::kPiF * static_cast<f64>(k) / static_cast<f64>(n);
    const std::complex<f64> z = std::exp(std::complex<f64>(0.0, -w));
    // scipy: num = polyval(cr[::-1], z), den = polyval(c[::-1], z) with numpy's highest-power-first convention
    std::complex<f64> num(0.0, 0.0), den(0.0, 0.0);
    for (std::size_t i = 0; i < c.size(); ++i) {
      num = num * z + cr[c.size() - 1 - i];
      den = den * z + c[c.size() - 1 - i];
    }
    if (std::abs(den) < 10.0 * 2.220446049250313e-16) gd[k] = 0.0;
    else gd[k] = (num / den).real() - static_cast<f64>(a.size()) + 1.0;
  }
  return gd;
}
// magnitude response of a second-order-section filter on w_k = pi k / n
inline Vec sos_freqz_magnitude(const Matrix& sos, i64 n = 512) {
  if (n < 1 || !detail::sos_ok(sos)) return Vec{};
  Vec m(static_cast<std::size_t>(n), 1.0);
  for (std::size_t k = 0; k < m.size(); ++k) {
    const f64 w = detail::kPiF * static_cast<f64>(k) / static_cast<f64>(n);
    const std::complex<f64> zm1 = std::exp(std::complex<f64>(0.0, -w));
    std::complex<f64> h(1.0, 0.0);
    for (i64 s = 0; s < sos.rows; ++s) {
      const f64 bb[3] = {sos(s, 0), sos(s, 1), sos(s, 2)}, aa[3] = {sos(s, 3), sos(s, 4), sos(s, 5)};
      h *= detail::poly_at(Span(bb, 3), zm1) / detail::poly_at(Span(aa, 3), zm1);
    }
    m[k] = std::abs(h);
  }
  return m;
}

// ===============================================================================================================
// Smoothing and detection filters
// ===============================================================================================================
// sliding median of an odd or even window, edges replicate the end values (scipy.ndimage.median_filter, mode "nearest"; even windows extend
// one more sample to the left and take the upper of the two middle values); NaN values inside a window are ignored, an all-NaN window gives NaN
inline Vec median_filter(Span x, i64 window) {
  if (window < 1) return Vec{};
  const i64 n = static_cast<i64>(x.size());
  const i64 left = window / 2, right = window - 1 - window / 2;
  Vec out(x.size(), NaN), buf;
  for (i64 i = 0; i < n; ++i) {
    buf.clear();
    for (i64 j = i - left; j <= i + right; ++j) {
      const f64 v = x[static_cast<std::size_t>(std::min(std::max<i64>(j, 0), n - 1))];
      if (v == v) buf.push_back(v);
    }
    if (buf.empty()) continue;
    const std::size_t m = buf.size();
    std::nth_element(buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(m / 2), buf.end());
    out[static_cast<std::size_t>(i)] = buf[m / 2];  // order statistic of rank m / 2: the upper median for an even count (ndimage)
  }
  return out;
}
// Gaussian smoothing with standard deviation sigma samples, kernel truncated at truncate * sigma, edges replicate the end values
// (scipy.ndimage.gaussian_filter1d, mode "nearest"); NaN in the series spreads to its neighbours
inline Vec gaussian_smooth(Span x, f64 sigma, f64 truncate = 4.0) {
  if (!(sigma >= 0.0) || !(truncate > 0.0) || !scrub::is_finite(sigma) || !scrub::is_finite(truncate)) return Vec{};
  if (x.empty()) return Vec{};
  const i64 n = static_cast<i64>(x.size());
  const i64 r = static_cast<i64>(truncate * sigma + 0.5);
  if (sigma == 0.0 || r == 0) return Vec(x.begin(), x.end());
  Vec k(static_cast<std::size_t>(2 * r + 1));
  f64 sum = 0.0;
  for (i64 j = -r; j <= r; ++j) {
    k[static_cast<std::size_t>(j + r)] = std::exp(-0.5 * static_cast<f64>(j * j) / (sigma * sigma));
    sum += k[static_cast<std::size_t>(j + r)];
  }
  for (auto& v : k) v /= sum;
  Vec out(x.size());
  for (i64 i = 0; i < n; ++i) {
    f64 acc = 0.0;
    for (i64 j = -r; j <= r; ++j) acc += k[static_cast<std::size_t>(j + r)] * x[static_cast<std::size_t>(std::min(std::max<i64>(i + j, 0), n - 1))];
    out[static_cast<std::size_t>(i)] = acc;
  }
  return out;
}
// adaptive Wiener filter over an odd window of samples (scipy.signal.wiener; zero padding at the edges). noise < 0 estimates the noise power as
// the mean of the local variances; where the local variance is below the noise power the local mean is returned
inline Vec wiener_filter(Span x, i64 window, f64 noise = -1.0) {
  if (window < 1 || window % 2 == 0 || x.empty()) return Vec{};
  const i64 n = static_cast<i64>(x.size()), h = window / 2;
  Vec mean(x.size()), var(x.size());
  for (i64 i = 0; i < n; ++i) {
    f64 s = 0.0, s2 = 0.0;
    for (i64 j = i - h; j <= i + h; ++j) {
      if (j < 0 || j >= n) continue;
      const f64 v = x[static_cast<std::size_t>(j)];
      s += v;
      s2 += v * v;
    }
    const f64 m = s / static_cast<f64>(window);
    mean[static_cast<std::size_t>(i)] = m;
    var[static_cast<std::size_t>(i)] = s2 / static_cast<f64>(window) - m * m;
  }
  if (noise < 0.0) {
    f64 acc = 0.0;
    for (const f64 v : var) acc += v;
    noise = acc / static_cast<f64>(var.size());
  }
  Vec out(x.size());
  for (std::size_t i = 0; i < x.size(); ++i) {
    if (var[i] < noise || var[i] <= 0.0) out[i] = mean[i];
    else out[i] = (x[i] - mean[i]) * (1.0 - noise / var[i]) + mean[i];
  }
  return out;
}
// matched filter: correlation of x with the unit-energy template, n - m + 1 values (peaks where the template best fits)
inline Vec matched_filter(Span x, Span tmpl) {
  if (tmpl.empty() || x.size() < tmpl.size()) return Vec{};
  f64 e = 0.0;
  for (const f64 v : tmpl) e += v * v;
  if (!(e > 0.0)) return detail::nanv(x.size() - tmpl.size() + 1);
  const f64 s = 1.0 / std::sqrt(e);
  Vec out(x.size() - tmpl.size() + 1);
  for (std::size_t i = 0; i < out.size(); ++i) {
    f64 acc = 0.0;
    for (std::size_t j = 0; j < tmpl.size(); ++j) acc += x[i + j] * tmpl[j];
    out[i] = acc * s;
  }
  return out;
}

// ===============================================================================================================
// Peaks and zero crossings
// ===============================================================================================================
namespace detail {
// indices of local maxima; the middle (rounded down) of flat tops (scipy find_peaks without filters)
inline std::vector<std::int64_t> local_maxima(Span x) {
  std::vector<std::int64_t> out;
  const i64 n = static_cast<i64>(x.size());
  i64 i = 1;
  const i64 i_max = n - 1;
  while (i < i_max) {
    if (x[static_cast<std::size_t>(i - 1)] < x[static_cast<std::size_t>(i)]) {
      i64 ahead = i + 1;
      while (ahead < i_max && x[static_cast<std::size_t>(ahead)] == x[static_cast<std::size_t>(i)]) ++ahead;
      if (x[static_cast<std::size_t>(ahead)] < x[static_cast<std::size_t>(i)]) {
        out.push_back((i + ahead - 1) / 2);
        i = ahead;
      }
    }
    ++i;
  }
  return out;
}
struct Prom {
  f64 prom;
  i64 left, right;
};
inline Prom prominence_at(Span x, i64 peak) {
  const i64 n = static_cast<i64>(x.size());
  const f64 xp = x[static_cast<std::size_t>(peak)];
  i64 i = peak, lb = peak;
  f64 lmin = xp;
  while (i >= 0 && x[static_cast<std::size_t>(i)] <= xp) {
    if (x[static_cast<std::size_t>(i)] < lmin) { lmin = x[static_cast<std::size_t>(i)]; lb = i; }
    --i;
  }
  i = peak;
  i64 rb = peak;
  f64 rmin = xp;
  while (i < n && x[static_cast<std::size_t>(i)] <= xp) {
    if (x[static_cast<std::size_t>(i)] < rmin) { rmin = x[static_cast<std::size_t>(i)]; rb = i; }
    ++i;
  }
  return {xp - std::max(lmin, rmin), lb, rb};
}
}  // namespace detail

// indices (0-based) of the local maxima of x (flat tops count once, at their middle). min_height: keep peaks with x >= min_height;
// min_distance: peaks closer than this many samples are dropped, keeping the highest first (ties: the right-most is kept first);
// min_prominence: keep peaks whose prominence is at least this value. Peaks next to NaN are not detected.
inline std::vector<std::int64_t> find_peaks(Span x, f64 min_height = -1.0e300, i64 min_distance = 1, f64 min_prominence = 0.0) {
  auto peaks = detail::local_maxima(x);
  {
    std::vector<std::int64_t> keep;
    for (const auto p : peaks)
      if (x[static_cast<std::size_t>(p)] >= min_height) keep.push_back(p);
    peaks = keep;
  }
  if (min_distance > 1 && peaks.size() > 1) {
    const std::size_t m = peaks.size();
    std::vector<std::size_t> order(m);
    for (std::size_t i = 0; i < m; ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return x[static_cast<std::size_t>(peaks[a])] < x[static_cast<std::size_t>(peaks[b])]; });
    std::vector<char> keep(m, 1);
    for (std::size_t i = m; i-- > 0;) {
      const std::size_t j = order[i];
      if (!keep[j]) continue;
      for (std::size_t k = j; k-- > 0 && peaks[j] - peaks[k] < min_distance;) keep[k] = 0;
      for (std::size_t k = j + 1; k < m && peaks[k] - peaks[j] < min_distance; ++k) keep[k] = 0;
    }
    std::vector<std::int64_t> kept;
    for (std::size_t i = 0; i < m; ++i)
      if (keep[i]) kept.push_back(peaks[i]);
    peaks = kept;
  }
  if (min_prominence > 0.0) {
    std::vector<std::int64_t> kept;
    for (const auto p : peaks)
      if (detail::prominence_at(x, p).prom >= min_prominence) kept.push_back(p);
    peaks = kept;
  }
  return peaks;
}
// local minima (peaks of -x); min_depth keeps valleys whose prominence (depth) is at least that value
inline std::vector<std::int64_t> find_valleys(Span x, f64 min_depth = 0.0, i64 min_distance = 1) {
  Vec neg(x.size());
  for (std::size_t i = 0; i < x.size(); ++i) neg[i] = -x[i];
  return find_peaks(neg, -1.0e300, min_distance, min_depth);
}
// prominence of each listed peak and the indices of its left / right bases (scipy.signal.peak_prominences); invalid peak indices give NaN / -1
inline std::tuple<Vec, std::vector<std::int64_t>, std::vector<std::int64_t>> peak_prominences(Span x, std::span<const std::int64_t> peaks) {
  Vec pr(peaks.size(), NaN);
  std::vector<std::int64_t> lb(peaks.size(), -1), rb(peaks.size(), -1);
  for (std::size_t i = 0; i < peaks.size(); ++i) {
    if (peaks[i] < 0 || peaks[i] >= static_cast<i64>(x.size())) continue;
    const auto r = detail::prominence_at(x, peaks[i]);
    pr[i] = r.prom;
    lb[i] = r.left;
    rb[i] = r.right;
  }
  return {pr, lb, rb};
}
// width of each listed peak at rel_height of its prominence below the top (0.5 = half prominence, scipy.signal.peak_widths);
// returns (widths, width_heights, left_ips, right_ips) with interpolated edge positions
inline std::tuple<Vec, Vec, Vec, Vec> peak_widths(Span x, std::span<const std::int64_t> peaks, f64 rel_height = 0.5) {
  const std::size_t m = peaks.size();
  Vec w(m, NaN), h(m, NaN), l(m, NaN), r(m, NaN);
  if (!(rel_height >= 0.0)) return {w, h, l, r};
  for (std::size_t k = 0; k < m; ++k) {
    if (peaks[k] < 0 || peaks[k] >= static_cast<i64>(x.size())) continue;
    const auto pr = detail::prominence_at(x, peaks[k]);
    if (!(pr.prom >= 0.0)) continue;
    const f64 height = x[static_cast<std::size_t>(peaks[k])] - pr.prom * rel_height;
    i64 i = peaks[k];
    while (pr.left < i && height < x[static_cast<std::size_t>(i)]) --i;
    f64 left_ip = static_cast<f64>(i);
    if (x[static_cast<std::size_t>(i)] < height) left_ip += (height - x[static_cast<std::size_t>(i)]) / (x[static_cast<std::size_t>(i + 1)] - x[static_cast<std::size_t>(i)]);
    i = peaks[k];
    while (i < pr.right && height < x[static_cast<std::size_t>(i)]) ++i;
    f64 right_ip = static_cast<f64>(i);
    if (x[static_cast<std::size_t>(i)] < height) right_ip -= (height - x[static_cast<std::size_t>(i)]) / (x[static_cast<std::size_t>(i - 1)] - x[static_cast<std::size_t>(i)]);
    w[k] = right_ip - left_ip;
    h[k] = height;
    l[k] = left_ip;
    r[k] = right_ip;
  }
  return {w, h, l, r};
}
// indices i (1..n-1) where the sign changes between x[i-1] and x[i]; zero counts as non-negative; pairs involving NaN are skipped
inline std::vector<std::int64_t> sign_change_indices(Span x) {
  std::vector<std::int64_t> out;
  for (std::size_t i = 1; i < x.size(); ++i) {
    if (x[i] != x[i] || x[i - 1] != x[i - 1]) continue;
    if ((x[i - 1] < 0.0) != (x[i] < 0.0)) out.push_back(static_cast<std::int64_t>(i));
  }
  return out;
}
// fraction of consecutive pairs that cross zero: crossings / (n - 1)
inline f64 zero_crossing_rate(Span x) {
  if (x.size() < 2) return NaN;
  return static_cast<f64>(sign_change_indices(x).size()) / static_cast<f64>(x.size() - 1);
}

// ===============================================================================================================
// Resampling and envelopes
// ===============================================================================================================
// decimate by an integer factor q with an order-8 Chebyshev type I low-pass (0.05 dB ripple, cutoff 0.8 / q of Nyquist) applied forward-backward
// (scipy.signal.decimate defaults); q = 1 returns the series unchanged. Series shorter than the filter padding give NaN.
inline Vec decimate(Span x, i64 q) {
  if (q < 1) return Vec{};
  if (q == 1) return Vec(x.begin(), x.end());
  const Matrix sos = cheby1_sos(8, 0.05, 0.8 / static_cast<f64>(q), 2.0, "lowpass");
  const Vec y = sosfiltfilt(sos, x);
  Vec out;
  for (std::size_t i = 0; i < y.size(); i += static_cast<std::size_t>(q)) out.push_back(y[i]);
  return out;
}
// keep every q-th sample starting at offset (no filtering): x[offset], x[offset + q], ...
inline Vec downsample(Span x, i64 q, i64 offset = 0) {
  if (q < 1 || offset < 0) return Vec{};
  Vec out;
  for (std::size_t i = static_cast<std::size_t>(offset); i < x.size(); i += static_cast<std::size_t>(q)) out.push_back(x[i]);
  return out;
}
// zero stuffing: q - 1 zeros after every sample (length n * q)
inline Vec upsample_zeros(Span x, i64 q) {
  if (q < 1) return Vec{};
  Vec out(x.size() * static_cast<std::size_t>(q), 0.0);
  for (std::size_t i = 0; i < x.size(); ++i) out[i * static_cast<std::size_t>(q)] = x[i];
  return out;
}
// linear interpolation onto m equally spaced points spanning the same interval (first and last samples are kept)
inline Vec resample_linear(Span x, i64 m) {
  if (m < 1 || x.empty()) return Vec{};
  const std::size_t n = x.size();
  Vec out(static_cast<std::size_t>(m));
  for (i64 i = 0; i < m; ++i) {
    if (n == 1 || m == 1) { out[static_cast<std::size_t>(i)] = x[0]; continue; }
    const f64 pos = static_cast<f64>(i) * static_cast<f64>(n - 1) / static_cast<f64>(m - 1);
    const std::size_t lo = std::min(static_cast<std::size_t>(pos), n - 2);
    const f64 t = pos - static_cast<f64>(lo);
    out[static_cast<std::size_t>(i)] = i == m - 1 ? x[n - 1] : x[lo] * (1.0 - t) + x[lo + 1] * t;
  }
  return out;
}
// trailing RMS envelope sqrt(mean(x^2)) over the last `window` samples (shorter windows at the start)
inline Vec envelope_rms(Span x, i64 window) {
  if (window < 1) return Vec{};
  Vec out(x.size());
  for (std::size_t i = 0; i < x.size(); ++i) {
    const std::size_t lo = i + 1 > static_cast<std::size_t>(window) ? i + 1 - static_cast<std::size_t>(window) : 0;
    f64 s = 0.0;
    for (std::size_t j = lo; j <= i; ++j) s += x[j] * x[j];
    out[i] = std::sqrt(s / static_cast<f64>(i - lo + 1));
  }
  return out;
}
// trailing peak envelope max(|x|) over the last `window` samples (shorter windows at the start)
inline Vec envelope_peak(Span x, i64 window) {
  if (window < 1) return Vec{};
  Vec out(x.size());
  for (std::size_t i = 0; i < x.size(); ++i) {
    const std::size_t lo = i + 1 > static_cast<std::size_t>(window) ? i + 1 - static_cast<std::size_t>(window) : 0;
    f64 m = 0.0;
    for (std::size_t j = lo; j <= i; ++j) {
      if (x[j] != x[j]) { m = NaN; break; }
      m = std::max(m, std::fabs(x[j]));
    }
    out[i] = m;
  }
  return out;
}

}  // namespace scrub::math::sig

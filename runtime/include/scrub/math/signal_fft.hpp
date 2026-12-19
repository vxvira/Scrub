// Fast Fourier transforms and relatives: FFT / inverse FFT for ANY length (radix-2 + Bluestein chirp-z), real FFT, magnitude / power /
// phase helpers, frequency grids and shifts, DCT and DST (types I-IV, unnormalised or orthonormal), Hilbert transform with analytic-signal
// envelope / phase / frequency, zero padding, linear and circular convolution and correlation (direct and via FFT), cross- and
// auto-correlation, single-bin Goertzel DFT, chirp-z / zoom transform and 2-D FFT.
//
// Conventions (namespace scrub::math::sig)
//  * Complex values are passed and returned as two separate series (re, im); transforms return a tuple (re, im).
//  * Forward DFT: X[k] = sum_n x[n] exp(-2 pi i k n / N), no scaling. Inverse: x[n] = (1/N) sum_k X[k] exp(+2 pi i k n / N) (numpy convention).
//  * Transforms do not skip NaN: a NaN or infinite input value makes every output NaN (convolutions: see each function).
//  * Size errors (re / im of different length, negative sizes, unknown mode or type) give empty results; empty input gives empty output.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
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

struct Cx {
  f64 re = 0.0, im = 0.0;
};
inline Cx operator+(Cx a, Cx b) { return {a.re + b.re, a.im + b.im}; }
inline Cx operator-(Cx a, Cx b) { return {a.re - b.re, a.im - b.im}; }
inline Cx operator*(Cx a, Cx b) { return {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; }
inline Cx conj(Cx a) { return {a.re, -a.im}; }
inline Cx cis(f64 t) { return {std::cos(t), std::sin(t)}; }  // exp(i t)
using Cvec = std::vector<Cx>;
using Pair = std::tuple<Vec, Vec>;

inline bool all_finite(Span x) {
  for (const f64 v : x)
    if (!scrub::is_finite(v)) return false;
  return true;
}
inline Vec nan_vec(std::size_t n) { return Vec(n, NaN); }
inline Pair nan_pair(std::size_t n) { return Pair{nan_vec(n), nan_vec(n)}; }
inline std::size_t pow2_ge(std::size_t n) {
  std::size_t p = 1;
  while (p < n) p <<= 1;
  return p;
}
inline bool is_pow2(std::size_t n) { return n != 0 && (n & (n - 1)) == 0; }

// in-place unnormalised radix-2 transform, a.size() a power of two; sign -1 = forward
inline void fft_pow2(Cvec& a, bool inverse) {
  const std::size_t n = a.size();
  if (n < 2) return;
  for (std::size_t i = 1, j = 0; i < n; ++i) {  // bit reversal
    std::size_t bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(a[i], a[j]);
  }
  Cvec w(n / 2);
  const f64 sgn = inverse ? 1.0 : -1.0;
  for (std::size_t k = 0; k < n / 2; ++k) w[k] = cis(sgn * 2.0 * scrub::math::constants::pi * static_cast<f64>(k) / static_cast<f64>(n));
  for (std::size_t len = 2; len <= n; len <<= 1) {
    const std::size_t half = len >> 1, step = n / len;
    for (std::size_t i = 0; i < n; i += len)
      for (std::size_t k = 0; k < half; ++k) {
        const Cx u = a[i + k], v = a[i + k + half] * w[k * step];
        a[i + k] = u + v;
        a[i + k + half] = u - v;
      }
  }
}

// unnormalised forward transform of any length (Bluestein for non powers of two)
inline void fft_fwd(Cvec& a) {
  const std::size_t n = a.size();
  if (n < 2) return;
  if (is_pow2(n)) return fft_pow2(a, false);
  const std::size_t m = pow2_ge(2 * n - 1);
  Cvec chirp(n);  // exp(-i pi k^2 / n); k^2 reduced mod 2n keeps the angle exact
  for (std::size_t k = 0; k < n; ++k) {
    const std::uint64_t kk = (static_cast<std::uint64_t>(k) * k) % (2ULL * n);
    chirp[k] = cis(-scrub::math::constants::pi * static_cast<f64>(kk) / static_cast<f64>(n));
  }
  Cvec x(m), y(m);
  for (std::size_t k = 0; k < n; ++k) x[k] = a[k] * chirp[k];
  y[0] = conj(chirp[0]);
  for (std::size_t k = 1; k < n; ++k) y[k] = y[m - k] = conj(chirp[k]);
  fft_pow2(x, false);
  fft_pow2(y, false);
  for (std::size_t k = 0; k < m; ++k) x[k] = x[k] * y[k];
  fft_pow2(x, true);
  const f64 inv = 1.0 / static_cast<f64>(m);
  for (std::size_t k = 0; k < n; ++k) a[k] = Cx{x[k].re * inv, x[k].im * inv} * chirp[k];
}
inline void fft_dir(Cvec& a, bool inverse) {  // unnormalised
  if (!inverse) return fft_fwd(a);
  for (auto& c : a) c.im = -c.im;
  fft_fwd(a);
  for (auto& c : a) c.im = -c.im;
}
inline Cvec from_real(Span x, std::size_t n) {  // zero-padded / truncated to n
  Cvec a(n);
  for (std::size_t i = 0; i < n && i < x.size(); ++i) a[i].re = x[i];
  return a;
}
inline Pair split(const Cvec& a, std::size_t count, f64 scale = 1.0) {
  Pair p{Vec(count), Vec(count)};
  for (std::size_t i = 0; i < count; ++i) {
    std::get<0>(p)[i] = a[i].re * scale + 0.0;  // + 0.0 turns -0.0 into +0.0 (keeps atan2 of exact zeros at 0)
    std::get<1>(p)[i] = a[i].im * scale + 0.0;
  }
  return p;
}
// the spectrum of a real signal is Hermitian: make it exactly so (X[0] and X[n/2] real, X[n-k] = conj X[k])
inline void hermitian_fix(Cvec& a) {
  const std::size_t n = a.size();
  if (n == 0) return;
  a[0].im = 0.0;
  if (n % 2 == 0) a[n / 2].im = 0.0;
  for (std::size_t k = 1; k < n - k; ++k) a[n - k] = Cx{a[k].re, -a[k].im};
}
inline bool is_empty_pair(const Pair& p) { return std::get<0>(p).empty(); }

// real part of the first n entries of the 2N-point transform of z (used by the DCT / DST algorithms)
inline Cvec fft_len(const Cvec& z) {
  Cvec a = z;
  fft_fwd(a);
  return a;
}

}  // namespace detail

// ===============================================================================================================
// FFT family
// ===============================================================================================================
// forward FFT of a complex series (re, im)
inline std::tuple<Vec, Vec> fft_complex(Span re, Span im) {
  if (re.size() != im.size() || re.empty()) return {};
  if (!detail::all_finite(re) || !detail::all_finite(im)) return detail::nan_pair(re.size());
  detail::Cvec a(re.size());
  for (std::size_t i = 0; i < re.size(); ++i) a[i] = {re[i], im[i]};
  detail::fft_fwd(a);
  return detail::split(a, a.size());
}
// forward FFT of a real series, zero-padded or truncated to n points (n = 0: use the series length)
inline std::tuple<Vec, Vec> fft(Span x, i64 n = 0) {
  if (n < 0 || x.empty()) return {};
  const std::size_t len = n > 0 ? static_cast<std::size_t>(n) : x.size();
  if (!detail::all_finite(x)) return detail::nan_pair(len);
  auto a = detail::from_real(x, len);
  detail::fft_fwd(a);
  detail::hermitian_fix(a);
  return detail::split(a, len);
}
// inverse FFT of a complex spectrum (1/N scaling); returns (re, im)
inline std::tuple<Vec, Vec> ifft(Span re, Span im) {
  if (re.size() != im.size() || re.empty()) return {};
  if (!detail::all_finite(re) || !detail::all_finite(im)) return detail::nan_pair(re.size());
  detail::Cvec a(re.size());
  for (std::size_t i = 0; i < re.size(); ++i) a[i] = {re[i], im[i]};
  detail::fft_dir(a, true);
  return detail::split(a, a.size(), 1.0 / static_cast<f64>(a.size()));
}
// real part of the inverse FFT (for spectra of real signals)
inline Vec ifft_real(Span re, Span im) { return std::get<0>(ifft(re, im)); }

// one-sided FFT of a real series: bins 0 .. n/2 (n/2 + 1 values), zero-padded or truncated to n points
inline std::tuple<Vec, Vec> rfft(Span x, i64 n = 0) {
  if (n < 0 || x.empty()) return {};
  const std::size_t len = n > 0 ? static_cast<std::size_t>(n) : x.size();
  const std::size_t bins = len / 2 + 1;
  if (!detail::all_finite(x)) return detail::nan_pair(bins);
  auto a = detail::from_real(x, len);
  detail::fft_fwd(a);
  detail::hermitian_fix(a);
  return detail::split(a, bins);
}
// inverse of rfft: output length n (n = 0: 2 * (bins - 1)); the imaginary parts of bin 0 (and of the Nyquist bin) are ignored
inline Vec irfft(Span re, Span im, i64 n = 0) {
  if (re.size() != im.size() || re.empty() || n < 0) return Vec{};
  const std::size_t len = n > 0 ? static_cast<std::size_t>(n) : 2 * (re.size() - 1);
  if (len == 0) return Vec{};
  if (!detail::all_finite(re) || !detail::all_finite(im)) return detail::nan_vec(len);
  const std::size_t half = len / 2 + 1;
  detail::Cvec a(len);
  for (std::size_t k = 0; k < half && k < re.size(); ++k) a[k] = {re[k], im[k]};
  a[0].im = 0.0;
  if (len % 2 == 0) a[len / 2].im = 0.0;
  for (std::size_t k = 1; k < len - k; ++k) a[len - k] = detail::conj(a[k]);
  detail::fft_dir(a, true);
  Vec out(len);
  for (std::size_t i = 0; i < len; ++i) out[i] = a[i].re / static_cast<f64>(len);
  return out;
}

inline Vec fft_real(Span x, i64 n = 0) { return std::get<0>(fft(x, n)); }
inline Vec fft_imag(Span x, i64 n = 0) { return std::get<1>(fft(x, n)); }
inline Vec complex_magnitude(Span re, Span im) {
  if (re.size() != im.size()) return Vec{};
  Vec out(re.size());
  for (std::size_t i = 0; i < re.size(); ++i) out[i] = std::hypot(re[i], im[i]);
  return out;
}
inline Vec complex_phase(Span re, Span im) {
  if (re.size() != im.size()) return Vec{};
  Vec out(re.size());
  for (std::size_t i = 0; i < re.size(); ++i) out[i] = std::atan2(im[i], re[i]);
  return out;
}
inline Vec fft_magnitude(Span x, i64 n = 0) {
  const auto [re, im] = fft(x, n);
  return complex_magnitude(re, im);
}
inline Vec fft_power(Span x, i64 n = 0) {
  const auto [re, im] = fft(x, n);
  Vec out(re.size());
  for (std::size_t i = 0; i < re.size(); ++i) out[i] = re[i] * re[i] + im[i] * im[i];
  return out;
}
inline Vec fft_phase(Span x, i64 n = 0) {
  const auto [re, im] = fft(x, n);
  return complex_phase(re, im);
}
inline Vec rfft_magnitude(Span x, i64 n = 0) {
  const auto [re, im] = rfft(x, n);
  return complex_magnitude(re, im);
}
inline Vec rfft_power(Span x, i64 n = 0) {
  const auto [re, im] = rfft(x, n);
  Vec out(re.size());
  for (std::size_t i = 0; i < re.size(); ++i) out[i] = re[i] * re[i] + im[i] * im[i];
  return out;
}
inline Vec rfft_phase(Span x, i64 n = 0) {
  const auto [re, im] = rfft(x, n);
  return complex_phase(re, im);
}

// DFT sample frequencies for n points with sample spacing d: [0, 1, ..., (n-1)/2, -n/2, ..., -1] / (d n)
inline Vec fftfreq(i64 n, f64 d = 1.0) {
  if (n <= 0 || !(d > 0.0) || !scrub::is_finite(d)) return Vec{};
  Vec out(static_cast<std::size_t>(n));
  const i64 pos = (n - 1) / 2 + 1;
  for (i64 i = 0; i < n; ++i) out[static_cast<std::size_t>(i)] = static_cast<f64>(i < pos ? i : i - n) / (d * static_cast<f64>(n));
  return out;
}
// non-negative frequencies for rfft: [0, 1, ..., n/2] / (d n)
inline Vec rfftfreq(i64 n, f64 d = 1.0) {
  if (n <= 0 || !(d > 0.0) || !scrub::is_finite(d)) return Vec{};
  Vec out(static_cast<std::size_t>(n / 2 + 1));
  for (i64 i = 0; i <= n / 2; ++i) out[static_cast<std::size_t>(i)] = static_cast<f64>(i) / (d * static_cast<f64>(n));
  return out;
}
// move the zero-frequency bin to the centre (numpy fftshift); ifftshift undoes it
inline Vec fftshift(Span x) {
  const std::size_t n = x.size();
  Vec out(n);
  const std::size_t s = n / 2;
  for (std::size_t i = 0; i < n; ++i) out[(i + s) % n] = x[i];
  return out;
}
inline Vec ifftshift(Span x) {
  const std::size_t n = x.size();
  Vec out(n);
  const std::size_t s = (n + 1) / 2;
  for (std::size_t i = 0; i < n; ++i) out[(i + s) % n] = x[i];
  return out;
}

// ===============================================================================================================
// Padding helpers
// ===============================================================================================================
// zero-pad at the end to length n (or truncate when n is shorter)
inline Vec zero_pad(Span x, i64 n) {
  if (n < 0) return Vec{};
  Vec out(static_cast<std::size_t>(n), 0.0);
  for (std::size_t i = 0; i < out.size() && i < x.size(); ++i) out[i] = x[i];
  return out;
}
inline Vec zero_pad_pow2(Span x) {
  if (x.empty()) return Vec{};
  return zero_pad(x, static_cast<i64>(detail::pow2_ge(x.size())));
}
// smallest length >= n that is cheap for FFT libraries: 5-smooth (2, 3, 5) when real, 11-smooth (2, 3, 5, 7, 11) otherwise (scipy next_fast_len)
inline i64 next_fast_len(i64 n, bool real = true) {
  if (n < 1) return scrub::math::int_invalid;
  const i64 primes[5] = {2, 3, 5, 7, 11};
  const int np = real ? 3 : 5;
  for (i64 m = n;; ++m) {
    i64 r = m;
    for (int i = 0; i < np; ++i)
      while (r % primes[i] == 0) r /= primes[i];
    if (r == 1) return m;
  }
}

// ===============================================================================================================
// DCT / DST (scipy.fft conventions; unnormalised unless ortho = true)
// ===============================================================================================================
namespace detail {

constexpr f64 kPi = scrub::math::constants::pi;

// unnormalised DCT of type 1..4 of x (length N >= 1; type 1 needs N >= 2)
inline Vec dct_raw(const Vec& x, int type) {
  const std::size_t N = x.size();
  Vec y(N);
  if (type == 1) {
    Cvec z(2 * N - 2);
    for (std::size_t i = 0; i < N; ++i) z[i].re = x[i];
    for (std::size_t i = 1; i + 1 < N; ++i) z[2 * N - 2 - i].re = x[i];
    fft_fwd(z);
    for (std::size_t k = 0; k < N; ++k) y[k] = z[k].re;
  } else if (type == 2) {
    Cvec z(2 * N);
    for (std::size_t i = 0; i < N; ++i) z[i].re = x[i];
    fft_fwd(z);
    for (std::size_t k = 0; k < N; ++k) y[k] = 2.0 * (z[k] * cis(-kPi * static_cast<f64>(k) / (2.0 * static_cast<f64>(N)))).re;
  } else if (type == 3) {
    Cvec z(2 * N);
    for (std::size_t n = 0; n < N; ++n) {
      const f64 c = n == 0 ? 1.0 : 2.0;
      z[n] = cis(-kPi * static_cast<f64>(n) / (2.0 * static_cast<f64>(N)));
      z[n].re *= c * x[n];
      z[n].im *= c * x[n];
    }
    fft_fwd(z);
    for (std::size_t k = 0; k < N; ++k) y[k] = z[k].re;
  } else {
    Cvec z(2 * N);
    for (std::size_t n = 0; n < N; ++n) {
      z[n] = cis(-kPi * static_cast<f64>(2 * n + 1) / (4.0 * static_cast<f64>(N)));
      z[n].re *= x[n];
      z[n].im *= x[n];
    }
    fft_fwd(z);
    for (std::size_t k = 0; k < N; ++k) y[k] = 2.0 * (z[k] * cis(-kPi * static_cast<f64>(k) / (2.0 * static_cast<f64>(N)))).re;
  }
  return y;
}
// unnormalised DST of type 1..4
inline Vec dst_raw(const Vec& x, int type) {
  const std::size_t N = x.size();
  Vec y(N);
  if (type == 1) {
    Cvec z(2 * N + 2);
    for (std::size_t i = 0; i < N; ++i) {
      z[i + 1].re = x[i];
      z[2 * N + 1 - i].re = -x[i];
    }
    fft_fwd(z);
    for (std::size_t k = 0; k < N; ++k) y[k] = -z[k + 1].im;
  } else if (type == 2) {
    Cvec z(2 * N);
    for (std::size_t i = 0; i < N; ++i) z[i].re = x[i];
    fft_fwd(z);
    for (std::size_t k = 0; k < N; ++k) y[k] = -2.0 * (z[k + 1] * cis(-kPi * static_cast<f64>(k + 1) / (2.0 * static_cast<f64>(N)))).im;
  } else if (type == 3) {
    Cvec z(2 * N);
    for (std::size_t m = 1; m <= N; ++m) {
      const f64 c = m < N ? 2.0 : 1.0;
      z[m] = cis(-kPi * static_cast<f64>(m) / (2.0 * static_cast<f64>(N)));
      z[m].re *= c * x[m - 1];
      z[m].im *= c * x[m - 1];
    }
    fft_fwd(z);
    for (std::size_t k = 0; k < N; ++k) y[k] = -z[k].im;
  } else {
    Cvec z(2 * N);
    for (std::size_t n = 0; n < N; ++n) {
      z[n] = cis(-kPi * static_cast<f64>(2 * n + 1) / (4.0 * static_cast<f64>(N)));
      z[n].re *= x[n];
      z[n].im *= x[n];
    }
    fft_fwd(z);
    for (std::size_t k = 0; k < N; ++k) y[k] = -2.0 * (z[k] * cis(-kPi * static_cast<f64>(k) / (2.0 * static_cast<f64>(N)))).im;
  }
  return y;
}

inline bool type_ok(i64 type, std::size_t n, bool dct) { return type >= 1 && type <= 4 && n >= (dct && type == 1 ? 2u : 1u); }

// DCT with the requested normalisation; ortho versions are orthonormal matrices (scipy norm="ortho")
inline Vec dct_norm(Vec x, int type, bool ortho) {
  const std::size_t N = x.size();
  const f64 n = static_cast<f64>(N);
  if (!ortho) return dct_raw(x, type);
  const f64 r2 = std::sqrt(2.0);
  Vec y;
  switch (type) {
    case 1:
      x[0] *= r2;
      x[N - 1] *= r2;
      y = dct_raw(x, 1);
      for (auto& v : y) v *= std::sqrt(1.0 / (2.0 * (n - 1.0)));
      y[0] /= r2;
      y[N - 1] /= r2;
      return y;
    case 2:
      y = dct_raw(x, 2);
      y[0] *= std::sqrt(1.0 / (4.0 * n));
      for (std::size_t k = 1; k < N; ++k) y[k] *= std::sqrt(1.0 / (2.0 * n));
      return y;
    case 3:
      x[0] *= std::sqrt(1.0 / n);
      for (std::size_t k = 1; k < N; ++k) x[k] *= std::sqrt(1.0 / (2.0 * n));
      return dct_raw(x, 3);
    default:
      y = dct_raw(x, 4);
      for (auto& v : y) v *= std::sqrt(1.0 / (2.0 * n));
      return y;
  }
}
inline Vec dst_norm(Vec x, int type, bool ortho) {
  const std::size_t N = x.size();
  const f64 n = static_cast<f64>(N);
  if (!ortho) return dst_raw(x, type);
  Vec y;
  switch (type) {
    case 1:
      y = dst_raw(x, 1);
      for (auto& v : y) v *= std::sqrt(1.0 / (2.0 * (n + 1.0)));
      return y;
    case 2:
      y = dst_raw(x, 2);
      for (std::size_t k = 0; k + 1 < N; ++k) y[k] *= std::sqrt(1.0 / (2.0 * n));
      y[N - 1] *= std::sqrt(1.0 / (4.0 * n));
      return y;
    case 3:
      for (std::size_t k = 0; k + 1 < N; ++k) x[k] *= std::sqrt(1.0 / (2.0 * n));
      x[N - 1] *= std::sqrt(1.0 / n);
      return dst_raw(x, 3);
    default:
      y = dst_raw(x, 4);
      for (auto& v : y) v *= std::sqrt(1.0 / (2.0 * n));
      return y;
  }
}

}  // namespace detail

// discrete cosine transform of type 1..4: type 2 y_k = 2 sum_n x_n cos(pi k (2n + 1) / (2N)); ortho = true gives the orthonormal version
inline Vec dct(Span x, i64 type = 2, bool ortho = false) {
  if (!detail::type_ok(type, x.size(), true)) return Vec{};
  if (!detail::all_finite(x)) return detail::nan_vec(x.size());
  return detail::dct_norm(Vec(x.begin(), x.end()), static_cast<int>(type), ortho);
}
// inverse DCT: idct(dct(x, t), t) = x
inline Vec idct(Span x, i64 type = 2, bool ortho = false) {
  if (!detail::type_ok(type, x.size(), true)) return Vec{};
  if (!detail::all_finite(x)) return detail::nan_vec(x.size());
  const f64 n = static_cast<f64>(x.size());
  const int inv_type = type == 2 ? 3 : (type == 3 ? 2 : static_cast<int>(type));
  Vec y = detail::dct_norm(Vec(x.begin(), x.end()), inv_type, ortho);
  if (!ortho) {
    const f64 s = type == 1 ? 1.0 / (2.0 * (n - 1.0)) : 1.0 / (2.0 * n);
    for (auto& v : y) v *= s;
  }
  return y;
}
// discrete sine transform of type 1..4: type 2 y_k = 2 sum_n x_n sin(pi (k + 1)(2n + 1) / (2N))
inline Vec dst(Span x, i64 type = 2, bool ortho = false) {
  if (!detail::type_ok(type, x.size(), false)) return Vec{};
  if (!detail::all_finite(x)) return detail::nan_vec(x.size());
  return detail::dst_norm(Vec(x.begin(), x.end()), static_cast<int>(type), ortho);
}
inline Vec idst(Span x, i64 type = 2, bool ortho = false) {
  if (!detail::type_ok(type, x.size(), false)) return Vec{};
  if (!detail::all_finite(x)) return detail::nan_vec(x.size());
  const f64 n = static_cast<f64>(x.size());
  const int inv_type = type == 2 ? 3 : (type == 3 ? 2 : static_cast<int>(type));
  Vec y = detail::dst_norm(Vec(x.begin(), x.end()), inv_type, ortho);
  if (!ortho) {
    const f64 s = type == 1 ? 1.0 / (2.0 * (n + 1.0)) : 1.0 / (2.0 * n);
    for (auto& v : y) v *= s;
  }
  return y;
}

// ===============================================================================================================
// Hilbert transform and the analytic signal
// ===============================================================================================================
// analytic signal x + i H[x] (scipy.signal.hilbert): returns (re, im) where re = x and im = the Hilbert transform
inline std::tuple<Vec, Vec> hilbert_analytic(Span x) {
  const std::size_t n = x.size();
  if (n == 0) return {};
  if (!detail::all_finite(x)) return detail::nan_pair(n);
  auto a = detail::from_real(x, n);
  detail::fft_fwd(a);
  for (std::size_t k = 0; k < n; ++k) {
    f64 h;
    if (k == 0) h = 1.0;
    else if (n % 2 == 0) h = k < n / 2 ? 2.0 : (k == n / 2 ? 1.0 : 0.0);
    else h = k <= (n - 1) / 2 ? 2.0 : 0.0;
    a[k].re *= h;
    a[k].im *= h;
  }
  detail::fft_dir(a, true);
  return detail::split(a, n, 1.0 / static_cast<f64>(n));
}
inline Vec hilbert_transform(Span x) { return std::get<1>(hilbert_analytic(x)); }
// instantaneous amplitude |x + i H[x]|
inline Vec hilbert_envelope(Span x) {
  const auto [re, im] = hilbert_analytic(x);
  return complex_magnitude(re, im);
}
// unwrap radian phase: jumps larger than pi between neighbours are corrected by multiples of 2 pi (numpy.unwrap)
inline Vec phase_unwrap(Span p) {
  Vec out(p.begin(), p.end());
  const f64 two_pi = 2.0 * detail::kPi;
  f64 corr = 0.0;
  for (std::size_t i = 1; i < p.size(); ++i) {
    const f64 dd = p[i] - p[i - 1];
    f64 ddmod = std::fmod(dd + detail::kPi, two_pi);
    if (ddmod < 0.0) ddmod += two_pi;
    ddmod -= detail::kPi;
    if (ddmod == -detail::kPi && dd > 0.0) ddmod = detail::kPi;
    f64 pc = ddmod - dd;
    if (std::fabs(dd) < detail::kPi) pc = 0.0;
    corr += pc;
    out[i] = p[i] + corr;
  }
  return out;
}
// unwrapped instantaneous phase (radians) of the analytic signal
inline Vec hilbert_phase(Span x) {
  const auto [re, im] = hilbert_analytic(x);
  const Vec ph = complex_phase(re, im);
  return phase_unwrap(ph);
}
// instantaneous frequency (Hz) between consecutive samples: diff(unwrapped phase) * fs / (2 pi); n - 1 values
inline Vec hilbert_frequency(Span x, f64 fs = 1.0) {
  const Vec ph = hilbert_phase(x);
  if (ph.size() < 2) return Vec{};
  Vec out(ph.size() - 1);
  for (std::size_t i = 0; i + 1 < ph.size(); ++i) out[i] = (ph[i + 1] - ph[i]) * fs / (2.0 * detail::kPi);
  return out;
}

// ===============================================================================================================
// Convolution and correlation
// ===============================================================================================================
namespace detail {
enum class Mode { Full, Same, Valid, Bad };
inline Mode parse_mode(std::string_view m) {
  if (m == "full") return Mode::Full;
  if (m == "same") return Mode::Same;
  if (m == "valid") return Mode::Valid;
  return Mode::Bad;
}
// full linear convolution by definition
inline Vec conv_full_direct(Span a, Span b) {
  Vec out(a.size() + b.size() - 1, 0.0);
  for (std::size_t i = 0; i < a.size(); ++i)
    for (std::size_t j = 0; j < b.size(); ++j) out[i + j] += a[i] * b[j];
  return out;
}
inline Vec conv_full_fft(Span a, Span b) {
  const std::size_t n = a.size() + b.size() - 1;
  const std::size_t m = pow2_ge(n);
  Cvec x = from_real(a, m), y = from_real(b, m);
  fft_pow2(x, false);
  fft_pow2(y, false);
  for (std::size_t k = 0; k < m; ++k) x[k] = x[k] * y[k];
  fft_pow2(x, true);
  Vec out(n);
  for (std::size_t i = 0; i < n; ++i) out[i] = x[i].re / static_cast<f64>(m);
  return out;
}
// scipy output selection: same = first-input length centred, valid = fully overlapping part (length max - min + 1)
inline Vec select_mode(const Vec& full, std::size_t na, std::size_t nb, Mode mode) {
  if (mode == Mode::Full) return full;
  const std::size_t len = mode == Mode::Same ? na : (std::max(na, nb) - std::min(na, nb) + 1);
  const std::size_t start = (full.size() - len) / 2;
  return Vec(full.begin() + static_cast<std::ptrdiff_t>(start), full.begin() + static_cast<std::ptrdiff_t>(start + len));
}
inline Vec reversed(Span x) { return Vec(x.rbegin(), x.rend()); }
}  // namespace detail

// linear convolution by the O(n m) definition; mode "full" (n + m - 1 values), "same" (length of a, centred) or "valid" (scipy.signal.convolve)
inline Vec convolve_direct(Span a, Span b, std::string_view mode = "full") {
  const auto md = detail::parse_mode(mode);
  if (md == detail::Mode::Bad || a.empty() || b.empty()) return Vec{};
  return detail::select_mode(detail::conv_full_direct(a, b), a.size(), b.size(), md);
}
// the same linear convolution computed with FFTs in O(n log n); any NaN or infinite value makes the whole output NaN
inline Vec convolve_fft(Span a, Span b, std::string_view mode = "full") {
  const auto md = detail::parse_mode(mode);
  if (md == detail::Mode::Bad || a.empty() || b.empty()) return Vec{};
  const Vec full = detail::all_finite(a) && detail::all_finite(b) ? detail::conv_full_fft(a, b) : detail::nan_vec(a.size() + b.size() - 1);
  return detail::select_mode(full, a.size(), b.size(), md);
}
// circular convolution of two series of the same length (via FFT): c[k] = sum_j a[j] b[(k - j) mod n]
inline Vec convolve_circular(Span a, Span b) {
  if (a.size() != b.size() || a.empty()) return Vec{};
  if (!detail::all_finite(a) || !detail::all_finite(b)) return detail::nan_vec(a.size());
  const std::size_t n = a.size();
  auto x = detail::from_real(a, n), y = detail::from_real(b, n);
  detail::fft_fwd(x);
  detail::fft_fwd(y);
  for (std::size_t k = 0; k < n; ++k) x[k] = x[k] * y[k];
  detail::fft_dir(x, true);
  Vec out(n);
  for (std::size_t i = 0; i < n; ++i) out[i] = x[i].re / static_cast<f64>(n);
  return out;
}
// cross-correlation c[k] = sum_n a[n + k] * b[n] in the scipy.signal.correlate layout, by definition
inline Vec correlate_direct(Span a, Span b, std::string_view mode = "full") {
  const auto md = detail::parse_mode(mode);
  if (md == detail::Mode::Bad || a.empty() || b.empty()) return Vec{};
  const Vec rb = detail::reversed(b);
  return detail::select_mode(detail::conv_full_direct(a, rb), a.size(), b.size(), md);
}
inline Vec correlate_fft(Span a, Span b, std::string_view mode = "full") {
  const auto md = detail::parse_mode(mode);
  if (md == detail::Mode::Bad || a.empty() || b.empty()) return Vec{};
  const Vec rb = detail::reversed(b);
  const Vec full = detail::all_finite(a) && detail::all_finite(b) ? detail::conv_full_fft(a, rb) : detail::nan_vec(a.size() + b.size() - 1);
  return detail::select_mode(full, a.size(), b.size(), md);
}
// full cross-correlation with its lags (lags -(len(y) - 1) .. len(x) - 1; positive lag: x lags behind y). normalize = true divides by sqrt(sum x^2 sum y^2)
inline std::tuple<Vec, Vec> xcorr(Span x, Span y, bool normalize = false) {
  if (x.empty() || y.empty()) return {};
  Vec c = x.size() * y.size() > 4096 ? correlate_fft(x, y, "full") : correlate_direct(x, y, "full");
  if (normalize) {
    f64 sx = 0.0, sy = 0.0;
    for (const f64 v : x) sx += v * v;
    for (const f64 v : y) sy += v * v;
    const f64 d = std::sqrt(sx * sy);
    for (auto& v : c) v = d > 0.0 ? v / d : NaN;
  }
  Vec lags(c.size());
  for (std::size_t i = 0; i < c.size(); ++i) lags[i] = static_cast<f64>(static_cast<i64>(i) - static_cast<i64>(y.size()) + 1);
  return {lags, c};
}
// sample autocorrelation at lags 0..nlags computed with FFTs (O(n log n)); equals acf(x, nlags) of the time-series package. Lags >= n are NaN.
inline Vec autocorr_fft(Span x, i64 nlags, bool demean = true) {
  if (nlags < 0 || x.empty()) return Vec{};
  const std::size_t n = x.size();
  Vec out(static_cast<std::size_t>(nlags) + 1, NaN);
  if (!detail::all_finite(x)) return out;
  f64 m = 0.0;
  if (demean) {
    for (const f64 v : x) m += v;
    m /= static_cast<f64>(n);
  }
  const std::size_t L = detail::pow2_ge(2 * n);
  detail::Cvec a(L);
  for (std::size_t i = 0; i < n; ++i) a[i].re = x[i] - m;
  detail::fft_pow2(a, false);
  for (auto& c : a) c = {c.re * c.re + c.im * c.im, 0.0};
  detail::fft_pow2(a, true);
  const f64 r0 = a[0].re;
  if (!(r0 > 0.0)) return out;
  for (std::size_t k = 0; k <= static_cast<std::size_t>(nlags) && k < n; ++k) out[k] = a[k].re / r0;
  return out;
}

// ===============================================================================================================
// Goertzel single-bin DFT, chirp-z transform and 2-D FFT
// ===============================================================================================================
// X(k) = sum_n x[n] exp(-2 pi i k n / N) for a single (possibly fractional) bin index k, by the Goertzel recurrence; returns (re, im)
inline std::tuple<f64, f64> goertzel(Span x, f64 k) {
  if (x.empty() || !scrub::is_finite(k) || !detail::all_finite(x)) return {NaN, NaN};
  const f64 N = static_cast<f64>(x.size());
  const f64 w = 2.0 * detail::kPi * k / N;
  const f64 coeff = 2.0 * std::cos(w);
  f64 s1 = 0.0, s2 = 0.0;
  for (const f64 v : x) {
    const f64 s0 = v + coeff * s1 - s2;
    s2 = s1;
    s1 = s0;
  }
  // y = e^{iw} s1 - s2 equals sum x[n] e^{iw (N - n)}; multiply by e^{-iwN}
  const detail::Cx y = detail::Cx{std::cos(w) * s1 - s2, std::sin(w) * s1} * detail::cis(-w * N);
  return {y.re, y.im};
}
// |X(f)|^2 at frequency f (Hz) of a series sampled at fs: the fractional bin is k = f N / fs
inline f64 goertzel_power(Span x, f64 freq, f64 fs) {
  if (x.empty() || !(fs > 0.0) || !scrub::is_finite(freq)) return NaN;
  const auto [re, im] = goertzel(x, freq * static_cast<f64>(x.size()) / fs);
  return re * re + im * im;
}
// chirp-z transform: X[k] = sum_n x[n] a^-n w^(n k), k = 0..m-1, with complex a = (a_re, a_im), w = (w_re, w_im) (scipy.signal.czt); returns (re, im)
inline std::tuple<Vec, Vec> czt(Span re, Span im, i64 m, f64 w_re, f64 w_im, f64 a_re, f64 a_im) {
  const std::size_t n = re.size();
  if (n != im.size() || n == 0 || m < 1) return {};
  const std::size_t mm = static_cast<std::size_t>(m);
  if (!detail::all_finite(re) || !detail::all_finite(im) || !scrub::is_finite(w_re) || !scrub::is_finite(w_im) || !scrub::is_finite(a_re) ||
      !scrub::is_finite(a_im) || (w_re == 0.0 && w_im == 0.0) || (a_re == 0.0 && a_im == 0.0))
    return detail::nan_pair(mm);
  const f64 wmod = std::hypot(w_re, w_im), warg = std::atan2(w_im, w_re);
  const f64 amod = std::hypot(a_re, a_im), aarg = std::atan2(a_im, a_re);
  const std::size_t L = detail::pow2_ge(n + mm - 1);
  auto wpow = [&](f64 e) {  // w^e for real exponent e
    const f64 r = std::exp(e * std::log(wmod));
    return detail::Cx{r * std::cos(e * warg), r * std::sin(e * warg)};
  };
  detail::Cvec x(L), y(L);
  for (std::size_t i = 0; i < n; ++i) {
    const f64 ni = static_cast<f64>(i);
    const f64 r = std::exp(-ni * std::log(amod));
    const detail::Cx an{r * std::cos(-ni * aarg), r * std::sin(-ni * aarg)};  // a^-n
    x[i] = detail::Cx{re[i], im[i]} * an * wpow(0.5 * ni * ni);
  }
  const std::size_t span = std::max(n, mm);
  for (std::size_t k = 0; k < span; ++k) {  // y[j] = w^(-j^2/2) for j = -(n-1) .. m-1, stored cyclically
    const f64 kk = static_cast<f64>(k);
    const detail::Cx v = wpow(-0.5 * kk * kk);
    if (k < mm) y[k] = v;
    if (k >= 1 && k < n) y[L - k] = v;
  }
  detail::fft_pow2(x, false);
  detail::fft_pow2(y, false);
  for (std::size_t k = 0; k < L; ++k) x[k] = x[k] * y[k];
  detail::fft_pow2(x, true);
  Vec ore(mm), oim(mm);
  for (std::size_t k = 0; k < mm; ++k) {
    const f64 kk = static_cast<f64>(k);
    const detail::Cx v = x[k] * wpow(0.5 * kk * kk);
    ore[k] = v.re / static_cast<f64>(L);
    oim[k] = v.im / static_cast<f64>(L);
  }
  return {ore, oim};
}
// zoom FFT: m equally spaced frequencies in [f0, f1) (Hz) for a series sampled at fs (scipy.signal.zoom_fft, endpoint = false); returns (re, im)
inline std::tuple<Vec, Vec> zoom_fft(Span x, i64 m, f64 f0, f64 f1, f64 fs) {
  if (x.empty() || m < 1 || !(fs > 0.0) || !scrub::is_finite(f0) || !scrub::is_finite(f1)) return {};
  const f64 ang_a = 2.0 * detail::kPi * f0 / fs;
  const f64 ang_w = -2.0 * detail::kPi * (f1 - f0) / (static_cast<f64>(m) * fs);
  const Vec zeros(x.size(), 0.0);
  return czt(x, zeros, m, std::cos(ang_w), std::sin(ang_w), std::cos(ang_a), std::sin(ang_a));
}

// 2-D FFT of a matrix (rows then columns); returns (re, im) matrices
inline std::tuple<Matrix, Matrix> fft2(const Matrix& m) {
  if (m.empty() || static_cast<i64>(m.a.size()) != m.rows * m.cols) return {};
  for (const f64 v : m.a)
    if (!scrub::is_finite(v)) return {Matrix::nan_matrix(m.rows, m.cols), Matrix::nan_matrix(m.rows, m.cols)};
  const std::size_t R = static_cast<std::size_t>(m.rows), C = static_cast<std::size_t>(m.cols);
  detail::Cvec all(R * C);
  for (std::size_t i = 0; i < R * C; ++i) all[i].re = m.a[i];
  detail::Cvec line;
  for (std::size_t r = 0; r < R; ++r) {
    line.assign(all.begin() + static_cast<std::ptrdiff_t>(r * C), all.begin() + static_cast<std::ptrdiff_t>((r + 1) * C));
    detail::fft_fwd(line);
    std::copy(line.begin(), line.end(), all.begin() + static_cast<std::ptrdiff_t>(r * C));
  }
  for (std::size_t c = 0; c < C; ++c) {
    line.resize(R);
    for (std::size_t r = 0; r < R; ++r) line[r] = all[r * C + c];
    detail::fft_fwd(line);
    for (std::size_t r = 0; r < R; ++r) all[r * C + c] = line[r];
  }
  Matrix ore(m.rows, m.cols, 0.0), oim(m.rows, m.cols, 0.0);
  for (std::size_t i = 0; i < R * C; ++i) {
    ore.a[i] = all[i].re;
    oim.a[i] = all[i].im;
  }
  return {ore, oim};
}
// inverse 2-D FFT of a complex matrix (re, im), 1 / (rows cols) scaling; returns (re, im)
inline std::tuple<Matrix, Matrix> ifft2(const Matrix& re, const Matrix& im) {
  if (re.empty() || re.rows != im.rows || re.cols != im.cols) return {};
  const std::size_t R = static_cast<std::size_t>(re.rows), C = static_cast<std::size_t>(re.cols);
  detail::Cvec all(R * C);
  for (std::size_t i = 0; i < R * C; ++i) {
    if (!scrub::is_finite(re.a[i]) || !scrub::is_finite(im.a[i])) return {Matrix::nan_matrix(re.rows, re.cols), Matrix::nan_matrix(re.rows, re.cols)};
    all[i] = {re.a[i], im.a[i]};
  }
  detail::Cvec line;
  for (std::size_t r = 0; r < R; ++r) {
    line.assign(all.begin() + static_cast<std::ptrdiff_t>(r * C), all.begin() + static_cast<std::ptrdiff_t>((r + 1) * C));
    detail::fft_dir(line, true);
    std::copy(line.begin(), line.end(), all.begin() + static_cast<std::ptrdiff_t>(r * C));
  }
  for (std::size_t c = 0; c < C; ++c) {
    line.resize(R);
    for (std::size_t r = 0; r < R; ++r) line[r] = all[r * C + c];
    detail::fft_dir(line, true);
    for (std::size_t r = 0; r < R; ++r) all[r * C + c] = line[r];
  }
  const f64 s = 1.0 / static_cast<f64>(R * C);
  Matrix ore(re.rows, re.cols, 0.0), oim(re.rows, re.cols, 0.0);
  for (std::size_t i = 0; i < R * C; ++i) {
    ore.a[i] = all[i].re * s;
    oim.a[i] = all[i].im * s;
  }
  return {ore, oim};
}

}  // namespace scrub::math::sig

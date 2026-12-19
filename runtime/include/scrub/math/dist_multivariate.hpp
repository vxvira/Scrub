// Scrub math: multivariate distributions: bivariate normal (pdf, cdf via Owen's T, orthant and rectangle probabilities),
// multivariate normal and multivariate Student t (log density from a mean vector and covariance Matrix, entropy, KL),
// Dirichlet and multinomial. Covariance matrices must be symmetric positive definite; anything else gives NaN.
// A covariance is factorised with a private Cholesky routine, so no singular or indefinite matrix is silently accepted.
#pragma once
#include "dist_continuous.hpp"

namespace scrub::math::dist {

namespace impl {
// lower Cholesky factor of a symmetric positive definite matrix; false if not square, not finite, asymmetric or not PD
inline bool chol_spd(const Matrix& a, Matrix& l) {
  const i64 n = a.rows;
  if (n < 1 || a.cols != n) return false;
  f64 scale = 0.0;
  for (i64 i = 0; i < n; ++i)
    for (i64 j = 0; j < n; ++j) {
      const f64 v = a(i, j);
      if (!is_finite(v)) return false;
      scale = std::max(scale, std::fabs(v));
    }
  for (i64 i = 0; i < n; ++i)
    for (i64 j = 0; j < i; ++j)
      if (std::fabs(a(i, j) - a(j, i)) > 1e-9 * scale) return false;
  l = Matrix(n, n, 0.0);
  for (i64 j = 0; j < n; ++j) {
    f64 d = a(j, j);
    for (i64 k = 0; k < j; ++k) d -= l(j, k) * l(j, k);
    if (!(d > 0.0)) return false;
    l(j, j) = std::sqrt(d);
    for (i64 i = j + 1; i < n; ++i) {
      f64 s = 0.5 * (a(i, j) + a(j, i));
      for (i64 k = 0; k < j; ++k) s -= l(i, k) * l(j, k);
      l(i, j) = s / l(j, j);
    }
  }
  return true;
}
inline f64 chol_logdet(const Matrix& l) {
  f64 s = 0.0;
  for (i64 i = 0; i < l.rows; ++i) s += std::log(l(i, i));
  return 2.0 * s;
}
// solves L y = b (forward substitution)
inline void chol_forward(const Matrix& l, std::vector<f64>& y) {
  const i64 n = l.rows;
  for (i64 i = 0; i < n; ++i) {
    f64 s = y[static_cast<std::size_t>(i)];
    for (i64 k = 0; k < i; ++k) s -= l(i, k) * y[static_cast<std::size_t>(k)];
    y[static_cast<std::size_t>(i)] = s / l(i, i);
  }
}
// squared Mahalanobis distance of row `x` (length n) from `mean` under the factor l; NaN if any input is not finite
inline f64 maha_sq_chol(const Matrix& l, const f64* x, Span mean) {
  const std::size_t n = mean.size();
  std::vector<f64> y(n);
  for (std::size_t i = 0; i < n; ++i) {
    if (!is_finite(x[i]) || !is_finite(mean[i])) return NaN;
    y[i] = x[i] - mean[i];
  }
  chol_forward(l, y);
  f64 s = 0.0;
  for (f64 v : y) s += v * v;
  return s;
}
inline constexpr f64 kLog2Pi = 1.8378770664093454836;  // ln(2 pi)
// ln Gamma(a + b) - ln Gamma(a) for a > 0, b >= 0, without the cancellation of two huge log-gammas when a is large
inline f64 lgamma_ratio(f64 a, f64 b) {
  if (a < 20.0) return log_gamma(a + b) - log_gamma(a);
  return b * std::log(a) + (a + b - 0.5) * std::log1p(b / a) - b + stirlerr(a + b) - stirlerr(a);
}

// ---- bivariate normal --------------------------------------------------------------------------------------
inline bool bv_scale_ok(f64 sx, f64 sy, f64 rho) { return sx > 0.0 && sy > 0.0 && rho >= -1.0 && rho <= 1.0; }

// P(X <= h, Y <= k) for standard normals with correlation r, |r| < 1, both h,k finite and h <= 0, k <= 0 (Owen 1956)
inline f64 bvn_nonpos(f64 h, f64 k, f64 r) {
  const f64 s = std::sqrt((1.0 - r) * (1.0 + r));
  if (h == 0.0) return 0.5 * ndtr(k) + owens_t(k, r / s);
  if (k == 0.0) return 0.5 * ndtr(h) + owens_t(h, r / s);
  const f64 ah = (k - r * h) / (h * s), ak = (h - r * k) / (k * s);
  return 0.5 * (ndtr(h) + ndtr(k)) - owens_t(h, ah) - owens_t(k, ak);
}
// standard bivariate normal cdf, any finite or infinite h,k and -1 <= r <= 1
inline f64 bvn_cdf(f64 h, f64 k, f64 r) {
  if (is_nan(h) || is_nan(k) || is_nan(r) || r < -1.0 || r > 1.0) return NaN;
  if (h == -Inf || k == -Inf) return 0.0;
  if (h == Inf) return ndtr(k);
  if (k == Inf) return ndtr(h);
  if (r == 1.0) return ndtr(std::min(h, k));
  if (r == -1.0) return h + k <= 0.0 ? 0.0 : std::max(0.0, ndtr(h) - ndtr(-k));
  if (h <= 0.0 && k <= 0.0) return bvn_nonpos(h, k, r);
  if (h >= 0.0 && k >= 0.0) return 1.0 - ndtr(-h) - ndtr(-k) + bvn_nonpos(-h, -k, r);
  if (h < 0.0) return std::max(0.0, ndtr(h) - bvn_nonpos(h, -k, -r));  // h < 0 < k
  return std::max(0.0, ndtr(k) - bvn_nonpos(-h, k, -r));                // k < 0 < h
}
}  // namespace impl

// P(X <= x, Y <= y) for a bivariate normal with correlation rho (and optional means and standard deviations)
inline f64 bvnormcdf(f64 x, f64 y, f64 rho, f64 mux = 0.0, f64 muy = 0.0, f64 sx = 1.0, f64 sy = 1.0) {
  if (is_nan(x) || is_nan(y) || is_nan(rho) || is_nan(mux) || is_nan(muy) || is_nan(sx) || is_nan(sy)) return NaN;
  if (!impl::bv_scale_ok(sx, sy, rho)) return NaN;
  return std::min(1.0, impl::bvn_cdf((x - mux) / sx, (y - muy) / sy, rho));
}
// P(X > x, Y > y): the upper orthant probability
inline f64 bvnormsf(f64 x, f64 y, f64 rho, f64 mux = 0.0, f64 muy = 0.0, f64 sx = 1.0, f64 sy = 1.0) {
  if (is_nan(x) || is_nan(y) || is_nan(rho) || is_nan(mux) || is_nan(muy) || is_nan(sx) || is_nan(sy)) return NaN;
  if (!impl::bv_scale_ok(sx, sy, rho)) return NaN;
  return std::min(1.0, impl::bvn_cdf(-(x - mux) / sx, -(y - muy) / sy, rho));
}
// P(x1 < X <= x2, y1 < Y <= y2)
inline f64 bvnormrect(f64 x1, f64 x2, f64 y1, f64 y2, f64 rho, f64 mux = 0.0, f64 muy = 0.0, f64 sx = 1.0, f64 sy = 1.0) {
  if (is_nan(x1) || is_nan(x2) || is_nan(y1) || is_nan(y2) || is_nan(rho) || is_nan(mux) || is_nan(muy) || is_nan(sx) || is_nan(sy)) return NaN;
  if (!impl::bv_scale_ok(sx, sy, rho)) return NaN;
  if (x2 <= x1 || y2 <= y1) return 0.0;
  const f64 a = (x1 - mux) / sx, b = (x2 - mux) / sx, c = (y1 - muy) / sy, d = (y2 - muy) / sy;
  const f64 v = impl::bvn_cdf(b, d, rho) - impl::bvn_cdf(a, d, rho) - impl::bvn_cdf(b, c, rho) + impl::bvn_cdf(a, c, rho);
  return std::max(0.0, v);
}
inline f64 bvnormlogpdf(f64 x, f64 y, f64 rho, f64 mux = 0.0, f64 muy = 0.0, f64 sx = 1.0, f64 sy = 1.0) {
  if (is_nan(x) || is_nan(y) || is_nan(rho) || is_nan(mux) || is_nan(muy) || is_nan(sx) || is_nan(sy)) return NaN;
  if (!(sx > 0.0 && sy > 0.0 && rho > -1.0 && rho < 1.0)) return NaN;
  const f64 u = (x - mux) / sx, v = (y - muy) / sy, om = (1.0 - rho) * (1.0 + rho);
  return -(u * u - 2.0 * rho * u * v + v * v) / (2.0 * om) - impl::kLog2Pi - std::log(sx) - std::log(sy) - 0.5 * std::log(om);
}
inline f64 bvnormpdf(f64 x, f64 y, f64 rho, f64 mux = 0.0, f64 muy = 0.0, f64 sx = 1.0, f64 sy = 1.0) {
  const f64 l = bvnormlogpdf(x, y, rho, mux, muy, sx, sy);
  return is_nan(l) ? NaN : std::exp(l);
}
// mean and standard deviation of Y given X = x
inline std::tuple<f64, f64> bvnormcond(f64 x, f64 rho, f64 mux = 0.0, f64 muy = 0.0, f64 sx = 1.0, f64 sy = 1.0) {
  if (is_nan(x) || is_nan(rho) || is_nan(mux) || is_nan(muy) || is_nan(sx) || is_nan(sy) || !impl::bv_scale_ok(sx, sy, rho)) return {NaN, NaN};
  return {muy + rho * sy * (x - mux) / sx, sy * std::sqrt((1.0 - rho) * (1.0 + rho))};
}

// ---------------------------------------------------------------------------------------------------------
// Multivariate normal
// ---------------------------------------------------------------------------------------------------------
inline f64 mvnormlogpdf(Span x, Span mean, const Matrix& cov) {
  const i64 n = static_cast<i64>(x.size());
  if (n < 1 || mean.size() != x.size() || cov.rows != n || cov.cols != n) return NaN;
  Matrix l;
  if (!impl::chol_spd(cov, l)) return NaN;
  const f64 q = impl::maha_sq_chol(l, x.data(), mean);
  return -0.5 * (static_cast<f64>(n) * impl::kLog2Pi + impl::chol_logdet(l) + q);
}
inline f64 mvnormpdf(Span x, Span mean, const Matrix& cov) {
  const f64 l = mvnormlogpdf(x, mean, cov);
  return is_nan(l) ? NaN : std::exp(l);
}
// log density of every row of `data` (one observation per row)
inline Vec mvnormlogpdf_rows(const Matrix& data, Span mean, const Matrix& cov) {
  const i64 n = static_cast<i64>(mean.size());
  if (n < 1 || data.cols != n || cov.rows != n || cov.cols != n || data.rows < 0) return Vec(static_cast<std::size_t>(std::max<i64>(data.rows, 0)), NaN);
  Matrix l;
  if (!impl::chol_spd(cov, l)) return Vec(static_cast<std::size_t>(data.rows), NaN);
  const f64 c = static_cast<f64>(n) * impl::kLog2Pi + impl::chol_logdet(l);
  Vec out(static_cast<std::size_t>(data.rows));
  for (i64 r = 0; r < data.rows; ++r) out[static_cast<std::size_t>(r)] = -0.5 * (c + impl::maha_sq_chol(l, data.a.data() + static_cast<std::size_t>(r * n), mean));
  return out;
}
inline f64 mvnormentropy(const Matrix& cov) {
  Matrix l;
  if (!impl::chol_spd(cov, l)) return NaN;
  return 0.5 * (static_cast<f64>(cov.rows) * (1.0 + impl::kLog2Pi) + impl::chol_logdet(l));
}
// KL( N(mean0, cov0) || N(mean1, cov1) )
inline f64 mvnormkl(Span mean0, const Matrix& cov0, Span mean1, const Matrix& cov1) {
  const i64 n = static_cast<i64>(mean0.size());
  if (n < 1 || mean1.size() != mean0.size() || cov0.rows != n || cov0.cols != n || cov1.rows != n || cov1.cols != n) return NaN;
  Matrix l0, l1;
  if (!impl::chol_spd(cov0, l0) || !impl::chol_spd(cov1, l1)) return NaN;
  f64 tr = 0.0;  // tr(S1^-1 S0) = || L1^-1 L0 ||_F^2
  for (i64 c = 0; c < n; ++c) {
    std::vector<f64> col(static_cast<std::size_t>(n));
    for (i64 r = 0; r < n; ++r) col[static_cast<std::size_t>(r)] = l0(r, c);
    impl::chol_forward(l1, col);
    for (f64 v : col) tr += v * v;
  }
  std::vector<f64> d(static_cast<std::size_t>(n));
  for (std::size_t i = 0; i < d.size(); ++i) {
    if (!is_finite(mean0[i]) || !is_finite(mean1[i])) return NaN;
    d[i] = mean1[i] - mean0[i];
  }
  impl::chol_forward(l1, d);
  f64 q = 0.0;
  for (f64 v : d) q += v * v;
  return 0.5 * (tr + q - static_cast<f64>(n) + impl::chol_logdet(l1) - impl::chol_logdet(l0));
}

// ---------------------------------------------------------------------------------------------------------
// Multivariate Student t (location, shape matrix, degrees of freedom)
// ---------------------------------------------------------------------------------------------------------
inline f64 mvtlogpdf(Span x, Span loc, const Matrix& shape, f64 df) {
  const i64 n = static_cast<i64>(x.size());
  if (n < 1 || loc.size() != x.size() || shape.rows != n || shape.cols != n || !(df > 0.0) || is_nan(df)) return NaN;
  Matrix l;
  if (!impl::chol_spd(shape, l)) return NaN;
  const f64 q = impl::maha_sq_chol(l, x.data(), loc), p = static_cast<f64>(n);
  if (is_nan(q)) return NaN;
  if (std::isinf(df)) return -0.5 * (p * impl::kLog2Pi + impl::chol_logdet(l) + q);
  return impl::lgamma_ratio(0.5 * df, 0.5 * p) - 0.5 * p * std::log(df * impl::kPi) - 0.5 * impl::chol_logdet(l) - 0.5 * (df + p) * std::log1p(q / df);
}
inline f64 mvtpdf(Span x, Span loc, const Matrix& shape, f64 df) {
  const f64 l = mvtlogpdf(x, loc, shape, df);
  return is_nan(l) ? NaN : std::exp(l);
}

// ---------------------------------------------------------------------------------------------------------
// Dirichlet and multinomial
// ---------------------------------------------------------------------------------------------------------
namespace impl {
inline bool alpha_ok(Span a) {
  if (a.size() < 2) return false;
  for (f64 v : a)
    if (!(v > 0.0) || !is_finite(v)) return false;
  return true;
}
inline f64 log_mbeta(Span a) {  // log of the multivariate beta function
  f64 s = 0.0, t = 0.0;
  for (f64 v : a) { s += log_gamma(v); t += v; }
  return s - log_gamma(t);
}
}  // namespace impl

inline f64 dirichletlogpdf(Span x, Span alpha) {
  if (!impl::alpha_ok(alpha) || x.size() != alpha.size()) return NaN;
  f64 sum = 0.0;
  for (f64 v : x) {
    if (!is_finite(v) || v < 0.0 || v > 1.0) return NaN;
    sum += v;
  }
  if (std::fabs(sum - 1.0) > 1e-9) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < x.size(); ++i) {
    if (alpha[i] == 1.0) continue;
    if (x[i] == 0.0) return alpha[i] > 1.0 ? -Inf : Inf;
    s += (alpha[i] - 1.0) * std::log(x[i]);
  }
  return s - impl::log_mbeta(alpha);
}
inline f64 dirichletpdf(Span x, Span alpha) {
  const f64 l = dirichletlogpdf(x, alpha);
  return is_nan(l) ? NaN : std::exp(l);
}
inline Vec dirichletmean(Span alpha) {
  if (!impl::alpha_ok(alpha)) return Vec(alpha.size(), NaN);
  f64 t = 0.0;
  for (f64 v : alpha) t += v;
  Vec out(alpha.size());
  for (std::size_t i = 0; i < out.size(); ++i) out[i] = alpha[i] / t;
  return out;
}
inline Vec dirichletvar(Span alpha) {
  if (!impl::alpha_ok(alpha)) return Vec(alpha.size(), NaN);
  f64 t = 0.0;
  for (f64 v : alpha) t += v;
  Vec out(alpha.size());
  for (std::size_t i = 0; i < out.size(); ++i) out[i] = alpha[i] * (t - alpha[i]) / (t * t * (t + 1.0));
  return out;
}
inline f64 dirichletentropy(Span alpha) {
  if (!impl::alpha_ok(alpha)) return NaN;
  f64 t = 0.0, s = 0.0;
  for (f64 v : alpha) { t += v; s += (v - 1.0) * digamma(v); }
  return impl::log_mbeta(alpha) + (t - static_cast<f64>(alpha.size())) * digamma(t) - s;
}

inline f64 multinomlogpmf(std::span<const i64> counts, Span probs) {
  if (probs.size() < 2 || counts.size() != probs.size()) return NaN;
  f64 psum = 0.0;
  i64 n = 0;
  for (std::size_t i = 0; i < probs.size(); ++i) {
    if (!(probs[i] >= 0.0 && probs[i] <= 1.0) || counts[i] < 0) return NaN;
    psum += probs[i];
    n += counts[i];
  }
  if (std::fabs(psum - 1.0) > 1e-9) return NaN;
  f64 s = log_gamma(static_cast<f64>(n) + 1.0);
  for (std::size_t i = 0; i < probs.size(); ++i) {
    const f64 c = static_cast<f64>(counts[i]);
    s -= log_gamma(c + 1.0);
    if (counts[i] > 0) {
      if (probs[i] == 0.0) return -Inf;
      s += c * std::log(probs[i]);
    }
  }
  return s;
}
inline f64 multinompmf(std::span<const i64> counts, Span probs) {
  const f64 l = multinomlogpmf(counts, probs);
  return is_nan(l) ? NaN : std::exp(l);
}

}  // namespace scrub::math::dist

// Matrix decompositions and everything built on them: LU, QR (Householder), Cholesky, symmetric eigenproblem (Jacobi),
// general eigenvalues (balancing + Householder Hessenberg + shifted QR), SVD (one-sided Jacobi), least squares, pseudo-inverse,
// rank/condition number, null/column/row spaces, matrix functions (expm, sqrtm, logm, sign), polar decomposition.
//
// Conventions
//  * See linalg.hpp for the error conventions: shape errors give empty results, non-finite input or numerical failure gives
//    NaN results of the natural shape.
//  * QR uses the LAPACK sign convention (R's diagonal has the opposite sign of the pivot column entry), so results agree with
//    numpy.linalg.qr. LU returns (L, U, P) with A = P L U like scipy.linalg.lu.
//  * Eigenvectors and singular vectors are only defined up to sign: each returned vector is scaled so that its first component
//    of (nearly) maximal magnitude is positive, which makes results reproducible.
//  * Eigenvalues are sorted ascending by real part, then imaginary part. Singular values are descending.
#pragma once
#include "linalg.hpp"

namespace scrub::math {

namespace detail::la {

// ---- Householder QR (LAPACK dgeqr2 conventions) ---------------------------------------------------------------------------
inline void qr_factor(Matrix& a, Vec& tau) {
  const i64 m = a.rows, n = a.cols, k = std::min(m, n);
  tau.assign(static_cast<std::size_t>(k), 0.0);
  Vec w(static_cast<std::size_t>(n), 0.0);
  for (i64 j = 0; j < k; ++j) {
    const f64 alpha = a(j, j);
    const f64 xnorm = (m - j - 1 > 0) ? nrm2(a.a.data() + (j + 1) * n + j, m - j - 1, n) : 0.0;
    if (xnorm == 0.0) continue;
    const f64 beta = -std::copysign(std::hypot(alpha, xnorm), alpha);
    const f64 t = (beta - alpha) / beta;
    tau[static_cast<std::size_t>(j)] = t;
    const f64 sc = 1.0 / (alpha - beta);
    for (i64 i = j + 1; i < m; ++i) a(i, j) *= sc;
    a(j, j) = beta;
    if (j + 1 < n) {
      for (i64 c = j + 1; c < n; ++c) w[static_cast<std::size_t>(c)] = a(j, c);
      for (i64 i = j + 1; i < m; ++i) {
        const f64 vi = a(i, j);
        for (i64 c = j + 1; c < n; ++c) w[static_cast<std::size_t>(c)] += vi * a(i, c);
      }
      for (i64 c = j + 1; c < n; ++c) w[static_cast<std::size_t>(c)] *= t, a(j, c) -= w[static_cast<std::size_t>(c)];
      for (i64 i = j + 1; i < m; ++i) {
        const f64 vi = a(i, j);
        for (i64 c = j + 1; c < n; ++c) a(i, c) -= w[static_cast<std::size_t>(c)] * vi;
      }
    }
  }
}
// Q (m x qcols, qcols <= m) from the packed factorisation.
inline Matrix qr_form_q(const Matrix& f, const Vec& tau, i64 qcols) {
  const i64 m = f.rows, k = static_cast<i64>(tau.size());
  Matrix q(m, qcols, 0.0);
  for (i64 i = 0; i < std::min(m, qcols); ++i) q(i, i) = 1.0;
  Vec w(static_cast<std::size_t>(qcols), 0.0);
  for (i64 j = k - 1; j >= 0; --j) {
    const f64 t = tau[static_cast<std::size_t>(j)];
    if (t == 0.0) continue;
    for (i64 c = j; c < qcols; ++c) w[static_cast<std::size_t>(c)] = q(j, c);
    for (i64 i = j + 1; i < m; ++i) {
      const f64 vi = f(i, j);
      for (i64 c = j; c < qcols; ++c) w[static_cast<std::size_t>(c)] += vi * q(i, c);
    }
    for (i64 c = j; c < qcols; ++c) w[static_cast<std::size_t>(c)] *= t, q(j, c) -= w[static_cast<std::size_t>(c)];
    for (i64 i = j + 1; i < m; ++i) {
      const f64 vi = f(i, j);
      for (i64 c = j; c < qcols; ++c) q(i, c) -= w[static_cast<std::size_t>(c)] * vi;
    }
  }
  return q;
}

// ---- Cholesky --------------------------------------------------------------------------------------------------------------
// Lower factor from the lower triangle of a; false when a pivot is not positive.
inline bool chol_lower(const Matrix& a, Matrix& l) {
  const i64 n = a.rows;
  l = Matrix(n, n, 0.0);
  for (i64 j = 0; j < n; ++j) {
    f64 s = a(j, j);
    for (i64 k = 0; k < j; ++k) s -= l(j, k) * l(j, k);
    if (!(s > 0.0) || !is_finite(s)) return false;
    const f64 d = std::sqrt(s);
    l(j, j) = d;
    for (i64 i = j + 1; i < n; ++i) {
      f64 t = a(i, j);
      for (i64 k = 0; k < j; ++k) t -= l(i, k) * l(j, k);
      l(i, j) = t / d;
    }
  }
  return true;
}
// Solve L L^T x = b in place (b is n x nr).
inline void chol_solve(const Matrix& l, Matrix& b) {
  const i64 n = l.rows, nr = b.cols;
  for (i64 i = 0; i < n; ++i) {
    for (i64 k = 0; k < i; ++k)
      for (i64 j = 0; j < nr; ++j) b(i, j) -= l(i, k) * b(k, j);
    for (i64 j = 0; j < nr; ++j) b(i, j) /= l(i, i);
  }
  for (i64 i = n - 1; i >= 0; --i) {
    for (i64 k = i + 1; k < n; ++k)
      for (i64 j = 0; j < nr; ++j) b(i, j) -= l(k, i) * b(k, j);
    for (i64 j = 0; j < nr; ++j) b(i, j) /= l(i, i);
  }
}

// ---- orthonormal helpers ---------------------------------------------------------------------------------------------------
// Make columns have..c-1 of q (m x c, c <= m) complete an orthonormal set with the first `have` columns.
inline void complete_columns(Matrix& q, i64 have) {
  const i64 m = q.rows, c = q.cols;
  Vec v(static_cast<std::size_t>(m));
  for (i64 col = have; col < c; ++col) {
    i64 best = 0;
    f64 bv = -1.0;
    for (i64 i = 0; i < m; ++i) {
      f64 s = 1.0;
      for (i64 k = 0; k < col; ++k) s -= q(i, k) * q(i, k);
      if (s > bv) bv = s, best = i;
    }
    std::fill(v.begin(), v.end(), 0.0);
    v[static_cast<std::size_t>(best)] = 1.0;
    for (int pass = 0; pass < 2; ++pass)
      for (i64 k = 0; k < col; ++k) {
        f64 d = 0.0;
        for (i64 i = 0; i < m; ++i) d += q(i, k) * v[static_cast<std::size_t>(i)];
        for (i64 i = 0; i < m; ++i) v[static_cast<std::size_t>(i)] -= d * q(i, k);
      }
    f64 nv = nrm2(v.data(), m);
    if (!(nv > 0.0)) {
      std::fill(v.begin(), v.end(), 0.0);
      v[static_cast<std::size_t>(best)] = 1.0;
      nv = 1.0;
    }
    for (i64 i = 0; i < m; ++i) q(i, col) = v[static_cast<std::size_t>(i)] / nv;
  }
}
// Flip columns so the first component of nearly maximal magnitude is positive; `partner` columns flip with them.
inline void normalize_signs(Matrix& v, Matrix* partner, i64 ncols) {
  for (i64 j = 0; j < ncols; ++j) {
    f64 mx = 0.0;
    for (i64 i = 0; i < v.rows; ++i) mx = std::max(mx, std::fabs(v(i, j)));
    for (i64 i = 0; i < v.rows; ++i) {
      if (std::fabs(v(i, j)) >= mx * (1.0 - 1e-8)) {
        if (v(i, j) < 0.0) {
          for (i64 r = 0; r < v.rows; ++r) v(r, j) = -v(r, j);
          if (partner)
            for (i64 r = 0; r < partner->rows; ++r) (*partner)(r, j) = -(*partner)(r, j);
        }
        break;
      }
    }
  }
}

// ---- symmetric eigenproblem: cyclic Jacobi ---------------------------------------------------------------------------------
// a symmetric (destroyed); eigenvalues end up on the diagonal. v (optional) receives eigenvectors as columns.
inline bool jacobi_eigh(Matrix& a, Matrix* v) {
  const i64 n = a.rows;
  if (v) *v = Matrix::identity(n);
  const f64 fro = nrm2(a.a.data(), n * n);
  if (fro == 0.0) return true;
  const f64 thr = 1e-2 * kEps * fro / static_cast<f64>(n);
  for (int sweep = 0; sweep < 100; ++sweep) {
    bool rotated = false;
    for (i64 p = 0; p < n - 1; ++p)
      for (i64 q = p + 1; q < n; ++q) {
        const f64 apq = a(p, q);
        if (std::fabs(apq) <= thr) continue;
        const f64 app = a(p, p), aqq = a(q, q);
        const f64 theta = (aqq - app) / (2.0 * apq);
        f64 t;
        if (std::fabs(theta) > 1e150) t = 0.5 / theta;
        else t = std::copysign(1.0, theta) / (std::fabs(theta) + std::sqrt(theta * theta + 1.0));
        const f64 c = 1.0 / std::sqrt(t * t + 1.0), s = t * c, tau = s / (1.0 + c);
        a(p, p) = app - t * apq;
        a(q, q) = aqq + t * apq;
        a(p, q) = a(q, p) = 0.0;
        for (i64 r = 0; r < n; ++r) {
          if (r == p || r == q) continue;
          const f64 arp = a(r, p), arq = a(r, q);
          a(r, p) = arp - s * (arq + tau * arp);
          a(r, q) = arq + s * (arp - tau * arq);
          a(p, r) = a(r, p);
          a(q, r) = a(r, q);
        }
        if (v)
          for (i64 r = 0; r < n; ++r) {
            const f64 vp = (*v)(r, p), vq = (*v)(r, q);
            (*v)(r, p) = vp - s * (vq + tau * vp);
            (*v)(r, q) = vq + s * (vp - tau * vq);
          }
        rotated = true;
      }
    if (!rotated) return true;
  }
  return false;
}
inline bool nearly_symmetric(const Matrix& m, f64 tol) {
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = i + 1; j < m.cols; ++j) {
      const f64 x = m(i, j), y = m(j, i);
      if (!(std::fabs(x - y) <= tol * (1.0 + std::max(std::fabs(x), std::fabs(y))))) return false;
    }
  return true;
}
inline Matrix symmetrized(const Matrix& m) {
  Matrix s = m;
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = i + 1; j < m.cols; ++j) s(i, j) = s(j, i) = 0.5 * (m(i, j) + m(j, i));
  return s;
}
// Eigen decomposition of a symmetric finite matrix: ascending values, vectors as columns (sign-normalised).
inline bool eigh(const Matrix& m, Vec& vals, Matrix* vecs) {
  Matrix a = symmetrized(m);
  const i64 n = a.rows;
  Matrix v;
  if (!jacobi_eigh(a, vecs ? &v : nullptr)) return false;
  std::vector<i64> idx(static_cast<std::size_t>(n));
  std::iota(idx.begin(), idx.end(), i64{0});
  std::stable_sort(idx.begin(), idx.end(), [&](i64 x, i64 y) { return a(x, x) < a(y, y); });
  vals.resize(static_cast<std::size_t>(n));
  for (i64 k = 0; k < n; ++k) vals[static_cast<std::size_t>(k)] = a(idx[static_cast<std::size_t>(k)], idx[static_cast<std::size_t>(k)]);
  if (vecs) {
    Matrix o(n, n, 0.0);
    for (i64 k = 0; k < n; ++k)
      for (i64 r = 0; r < n; ++r) o(r, k) = v(r, idx[static_cast<std::size_t>(k)]);
    normalize_signs(o, nullptr, n);
    *vecs = std::move(o);
  }
  return true;
}

// ---- general eigenvalues -----------------------------------------------------------------------------------------------------
inline void balance(Matrix& a) {
  const i64 n = a.rows;
  bool done = false;
  while (!done) {
    done = true;
    for (i64 i = 0; i < n; ++i) {
      f64 r = 0.0, c = 0.0;
      for (i64 j = 0; j < n; ++j)
        if (j != i) c += std::fabs(a(j, i)), r += std::fabs(a(i, j));
      if (c != 0.0 && r != 0.0) {
        f64 g = r / 2.0, f = 1.0;
        const f64 s = c + r;
        while (c < g) f *= 2.0, c *= 4.0;
        g = r * 2.0;
        while (c > g) f /= 2.0, c /= 4.0;
        if ((c + r) / f < 0.95 * s) {
          done = false;
          const f64 gi = 1.0 / f;
          for (i64 j = 0; j < n; ++j) a(i, j) *= gi;
          for (i64 j = 0; j < n; ++j) a(j, i) *= f;
        }
      }
    }
  }
}
// Householder reduction to upper Hessenberg form (similarity), zeros below the sub-diagonal.
inline void hessenberg_reduce(Matrix& a) {
  const i64 n = a.rows;
  Vec v(static_cast<std::size_t>(n));
  for (i64 k = 0; k + 2 < n; ++k) {
    const f64 alpha = a(k + 1, k);
    const f64 xnorm = nrm2(a.a.data() + (k + 2) * n + k, n - k - 2, n);
    if (xnorm == 0.0) continue;
    const f64 beta = -std::copysign(std::hypot(alpha, xnorm), alpha);
    const f64 tau = (beta - alpha) / beta, sc = 1.0 / (alpha - beta);
    const i64 len = n - k - 1;
    v[0] = 1.0;
    for (i64 i = 1; i < len; ++i) v[static_cast<std::size_t>(i)] = a(k + 1 + i, k) * sc;
    for (i64 c = k + 1; c < n; ++c) {
      f64 w = 0.0;
      for (i64 i = 0; i < len; ++i) w += v[static_cast<std::size_t>(i)] * a(k + 1 + i, c);
      w *= tau;
      for (i64 i = 0; i < len; ++i) a(k + 1 + i, c) -= w * v[static_cast<std::size_t>(i)];
    }
    for (i64 r = 0; r < n; ++r) {
      f64 w = 0.0;
      for (i64 i = 0; i < len; ++i) w += a(r, k + 1 + i) * v[static_cast<std::size_t>(i)];
      w *= tau;
      for (i64 i = 0; i < len; ++i) a(r, k + 1 + i) -= w * v[static_cast<std::size_t>(i)];
    }
    a(k + 1, k) = beta;
    for (i64 i = k + 2; i < n; ++i) a(i, k) = 0.0;
  }
}
// Eigenvalues of an upper Hessenberg matrix by the double-shift QR algorithm (EISPACK hqr). h is destroyed.
inline bool hqr(Matrix& h, Vec& wr, Vec& wi) {
  const i64 n = h.rows;
  auto A = [&](i64 i, i64 j) -> f64& { return h.a[static_cast<std::size_t>((i - 1) * n + (j - 1))]; };
  wr.assign(static_cast<std::size_t>(n), 0.0);
  wi.assign(static_cast<std::size_t>(n), 0.0);
  f64 anorm = 0.0;
  for (i64 i = 1; i <= n; ++i)
    for (i64 j = std::max<i64>(i - 1, 1); j <= n; ++j) anorm += std::fabs(A(i, j));
  i64 nn = n;
  f64 t = 0.0, p = 0.0, q = 0.0, r = 0.0, s, x, y, z, w, u, v;
  while (nn >= 1) {
    int its = 0;
    i64 l;
    do {
      for (l = nn; l >= 2; --l) {
        s = std::fabs(A(l - 1, l - 1)) + std::fabs(A(l, l));
        if (s == 0.0) s = anorm;
        if (std::fabs(A(l, l - 1)) + s == s) {
          A(l, l - 1) = 0.0;
          break;
        }
      }
      x = A(nn, nn);
      if (l == nn) {
        wr[static_cast<std::size_t>(nn - 1)] = x + t;
        wi[static_cast<std::size_t>(nn - 1)] = 0.0;
        --nn;
      } else {
        y = A(nn - 1, nn - 1);
        w = A(nn, nn - 1) * A(nn - 1, nn);
        if (l == nn - 1) {
          p = 0.5 * (y - x);
          q = p * p + w;
          z = std::sqrt(std::fabs(q));
          x += t;
          if (q >= 0.0) {
            z = p + std::copysign(z, p);
            wr[static_cast<std::size_t>(nn - 2)] = wr[static_cast<std::size_t>(nn - 1)] = x + z;
            if (z != 0.0) wr[static_cast<std::size_t>(nn - 1)] = x - w / z;
            wi[static_cast<std::size_t>(nn - 2)] = wi[static_cast<std::size_t>(nn - 1)] = 0.0;
          } else {
            wr[static_cast<std::size_t>(nn - 2)] = wr[static_cast<std::size_t>(nn - 1)] = x + p;
            wi[static_cast<std::size_t>(nn - 2)] = -z;
            wi[static_cast<std::size_t>(nn - 1)] = z;
          }
          nn -= 2;
        } else {
          if (its >= 60) return false;
          if (its == 10 || its == 20) {
            t += x;
            for (i64 i = 1; i <= nn; ++i) A(i, i) -= x;
            s = std::fabs(A(nn, nn - 1)) + std::fabs(A(nn - 1, nn - 2));
            y = x = 0.75 * s;
            w = -0.4375 * s * s;
          }
          ++its;
          i64 m;
          for (m = nn - 2; m >= l; --m) {
            z = A(m, m);
            r = x - z;
            s = y - z;
            p = (r * s - w) / A(m + 1, m) + A(m, m + 1);
            q = A(m + 1, m + 1) - z - r - s;
            r = A(m + 2, m + 1);
            s = std::fabs(p) + std::fabs(q) + std::fabs(r);
            if (s != 0.0) p /= s, q /= s, r /= s;
            if (m == l) break;
            u = std::fabs(A(m, m - 1)) * (std::fabs(q) + std::fabs(r));
            v = std::fabs(p) * (std::fabs(A(m - 1, m - 1)) + std::fabs(z) + std::fabs(A(m + 1, m + 1)));
            if (u + v == v) break;
          }
          for (i64 i = m + 2; i <= nn; ++i) {
            A(i, i - 2) = 0.0;
            if (i != m + 2) A(i, i - 3) = 0.0;
          }
          for (i64 k = m; k <= nn - 1; ++k) {
            if (k != m) {
              p = A(k, k - 1);
              q = A(k + 1, k - 1);
              r = 0.0;
              if (k != nn - 1) r = A(k + 2, k - 1);
              if ((x = std::fabs(p) + std::fabs(q) + std::fabs(r)) != 0.0) p /= x, q /= x, r /= x;
            }
            if ((s = std::copysign(std::sqrt(p * p + q * q + r * r), p)) != 0.0) {
              if (k == m) {
                if (l != m) A(k, k - 1) = -A(k, k - 1);
              } else {
                A(k, k - 1) = -s * x;
              }
              p += s;
              x = p / s;
              y = q / s;
              z = r / s;
              q /= p;
              r /= p;
              for (i64 j = k; j <= nn; ++j) {
                p = A(k, j) + q * A(k + 1, j);
                if (k != nn - 1) {
                  p += r * A(k + 2, j);
                  A(k + 2, j) -= p * z;
                }
                A(k + 1, j) -= p * y;
                A(k, j) -= p * x;
              }
              const i64 mmin = nn < k + 3 ? nn : k + 3;
              for (i64 i = l; i <= mmin; ++i) {
                p = x * A(i, k) + y * A(i, k + 1);
                if (k != nn - 1) {
                  p += z * A(i, k + 2);
                  A(i, k + 2) -= p * r;
                }
                A(i, k + 1) -= p * q;
                A(i, k) -= p;
              }
            }
          }
        }
      }
    } while (l < nn - 1);
  }
  return true;
}

// ---- SVD: one-sided Jacobi (Hestenes) ----------------------------------------------------------------------------------------
struct SvdThin {
  Matrix u;  // m x k, orthonormal columns
  Vec s;     // k, descending
  Matrix v;  // n x k, orthonormal columns
};
// Thin SVD of a finite tall matrix (rows >= cols); signs are not normalised here.
inline SvdThin svd_tall(const Matrix& a, bool vecs) {  // requires rows >= cols
  const i64 m = a.rows, n = a.cols;
  SvdThin r;
  r.s.assign(static_cast<std::size_t>(n), 0.0);
  const f64 amax = max_abs(a);
  if (amax == 0.0) {
    if (vecs) {
      r.u = Matrix(m, n, 0.0);
      complete_columns(r.u, 0);
      r.v = Matrix::identity(n);
    }
    return r;
  }
  int e = 0;
  std::frexp(amax, &e);
  const f64 scale = std::ldexp(1.0, -e);
  Matrix wt(n, m, 0.0);  // row j = column j of the scaled matrix
  for (i64 i = 0; i < m; ++i)
    for (i64 j = 0; j < n; ++j) wt(j, i) = a(i, j) * scale;
  Matrix vt = vecs ? Matrix::identity(n) : Matrix{};
  const f64 noise = 2.0 * kEps * nrm2(wt.a.data(), n * m);
  for (int sweep = 0; sweep < 60; ++sweep) {
    bool rotated = false;
    for (i64 p = 0; p < n - 1; ++p)
      for (i64 q = p + 1; q < n; ++q) {
        f64 alpha = 0.0, beta = 0.0, gamma = 0.0;
        const f64* wp = &wt.a[static_cast<std::size_t>(p * m)];
        const f64* wq = &wt.a[static_cast<std::size_t>(q * m)];
        for (i64 i = 0; i < m; ++i) alpha += wp[i] * wp[i], beta += wq[i] * wq[i], gamma += wp[i] * wq[i];
        const f64 sa = std::sqrt(alpha), sb = std::sqrt(beta);
        if (gamma == 0.0 || sa <= noise || sb <= noise) continue;
        if (std::fabs(gamma) <= kEps * sa * sb) continue;
        const f64 zeta = (beta - alpha) / (2.0 * gamma);
        f64 t;
        if (std::fabs(zeta) > 1e150) t = 0.5 / zeta;
        else t = std::copysign(1.0, zeta) / (std::fabs(zeta) + std::sqrt(1.0 + zeta * zeta));
        const f64 c = 1.0 / std::sqrt(1.0 + t * t), s = c * t;
        f64* mp = &wt.a[static_cast<std::size_t>(p * m)];
        f64* mq = &wt.a[static_cast<std::size_t>(q * m)];
        for (i64 i = 0; i < m; ++i) {
          const f64 x = mp[i], y = mq[i];
          mp[i] = c * x - s * y;
          mq[i] = s * x + c * y;
        }
        if (vecs)
          for (i64 i = 0; i < n; ++i) {
            const f64 x = vt(p, i), y = vt(q, i);
            vt(p, i) = c * x - s * y;
            vt(q, i) = s * x + c * y;
          }
        rotated = true;
      }
    if (!rotated) break;
  }
  Vec sig(static_cast<std::size_t>(n));
  for (i64 j = 0; j < n; ++j) sig[static_cast<std::size_t>(j)] = nrm2(&wt.a[static_cast<std::size_t>(j * m)], m);
  std::vector<i64> idx(static_cast<std::size_t>(n));
  std::iota(idx.begin(), idx.end(), i64{0});
  std::stable_sort(idx.begin(), idx.end(), [&](i64 x, i64 y) { return sig[static_cast<std::size_t>(x)] > sig[static_cast<std::size_t>(y)]; });
  for (i64 k = 0; k < n; ++k) r.s[static_cast<std::size_t>(k)] = std::ldexp(sig[static_cast<std::size_t>(idx[static_cast<std::size_t>(k)])], e);
  if (!vecs) return r;
  r.u = Matrix(m, n, 0.0);
  r.v = Matrix(n, n, 0.0);
  i64 good = 0;
  for (i64 k = 0; k < n; ++k) {
    const i64 j = idx[static_cast<std::size_t>(k)];
    const f64 sj = sig[static_cast<std::size_t>(j)];
    for (i64 i = 0; i < n; ++i) r.v(i, k) = vt(j, i);
    if (sj > noise && good == k) {
      for (i64 i = 0; i < m; ++i) r.u(i, k) = wt(j, i) / sj;
      ++good;
    }
  }
  complete_columns(r.u, good);
  return r;
}
// Thin SVD of a finite matrix, k = min(m, n). vecs = false computes the singular values only.
inline SvdThin svd_thin(const Matrix& a, bool vecs) {
  if (a.rows < a.cols) {
    SvdThin t = svd_tall(transposed(a), vecs);
    std::swap(t.u, t.v);
    if (vecs) normalize_signs(t.v, &t.u, a.rows);
    return t;
  }
  SvdThin t = svd_tall(a, vecs);
  if (vecs) normalize_signs(t.v, &t.u, a.cols);
  return t;
}
// Extend an m x k matrix with orthonormal columns to a full m x m orthogonal matrix.
inline Matrix widen(const Matrix& thin, i64 target) {
  Matrix q(thin.rows, target, 0.0);
  for (i64 i = 0; i < thin.rows; ++i)
    for (i64 j = 0; j < thin.cols; ++j) q(i, j) = thin(i, j);
  complete_columns(q, thin.cols);
  return q;
}
inline f64 default_rcond(const Matrix& a) { return kEps * static_cast<f64>(std::max(a.rows, a.cols)); }
inline i64 rank_from(const Vec& s, f64 cut) {
  i64 r = 0;
  for (f64 x : s) r += x > cut;
  return r;
}
// Minimum norm least squares solution of A X = B through the SVD; cutoff = rcond * s_max.
inline Matrix lstsq_core(const Matrix& a, const Matrix& b, f64 rcond) {
  const SvdThin d = svd_thin(a, true);
  const i64 k = static_cast<i64>(d.s.size());
  const f64 cut = rcond * (d.s.empty() ? 0.0 : d.s[0]);
  Matrix x(a.cols, b.cols, 0.0);
  for (i64 j = 0; j < k; ++j) {
    const f64 sj = d.s[static_cast<std::size_t>(j)];
    if (!(sj > cut)) continue;
    for (i64 c = 0; c < b.cols; ++c) {
      f64 coef = 0.0;
      for (i64 i = 0; i < a.rows; ++i) coef += d.u(i, j) * b(i, c);
      coef /= sj;
      for (i64 i = 0; i < a.cols; ++i) x(i, c) += coef * d.v(i, j);
    }
  }
  return x;
}
// Newton / Denman-Beavers helpers for matrix functions
inline Matrix mscale(const Matrix& a, f64 s) {
  Matrix r = a;
  for (f64& v : r.a) v *= s;
  return r;
}
inline Matrix madd(const Matrix& a, const Matrix& b) {
  Matrix r = a;
  for (std::size_t i = 0; i < r.a.size(); ++i) r.a[i] += b.a[i];
  return r;
}
inline Matrix msub(const Matrix& a, const Matrix& b) {
  Matrix r = a;
  for (std::size_t i = 0; i < r.a.size(); ++i) r.a[i] -= b.a[i];
  return r;
}
// Principal square root by the Denman-Beavers iteration; false if A has an eigenvalue on the closed negative real axis.
inline bool sqrtm_db(const Matrix& a, Matrix& out) {
  const i64 n = a.rows;
  Matrix y = a, z = Matrix::identity(n);
  bool converged = false;
  for (int it = 0; it < 100; ++it) {
    Matrix yi, zi;
    if (!invert(y, yi) || !invert(z, zi)) return false;
    Matrix yn = mscale(madd(y, zi), 0.5), zn = mscale(madd(z, yi), 0.5);
    const f64 diff = norm1(msub(yn, y));
    y = std::move(yn);
    z = std::move(zn);
    if (!finite(y)) return false;
    if (diff <= 1e-13 * norm1(y)) {
      converged = true;
      break;
    }
  }
  if (!converged) return false;
  const Matrix res = msub(matmul(y, y), a);
  if (!(norm1(res) <= 1e-8 * std::max(norm1(a), 1e-300))) return false;
  out = std::move(y);
  return true;
}
inline Matrix expm_core(const Matrix& a) {
  const i64 n = a.rows;
  const f64 nrm = norm1(a);
  if (!is_finite(nrm)) return Matrix::nan_matrix(n, n);
  if (nrm == 0.0) return Matrix::identity(n);
  static constexpr f64 b[14] = {64764752532480000.0, 32382376266240000.0, 7771770303897600.0, 1187353796428800.0, 129060195264000.0, 10559470521600.0, 670442572800.0,
                                33522128640.0,       1323241920.0,        40840800.0,        960960.0,           16380.0,          182.0,           1.0};
  const f64 theta13 = 5.371920351148152;
  int s = 0;
  if (nrm > theta13) s = std::max(0, static_cast<int>(std::ceil(std::log2(nrm / theta13))));
  const Matrix as = mscale(a, std::ldexp(1.0, -s));
  const Matrix a2 = matmul(as, as), a4 = matmul(a2, a2), a6 = matmul(a4, a2), id = Matrix::identity(n);
  auto comb = [&](f64 c6, f64 c4, f64 c2, f64 c0) {
    Matrix r = mscale(a6, c6);
    r = madd(r, mscale(a4, c4));
    r = madd(r, mscale(a2, c2));
    return madd(r, mscale(id, c0));
  };
  Matrix t1 = madd(madd(mscale(a6, b[13]), mscale(a4, b[11])), mscale(a2, b[9]));
  Matrix u = matmul(as, madd(matmul(a6, t1), comb(b[7], b[5], b[3], b[1])));
  Matrix t2 = madd(madd(mscale(a6, b[12]), mscale(a4, b[10])), mscale(a2, b[8]));
  Matrix v = madd(matmul(a6, t2), comb(b[6], b[4], b[2], b[0]));
  Matrix r;
  if (!solve(msub(v, u), madd(v, u), r)) return Matrix::nan_matrix(n, n);
  for (int i = 0; i < s; ++i) r = matmul(r, r);
  return r;
}
inline bool is_psd_values(const Vec& w, f64 tol_scale) {
  f64 mx = 0.0;
  for (f64 x : w) mx = std::max(mx, std::fabs(x));
  for (f64 x : w)
    if (x < -tol_scale * mx) return false;
  return true;
}

}  // namespace detail::la

// ===============================================================================================================
// LU, QR, Cholesky
// ===============================================================================================================

// A = P L U with partial pivoting (scipy.linalg.lu). For an m x n matrix: L is m x k, U is k x n, P is m x m, k = min(m, n).
inline std::tuple<Matrix, Matrix, Matrix> lu(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return {Matrix{}, Matrix{}, Matrix{}};
  const i64 m = a.rows, n = a.cols, k = std::min(m, n);
  if (!finite(a)) return {nanm(m, k), nanm(k, n), nanm(m, m)};
  const Lu f = lu_factor(a);
  Matrix l(m, k, 0.0), u(k, n, 0.0), p(m, m, 0.0);
  for (i64 i = 0; i < m; ++i)
    for (i64 j = 0; j < k; ++j) l(i, j) = i == j ? 1.0 : (i > j ? f.a(i, j) : 0.0);
  for (i64 i = 0; i < k; ++i)
    for (i64 j = i; j < n; ++j) u(i, j) = f.a(i, j);
  for (i64 i = 0; i < m; ++i) p(f.perm[static_cast<std::size_t>(i)], i) = 1.0;
  return {l, u, p};
}
// Reduced Householder QR: Q is m x k with orthonormal columns, R is k x n upper triangular, k = min(m, n); A = Q R.
inline std::tuple<Matrix, Matrix> qr(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return {Matrix{}, Matrix{}};
  const i64 m = a.rows, n = a.cols, k = std::min(m, n);
  if (!finite(a)) return {nanm(m, k), nanm(k, n)};
  Matrix f = a;
  Vec tau;
  qr_factor(f, tau);
  Matrix r(k, n, 0.0);
  for (i64 i = 0; i < k; ++i)
    for (i64 j = i; j < n; ++j) r(i, j) = f(i, j);
  return {qr_form_q(f, tau, k), r};
}
// Complete QR: Q is m x m orthogonal, R is m x n.
inline std::tuple<Matrix, Matrix> qr_full(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return {Matrix{}, Matrix{}};
  const i64 m = a.rows, n = a.cols;
  if (!finite(a)) return {nanm(m, m), nanm(m, n)};
  Matrix f = a;
  Vec tau;
  qr_factor(f, tau);
  Matrix r(m, n, 0.0);
  for (i64 i = 0; i < std::min(m, n); ++i)
    for (i64 j = i; j < n; ++j) r(i, j) = f(i, j);
  return {qr_form_q(f, tau, m), r};
}
// Lower triangular L with A = L L^T. Only the lower triangle of a is read. All-NaN when A is not positive definite.
inline Matrix cholesky(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || !square(a)) return Matrix{};
  if (!finite(a)) return nanm(a.rows, a.cols);
  Matrix l;
  return chol_lower(a, l) ? l : nanm(a.rows, a.cols);
}
// Solve A x = b for symmetric positive definite A.
inline Vec cholesky_solve(const Matrix& a, Span b) {
  using namespace detail::la;
  if (!valid(a) || !square(a) || static_cast<i64>(b.size()) != a.rows) return {};
  if (!finite(a) || !finite(b)) return nanv(b.size());
  Matrix l;
  if (!chol_lower(a, l)) return nanv(b.size());
  Matrix rhs(a.rows, 1, 0.0);
  for (i64 i = 0; i < a.rows; ++i) rhs(i, 0) = b[static_cast<std::size_t>(i)];
  chol_solve(l, rhs);
  return rhs.a;
}
inline bool mat_is_positive_definite(const Matrix& a, f64 tol) {
  using namespace detail::la;
  if (!valid(a) || !square(a) || !finite(a) || !(tol >= 0.0) || !nearly_symmetric(a, tol)) return false;
  Matrix l;
  return chol_lower(symmetrized(a), l);
}

// ===============================================================================================================
// Eigenvalues and eigenvectors
// ===============================================================================================================

// All eigenvalues (real parts, imaginary parts) of a square matrix, sorted by real part then imaginary part. Complex
// eigenvalues come in conjugate pairs (negative imaginary part first). Empty vectors for invalid input or failure to converge.
inline std::pair<Vec, Vec> eigenvalues(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || !square(a) || !finite(a)) return {};
  const i64 n = a.rows;
  Vec wr, wi;
  if (n == 1) {
    wr = {a(0, 0)};
    wi = {0.0};
    return {wr, wi};
  }
  Matrix h = a;
  balance(h);
  hessenberg_reduce(h);
  if (!hqr(h, wr, wi)) return {};
  std::vector<std::size_t> idx(wr.size());
  std::iota(idx.begin(), idx.end(), std::size_t{0});
  std::stable_sort(idx.begin(), idx.end(), [&](std::size_t x, std::size_t y) { return wr[x] < wr[y] || (wr[x] == wr[y] && wi[x] < wi[y]); });
  Vec sr(wr.size()), si(wr.size());
  for (std::size_t k = 0; k < idx.size(); ++k) sr[k] = wr[idx[k]], si[k] = wi[idx[k]];
  return {sr, si};
}
// (real parts, imaginary parts) of the eigenvalues of a general square matrix
inline std::tuple<Vec, Vec> eigen(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || !square(a)) return {Vec{}, Vec{}};
  if (!finite(a)) return {nanv(static_cast<std::size_t>(a.rows)), nanv(static_cast<std::size_t>(a.rows))};
  auto [re, im] = eigenvalues(a);
  if (re.empty()) return {nanv(static_cast<std::size_t>(a.rows)), nanv(static_cast<std::size_t>(a.rows))};
  return {re, im};
}
// real parts of the eigenvalues (the eigenvalues themselves when all are real)
inline Vec eigenvalues_real(const Matrix& a) { return std::get<0>(eigen(a)); }
// max |lambda|
inline f64 spectral_radius(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || !square(a) || !finite(a)) return NaN;
  auto [re, im] = eigenvalues(a);
  if (re.empty()) return NaN;
  f64 r = 0.0;
  for (std::size_t i = 0; i < re.size(); ++i) r = std::max(r, std::hypot(re[i], im[i]));
  return r;
}
// Eigen decomposition of a symmetric matrix (relative symmetry tolerance 1e-10): ascending eigenvalues and orthonormal
// eigenvectors as columns, each sign-normalised. NaN results for non-symmetric or non-finite input.
inline std::tuple<Vec, Matrix> eig_sym(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || !square(a)) return {Vec{}, Matrix{}};
  const std::size_t n = static_cast<std::size_t>(a.rows);
  if (!finite(a) || !nearly_symmetric(a, 1e-10)) return {nanv(n), nanm(a.rows, a.cols)};
  Vec w;
  Matrix v;
  if (!eigh(a, w, &v)) return {nanv(n), nanm(a.rows, a.cols)};
  return {w, v};
}
inline Vec eigenvalues_sym(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || !square(a)) return {};
  if (!finite(a) || !nearly_symmetric(a, 1e-10)) return nanv(static_cast<std::size_t>(a.rows));
  Vec w;
  if (!eigh(a, w, nullptr)) return nanv(static_cast<std::size_t>(a.rows));
  return w;
}
// Hessenberg form H = Q^T A Q (zeros below the first sub-diagonal)
inline Matrix hessenberg(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || !square(a)) return Matrix{};
  if (!finite(a)) return nanm(a.rows, a.cols);
  Matrix h = a;
  hessenberg_reduce(h);
  return h;
}

// ===============================================================================================================
// SVD and what follows from it
// ===============================================================================================================

// Thin SVD A = U diag(s) V^T: U is m x k, s has k = min(m, n) values in descending order, vt is k x n.
inline std::tuple<Matrix, Vec, Matrix> svd(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return {Matrix{}, Vec{}, Matrix{}};
  const i64 k = std::min(a.rows, a.cols);
  if (!finite(a)) return {nanm(a.rows, k), nanv(static_cast<std::size_t>(k)), nanm(k, a.cols)};
  SvdThin d = svd_thin(a, true);
  return {d.u, d.s, transposed(d.v)};
}
// Full SVD: U is m x m, vt is n x n (columns beyond the rank complete the orthonormal bases).
inline std::tuple<Matrix, Vec, Matrix> svd_full(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return {Matrix{}, Vec{}, Matrix{}};
  const i64 k = std::min(a.rows, a.cols);
  if (!finite(a)) return {nanm(a.rows, a.rows), nanv(static_cast<std::size_t>(k)), nanm(a.cols, a.cols)};
  SvdThin d = svd_thin(a, true);
  Matrix u = widen(d.u, a.rows), v = widen(d.v, a.cols);
  normalize_signs(v, nullptr, a.cols);
  return {u, d.s, transposed(v)};
}
inline Vec singular_values(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return {};
  if (!finite(a)) return nanv(static_cast<std::size_t>(std::min(a.rows, a.cols)));
  return svd_thin(a, false).s;
}
// Rank = number of singular values above max(m, n) * eps * s_max (numpy.linalg.matrix_rank). -1 for non-finite input.
inline i64 mat_rank(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a)) return -1;
  if (a.empty()) return 0;
  if (!finite(a)) return -1;
  const Vec s = svd_thin(a, false).s;
  return rank_from(s, default_rcond(a) * s[0]);
}
// Rank with an absolute singular value threshold
inline i64 mat_rank_tol(const Matrix& a, f64 tol) {
  using namespace detail::la;
  if (!valid(a) || !(tol >= 0.0)) return -1;
  if (a.empty()) return 0;
  if (!finite(a)) return -1;
  return rank_from(svd_thin(a, false).s, tol);
}
// number of columns minus the rank
inline i64 mat_nullity(const Matrix& a) {
  const i64 r = mat_rank(a);
  return r < 0 ? -1 : a.cols - r;
}
// 2-norm condition number s_max / s_min (inf for a rank deficient matrix)
inline f64 mat_cond(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || a.empty() || !finite(a)) return NaN;
  const Vec s = svd_thin(a, false).s;
  return s.back() == 0.0 ? Inf : s.front() / s.back();
}
// 1-norm condition number |A|_1 |A^-1|_1 of a square matrix (inf when singular)
inline f64 mat_cond_1(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || !square(a) || !finite(a)) return NaN;
  Matrix inv;
  if (!invert(a, inv)) return Inf;
  return norm1(a) * norm1(inv);
}
// Matrix norm: "fro" (default), "1", "inf", "2" (largest singular value), "max", "nuc" (sum of singular values)
inline f64 mat_norm(const Matrix& a, std::string_view kind) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return NaN;
  if (ieq(kind, "fro") || ieq(kind, "f") || ieq(kind, "frobenius")) return mat_norm_fro(a);
  if (ieq(kind, "1")) return mat_norm_1(a);
  if (ieq(kind, "inf")) return mat_norm_inf(a);
  if (ieq(kind, "max")) return mat_norm_max(a);
  const bool two = ieq(kind, "2"), nuc = ieq(kind, "nuc") || ieq(kind, "nuclear");
  if (!two && !nuc) return NaN;
  if (!finite(a)) return NaN;
  const Vec s = svd_thin(a, false).s;
  if (two) return s.front();
  f64 t = 0.0;
  for (f64 x : s) t += x;
  return t;
}
// Moore-Penrose pseudo-inverse (singular values below max(m, n) eps s_max are treated as zero); n x m result.
inline Matrix mat_pinv(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return Matrix{};
  if (!finite(a)) return nanm(a.cols, a.rows);
  const SvdThin d = svd_thin(a, true);
  const f64 cut = default_rcond(a) * d.s[0];
  Matrix p(a.cols, a.rows, 0.0);
  for (std::size_t j = 0; j < d.s.size(); ++j) {
    if (!(d.s[j] > cut)) continue;
    const f64 inv = 1.0 / d.s[j];
    for (i64 i = 0; i < a.cols; ++i) {
      const f64 vij = d.v(i, static_cast<i64>(j)) * inv;
      for (i64 c = 0; c < a.rows; ++c) p(i, c) += vij * d.u(c, static_cast<i64>(j));
    }
  }
  return p;
}
// Minimum norm least squares solution of A X = B (numpy.linalg.lstsq); rank deficiency handled by the SVD cutoff.
inline Matrix lstsq_matrix(const Matrix& a, const Matrix& b) {
  using namespace detail::la;
  if (!valid(a) || !valid(b) || a.empty() || b.rows != a.rows || b.cols < 1) return Matrix{};
  if (!finite(a) || !finite(b)) return nanm(a.cols, b.cols);
  return lstsq_core(a, b, default_rcond(a));
}
inline Vec lstsq(const Matrix& a, Span b) {
  using namespace detail::la;
  if (!valid(a) || a.empty() || static_cast<i64>(b.size()) != a.rows) return {};
  if (!finite(a) || !finite(b)) return nanv(static_cast<std::size_t>(a.cols));
  Matrix rhs(a.rows, 1, 0.0);
  for (i64 i = 0; i < a.rows; ++i) rhs(i, 0) = b[static_cast<std::size_t>(i)];
  return lstsq_core(a, rhs, default_rcond(a)).a;
}
// Weighted least squares: minimise sum w_i (a_i x - b_i)^2 for non-negative weights w.
inline Vec lstsq_weighted(const Matrix& a, Span b, Span w) {
  using namespace detail::la;
  if (!valid(a) || a.empty() || static_cast<i64>(b.size()) != a.rows || w.size() != b.size()) return {};
  if (!finite(a) || !finite(b) || !finite(w)) return nanv(static_cast<std::size_t>(a.cols));
  for (f64 x : w)
    if (x < 0.0) return nanv(static_cast<std::size_t>(a.cols));
  Matrix aw = a, rhs(a.rows, 1, 0.0);
  for (i64 i = 0; i < a.rows; ++i) {
    const f64 s = std::sqrt(w[static_cast<std::size_t>(i)]);
    for (i64 j = 0; j < a.cols; ++j) aw(i, j) *= s;
    rhs(i, 0) = b[static_cast<std::size_t>(i)] * s;
  }
  return lstsq_core(aw, rhs, default_rcond(aw)).a;
}
// Orthonormal basis (as columns, n x (n - rank)) of {x : A x = 0}. tol is relative to the largest singular value;
// tol <= 0 selects max(m, n) eps. A full rank matrix gives an n x 0 matrix.
inline Matrix null_space(const Matrix& a, f64 tol) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return Matrix{};
  if (!finite(a)) return nanm(a.cols, a.cols);
  const SvdThin d = svd_thin(a, true);
  Matrix v = widen(d.v, a.cols);
  normalize_signs(v, nullptr, a.cols);
  const f64 cut = (tol > 0.0 ? tol : default_rcond(a)) * d.s[0];
  const i64 r = rank_from(d.s, cut);
  Matrix ns(a.cols, a.cols - r, 0.0);
  for (i64 i = 0; i < a.cols; ++i)
    for (i64 j = r; j < a.cols; ++j) ns(i, j - r) = v(i, j);
  return ns;
}
// Orthonormal basis (m x rank) of the column space; same tol convention as null_space (tol <= 0 selects the default).
inline Matrix column_space(const Matrix& a, f64 tol) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return Matrix{};
  if (!finite(a)) return nanm(a.rows, std::min(a.rows, a.cols));
  const SvdThin d = svd_thin(a, true);
  const i64 r = rank_from(d.s, (tol > 0.0 ? tol : default_rcond(a)) * d.s[0]);
  Matrix cs(a.rows, r, 0.0);
  for (i64 i = 0; i < a.rows; ++i)
    for (i64 j = 0; j < r; ++j) cs(i, j) = d.u(i, j);
  return cs;
}
// Orthonormal basis (n x rank) of the row space
inline Matrix row_space(const Matrix& a, f64 tol) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return Matrix{};
  if (!finite(a)) return nanm(a.cols, std::min(a.rows, a.cols));
  const SvdThin d = svd_thin(a, true);
  const i64 r = rank_from(d.s, (tol > 0.0 ? tol : default_rcond(a)) * d.s[0]);
  Matrix rs(a.cols, r, 0.0);
  for (i64 i = 0; i < a.cols; ++i)
    for (i64 j = 0; j < r; ++j) rs(i, j) = d.v(i, j);
  return rs;
}
// Right polar decomposition A = U P with U having orthonormal columns (m x n) and P = (A^T A)^(1/2) symmetric PSD.
inline std::tuple<Matrix, Matrix> polar(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return {Matrix{}, Matrix{}};
  if (!finite(a)) return {nanm(a.rows, a.cols), nanm(a.cols, a.cols)};
  const SvdThin d = svd_thin(a, true);
  const i64 k = static_cast<i64>(d.s.size());
  Matrix u(a.rows, a.cols, 0.0), p(a.cols, a.cols, 0.0);
  for (i64 i = 0; i < a.rows; ++i)
    for (i64 j = 0; j < a.cols; ++j) {
      f64 s = 0.0;
      for (i64 t = 0; t < k; ++t) s += d.u(i, t) * d.v(j, t);
      u(i, j) = s;
    }
  for (i64 i = 0; i < a.cols; ++i)
    for (i64 j = 0; j < a.cols; ++j) {
      f64 s = 0.0;
      for (i64 t = 0; t < k; ++t) s += d.v(i, t) * d.s[static_cast<std::size_t>(t)] * d.v(j, t);
      p(i, j) = s;
    }
  return {u, p};
}
// Orthonormal basis of the column space by Gram-Schmidt with re-orthogonalisation; columns that are dependent on earlier
// ones (residual <= tol * original norm) are dropped. Q^T Q = I and span(Q) = span(A).
inline Matrix mat_orthonormalize(const Matrix& a, f64 tol) {
  using namespace detail::la;
  if (!valid(a) || a.empty() || !(tol >= 0.0)) return Matrix{};
  if (!finite(a)) return nanm(a.rows, a.cols);
  std::vector<Vec> q;
  for (i64 j = 0; j < a.cols; ++j) {
    Vec v(static_cast<std::size_t>(a.rows));
    for (i64 i = 0; i < a.rows; ++i) v[static_cast<std::size_t>(i)] = a(i, j);
    const f64 n0 = nrm2(v);
    if (!(n0 > 0.0)) continue;
    for (int pass = 0; pass < 2; ++pass)
      for (const Vec& u : q) {
        f64 d = 0.0;
        for (std::size_t i = 0; i < v.size(); ++i) d += u[i] * v[i];
        for (std::size_t i = 0; i < v.size(); ++i) v[i] -= d * u[i];
      }
    const f64 nv = nrm2(v);
    if (!(nv > tol * n0) || nv == 0.0) continue;
    for (f64& x : v) x /= nv;
    q.push_back(std::move(v));
  }
  Matrix r(a.rows, static_cast<i64>(q.size()), 0.0);
  for (std::size_t j = 0; j < q.size(); ++j)
    for (i64 i = 0; i < a.rows; ++i) r(i, static_cast<i64>(j)) = q[j][static_cast<std::size_t>(i)];
  return r;
}

// ===============================================================================================================
// Matrix functions
// ===============================================================================================================

// Matrix exponential, scaling and squaring with the degree 13 Pade approximant (Higham 2005).
inline Matrix mat_expm(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || !square(a)) return Matrix{};
  if (!finite(a)) return nanm(a.rows, a.cols);
  return expm_core(a);
}
// Principal square root. Symmetric PSD input uses the eigendecomposition; otherwise Denman-Beavers iteration (needs no
// eigenvalue on the closed negative real axis). All-NaN when no real principal root exists.
inline Matrix mat_sqrtm(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || !square(a)) return Matrix{};
  const i64 n = a.rows;
  if (!finite(a)) return nanm(n, n);
  if (nearly_symmetric(a, 1e-12)) {
    Vec w;
    Matrix v;
    if (!eigh(a, w, &v) || !is_psd_values(w, 1e-12 * static_cast<f64>(n))) return nanm(n, n);
    Matrix r(n, n, 0.0);
    for (i64 k = 0; k < n; ++k) {
      const f64 s = std::sqrt(std::max(0.0, w[static_cast<std::size_t>(k)]));
      for (i64 i = 0; i < n; ++i) {
        const f64 vik = v(i, k) * s;
        for (i64 j = 0; j < n; ++j) r(i, j) += vik * v(j, k);
      }
    }
    return symmetrized(r);
  }
  Matrix out;
  return sqrtm_db(a, out) ? out : nanm(n, n);
}
// Principal logarithm (real): symmetric positive definite input uses the eigendecomposition; otherwise inverse scaling and
// squaring with Denman-Beavers square roots. All-NaN when A has an eigenvalue on the closed negative real axis.
inline Matrix mat_logm(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || !square(a)) return Matrix{};
  const i64 n = a.rows;
  if (!finite(a)) return nanm(n, n);
  if (nearly_symmetric(a, 1e-12)) {
    Vec w;
    Matrix v;
    if (!eigh(a, w, &v)) return nanm(n, n);
    for (f64 x : w)
      if (!(x > 0.0)) return nanm(n, n);
    Matrix r(n, n, 0.0);
    for (i64 k = 0; k < n; ++k) {
      const f64 lg = std::log(w[static_cast<std::size_t>(k)]);
      for (i64 i = 0; i < n; ++i) {
        const f64 vik = v(i, k) * lg;
        for (i64 j = 0; j < n; ++j) r(i, j) += vik * v(j, k);
      }
    }
    return symmetrized(r);
  }
  Matrix x = a;
  const Matrix id = Matrix::identity(n);
  int k = 0;
  while (norm1(msub(x, id)) > 0.25) {
    Matrix s;
    if (k >= 60 || !sqrtm_db(x, s)) return nanm(n, n);
    x = std::move(s);
    ++k;
  }
  const Matrix e = msub(x, id);
  Matrix term = e, sum = e;
  for (int j = 2; j <= 200; ++j) {
    term = matmul(term, e);
    const f64 c = (j % 2 == 0 ? -1.0 : 1.0) / static_cast<f64>(j);
    Matrix add = mscale(term, c);
    sum = madd(sum, add);
    if (norm1(add) <= 1e-18 * std::max(norm1(sum), 1e-300)) break;
  }
  return mscale(sum, std::ldexp(1.0, k));
}
// Matrix sign function by scaled Newton iteration (no eigenvalue on the imaginary axis).
inline Matrix matrix_sign(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || !square(a)) return Matrix{};
  const i64 n = a.rows;
  if (!finite(a)) return nanm(n, n);
  Matrix x = a;
  for (int it = 0; it < 100; ++it) {
    Matrix xi;
    if (!invert(x, xi)) return nanm(n, n);
    const f64 mu = std::sqrt(norm1(xi) / norm1(x));
    Matrix xn = mscale(madd(mscale(x, mu), mscale(xi, 1.0 / mu)), 0.5);
    const f64 diff = norm1(msub(xn, x));
    x = std::move(xn);
    if (!finite(x)) return nanm(n, n);
    if (diff <= 1e-14 * norm1(x)) {
      const Matrix r = msub(matmul(x, x), Matrix::identity(n));
      return norm1(r) <= 1e-8 ? x : nanm(n, n);
    }
  }
  return nanm(n, n);
}

}  // namespace scrub::math

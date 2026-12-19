// Geometry: great-circle geodesy (spherical earth), planar polygons and segments, convex hull, 2D / 3D rotations and quaternions.
//
// Conventions (namespace scrub::math::geom)
//  * Points are separate coordinate series (xs, ys).  Polygons are implicitly closed (the last vertex joins the first); do not repeat the first
//    vertex.  Polygon functions assume a simple (non self-intersecting) polygon.  Counter-clockwise polygons have positive signed area.
//  * Geographic functions use degrees for latitude / longitude / bearings and metres for distances on a sphere of the given radius
//    (default 6371008.8 m, the IUGG mean earth radius).  Bearings are clockwise from north in [0, 360).  There is no ellipsoidal (WGS84) model.
//  * Quaternions are series [w, x, y, z] (scalar first, Hamilton convention, active rotation).  Functions that rotate normalise the quaternion;
//    quat_multiply does not.  Angles of rotation functions are in degrees, counter-clockwise for the 2D functions.
//  * NaN input, mismatched series lengths or invalid arguments give NaN / empty results; polygons with fewer than 3 vertices have area 0.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <tuple>
#include <vector>

#include "../core.hpp"

namespace scrub::math::geom {

using scrub::f64;
using scrub::i64;
using scrub::Inf;
using scrub::Matrix;
using scrub::NaN;

namespace detail {
constexpr f64 kPi = 3.14159265358979323846;
constexpr f64 kEarthRadius = 6371008.8;
inline f64 rad(f64 d) { return d * kPi / 180.0; }
inline f64 deg(f64 r) { return r * 180.0 / kPi; }
inline bool finite_all(std::span<const f64> a) {
  for (const f64 v : a)
    if (!scrub::is_finite(v)) return false;
  return true;
}
inline bool poly_ok(std::span<const f64> xs, std::span<const f64> ys) { return xs.size() == ys.size() && finite_all(xs) && finite_all(ys); }
inline f64 wrap_lon(f64 lon) {
  const f64 r = std::fmod(lon + 180.0, 360.0);
  return (r < 0 ? r + 360.0 : r) - 180.0;
}
}  // namespace detail

// ===============================================================================================================
// Geography
// ===============================================================================================================
// great-circle distance between two latitude / longitude points (degrees) in the unit of radius (default metres)
inline f64 haversine_distance(f64 lat1, f64 lon1, f64 lat2, f64 lon2, f64 radius = detail::kEarthRadius) {
  if (!(scrub::is_finite(lat1) && scrub::is_finite(lon1) && scrub::is_finite(lat2) && scrub::is_finite(lon2)) || !(radius >= 0.0)) return NaN;
  const f64 p1 = detail::rad(lat1), p2 = detail::rad(lat2), dp = p2 - p1, dl = detail::rad(lon2 - lon1);
  const f64 s1 = std::sin(dp / 2), s2 = std::sin(dl / 2);
  const f64 h = std::min(1.0, s1 * s1 + std::cos(p1) * std::cos(p2) * s2 * s2);
  return 2.0 * radius * std::asin(std::sqrt(h));
}
// initial bearing (forward azimuth) in degrees from north, 0 <= b < 360, of the great circle from point 1 to point 2
inline f64 initial_bearing(f64 lat1, f64 lon1, f64 lat2, f64 lon2) {
  if (!(scrub::is_finite(lat1) && scrub::is_finite(lon1) && scrub::is_finite(lat2) && scrub::is_finite(lon2))) return NaN;
  const f64 p1 = detail::rad(lat1), p2 = detail::rad(lat2), dl = detail::rad(lon2 - lon1);
  const f64 y = std::sin(dl) * std::cos(p2), x = std::cos(p1) * std::sin(p2) - std::sin(p1) * std::cos(p2) * std::cos(dl);
  f64 b = detail::deg(std::atan2(y, x));
  if (b < 0) b += 360.0;
  if (b >= 360.0) b -= 360.0;
  return b;
}
// point reached from (lat, lon) travelling distance along the great circle with the given initial bearing; longitude wrapped to [-180, 180)
inline std::tuple<f64, f64> destination_point(f64 lat, f64 lon, f64 bearing_deg, f64 distance, f64 radius = detail::kEarthRadius) {
  if (!(scrub::is_finite(lat) && scrub::is_finite(lon) && scrub::is_finite(bearing_deg) && scrub::is_finite(distance)) || !(radius > 0.0)) return {NaN, NaN};
  const f64 p1 = detail::rad(lat), l1 = detail::rad(lon), th = detail::rad(bearing_deg), d = distance / radius;
  const f64 sp2 = std::sin(p1) * std::cos(d) + std::cos(p1) * std::sin(d) * std::cos(th);
  const f64 p2 = std::asin(std::max(-1.0, std::min(1.0, sp2)));
  const f64 l2 = l1 + std::atan2(std::sin(th) * std::sin(d) * std::cos(p1), std::cos(d) - std::sin(p1) * sp2);
  return {detail::deg(p2), detail::wrap_lon(detail::deg(l2))};
}
// midpoint of the great-circle arc between two points (latitude, longitude in degrees)
inline std::tuple<f64, f64> geo_midpoint(f64 lat1, f64 lon1, f64 lat2, f64 lon2) {
  if (!(scrub::is_finite(lat1) && scrub::is_finite(lon1) && scrub::is_finite(lat2) && scrub::is_finite(lon2))) return {NaN, NaN};
  const f64 p1 = detail::rad(lat1), p2 = detail::rad(lat2), l1 = detail::rad(lon1), dl = detail::rad(lon2 - lon1);
  const f64 bx = std::cos(p2) * std::cos(dl), by = std::cos(p2) * std::sin(dl);
  const f64 pm = std::atan2(std::sin(p1) + std::sin(p2), std::sqrt((std::cos(p1) + bx) * (std::cos(p1) + bx) + by * by));
  const f64 lm = l1 + std::atan2(by, std::cos(p1) + bx);
  return {detail::deg(pm), detail::wrap_lon(detail::deg(lm))};
}

// ===============================================================================================================
// Planar polygons and segments
// ===============================================================================================================
// signed shoelace area: positive for counter-clockwise vertex order, negative for clockwise; 0 for fewer than 3 vertices
inline f64 polygon_signed_area(std::span<const f64> xs, std::span<const f64> ys) {
  if (!detail::poly_ok(xs, ys)) return NaN;
  const std::size_t n = xs.size();
  if (n < 3) return 0.0;
  f64 s = 0.0;
  const f64 x0 = xs[0], y0 = ys[0];  // translate to the first vertex for accuracy
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t j = (i + 1) % n;
    s += (xs[i] - x0) * (ys[j] - y0) - (xs[j] - x0) * (ys[i] - y0);
  }
  return 0.5 * s;
}
inline f64 polygon_area(std::span<const f64> xs, std::span<const f64> ys) {
  const f64 a = polygon_signed_area(xs, ys);
  return a != a ? a : std::fabs(a);
}
// length of the closed boundary (the last vertex joins the first)
inline f64 polygon_perimeter(std::span<const f64> xs, std::span<const f64> ys) {
  if (!detail::poly_ok(xs, ys)) return NaN;
  const std::size_t n = xs.size();
  if (n < 2) return 0.0;
  f64 s = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t j = (i + 1) % n;
    s += std::hypot(xs[j] - xs[i], ys[j] - ys[i]);
  }
  return s;
}
// length of the open polyline through the points
inline f64 polyline_length(std::span<const f64> xs, std::span<const f64> ys) {
  if (!detail::poly_ok(xs, ys)) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 1; i < xs.size(); ++i) s += std::hypot(xs[i] - xs[i - 1], ys[i] - ys[i - 1]);
  return s;
}
// area centroid (x, y) of a simple polygon; NaN for fewer than 3 vertices or zero area
inline std::tuple<f64, f64> polygon_centroid(std::span<const f64> xs, std::span<const f64> ys) {
  if (!detail::poly_ok(xs, ys) || xs.size() < 3) return {NaN, NaN};
  const std::size_t n = xs.size();
  const f64 x0 = xs[0], y0 = ys[0];
  f64 a = 0.0, cx = 0.0, cy = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t j = (i + 1) % n;
    const f64 xi = xs[i] - x0, yi = ys[i] - y0, xj = xs[j] - x0, yj = ys[j] - y0, c = xi * yj - xj * yi;
    a += c;
    cx += (xi + xj) * c;
    cy += (yi + yj) * c;
  }
  if (a == 0.0) return {NaN, NaN};
  return {x0 + cx / (3.0 * a), y0 + cy / (3.0 * a)};
}
// true when the point is inside or on the boundary of the simple polygon
inline bool point_in_polygon(f64 px, f64 py, std::span<const f64> xs, std::span<const f64> ys) {
  if (!detail::poly_ok(xs, ys) || !scrub::is_finite(px) || !scrub::is_finite(py) || xs.size() < 3) return false;
  const std::size_t n = xs.size();
  bool inside = false;
  for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
    const f64 xi = xs[i], yi = ys[i], xj = xs[j], yj = ys[j];
    const f64 cross = (xj - xi) * (py - yi) - (yj - yi) * (px - xi);
    if (cross == 0.0 && px >= std::min(xi, xj) && px <= std::max(xi, xj) && py >= std::min(yi, yj) && py <= std::max(yi, yj)) return true;  // on the boundary
    if ((yi > py) != (yj > py) && px < (xj - xi) * (py - yi) / (yj - yi) + xi) inside = !inside;
  }
  return inside;
}
// true when a simple polygon is convex (collinear vertices allowed); false for fewer than 3 vertices
inline bool is_convex_polygon(std::span<const f64> xs, std::span<const f64> ys) {
  if (!detail::poly_ok(xs, ys) || xs.size() < 3) return false;
  const std::size_t n = xs.size();
  int sign = 0;
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t j = (i + 1) % n, k = (i + 2) % n;
    const f64 c = (xs[j] - xs[i]) * (ys[k] - ys[j]) - (ys[j] - ys[i]) * (xs[k] - xs[j]);
    const int s = c > 0 ? 1 : (c < 0 ? -1 : 0);
    if (s != 0) {
      if (sign != 0 && s != sign) return false;
      sign = s;
    }
  }
  return sign != 0;
}
// convex hull as (xs, ys): counter-clockwise, starting at the lowest-leftmost point, collinear boundary points removed
inline std::tuple<std::vector<f64>, std::vector<f64>> convex_hull(std::span<const f64> xs, std::span<const f64> ys) {
  if (!detail::poly_ok(xs, ys) || xs.empty()) return {};
  std::vector<std::pair<f64, f64>> p;
  p.reserve(xs.size());
  for (std::size_t i = 0; i < xs.size(); ++i) p.emplace_back(xs[i], ys[i]);
  std::sort(p.begin(), p.end());
  p.erase(std::unique(p.begin(), p.end()), p.end());
  std::vector<f64> hx, hy;
  if (p.size() < 3) {
    for (const auto& q : p) { hx.push_back(q.first); hy.push_back(q.second); }
    return {hx, hy};
  }
  auto cross = [](const std::pair<f64, f64>& o, const std::pair<f64, f64>& a, const std::pair<f64, f64>& b) {
    return (a.first - o.first) * (b.second - o.second) - (a.second - o.second) * (b.first - o.first);
  };
  std::vector<std::pair<f64, f64>> h(2 * p.size());
  std::size_t k = 0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    while (k >= 2 && cross(h[k - 2], h[k - 1], p[i]) <= 0) --k;
    h[k++] = p[i];
  }
  for (std::size_t i = p.size() - 1, t = k + 1; i > 0; --i) {
    while (k >= t && cross(h[k - 2], h[k - 1], p[i - 1]) <= 0) --k;
    h[k++] = p[i - 1];
  }
  h.resize(k - 1);
  for (const auto& q : h) { hx.push_back(q.first); hy.push_back(q.second); }
  if (hx.size() == 2 && hx[0] == hx[1] && hy[0] == hy[1]) { hx.pop_back(); hy.pop_back(); }
  return {hx, hy};
}
// bounding box (xmin, ymin, xmax, ymax) of the points; NaN for empty input
inline std::tuple<f64, f64, f64, f64> bounding_box(std::span<const f64> xs, std::span<const f64> ys) {
  if (!detail::poly_ok(xs, ys) || xs.empty()) return {NaN, NaN, NaN, NaN};
  return {*std::min_element(xs.begin(), xs.end()), *std::min_element(ys.begin(), ys.end()), *std::max_element(xs.begin(), xs.end()), *std::max_element(ys.begin(), ys.end())};
}
// area of the triangle with the three vertices
inline f64 triangle_area(f64 x1, f64 y1, f64 x2, f64 y2, f64 x3, f64 y3) {
  if (!(scrub::is_finite(x1) && scrub::is_finite(y1) && scrub::is_finite(x2) && scrub::is_finite(y2) && scrub::is_finite(x3) && scrub::is_finite(y3))) return NaN;
  return 0.5 * std::fabs((x2 - x1) * (y3 - y1) - (x3 - x1) * (y2 - y1));
}
// intersection point (x, y) of segment A (a1 to a2) and segment B (b1 to b2), endpoints included; NaN when they do not meet in a single point (disjoint, parallel, overlapping or degenerate)
inline std::tuple<f64, f64> segment_intersection(f64 ax1, f64 ay1, f64 ax2, f64 ay2, f64 bx1, f64 by1, f64 bx2, f64 by2) {
  const f64 all[] = {ax1, ay1, ax2, ay2, bx1, by1, bx2, by2};
  for (const f64 v : all)
    if (!scrub::is_finite(v)) return {NaN, NaN};
  const f64 rx = ax2 - ax1, ry = ay2 - ay1, sx = bx2 - bx1, sy = by2 - by1, den = rx * sy - ry * sx;
  if (den == 0.0) {  // parallel: a single common point exists only for collinear segments that touch at an endpoint
    const f64 rr = rx * rx + ry * ry;
    if (rr == 0.0 || (sx == 0.0 && sy == 0.0) || (bx1 - ax1) * ry - (by1 - ay1) * rx != 0.0) return {NaN, NaN};
    const f64 tb1 = ((bx1 - ax1) * rx + (by1 - ay1) * ry) / rr, tb2 = ((bx2 - ax1) * rx + (by2 - ay1) * ry) / rr;
    const f64 lo = std::max(0.0, std::min(tb1, tb2)), hi = std::min(1.0, std::max(tb1, tb2));
    if (lo != hi) return {NaN, NaN};
    return {ax1 + lo * rx, ay1 + lo * ry};
  }
  const f64 t = ((bx1 - ax1) * sy - (by1 - ay1) * sx) / den, u = ((bx1 - ax1) * ry - (by1 - ay1) * rx) / den;
  constexpr f64 eps = 1e-12;
  if (t < -eps || t > 1 + eps || u < -eps || u > 1 + eps) return {NaN, NaN};
  return {ax1 + t * rx, ay1 + t * ry};
}
// shortest distance from a point to a segment (endpoints included)
inline f64 point_segment_distance(f64 px, f64 py, f64 x1, f64 y1, f64 x2, f64 y2) {
  if (!(scrub::is_finite(px) && scrub::is_finite(py) && scrub::is_finite(x1) && scrub::is_finite(y1) && scrub::is_finite(x2) && scrub::is_finite(y2))) return NaN;
  const f64 dx = x2 - x1, dy = y2 - y1, l2 = dx * dx + dy * dy;
  if (l2 == 0.0) return std::hypot(px - x1, py - y1);
  const f64 t = std::max(0.0, std::min(1.0, ((px - x1) * dx + (py - y1) * dy) / l2));
  return std::hypot(px - (x1 + t * dx), py - (y1 + t * dy));
}

// ===============================================================================================================
// Rotations
// ===============================================================================================================
// rotate the point (x, y) by angle_deg counter-clockwise around (cx, cy)
inline std::tuple<f64, f64> rotate_point(f64 x, f64 y, f64 angle_deg, f64 cx = 0.0, f64 cy = 0.0) {
  if (!(scrub::is_finite(x) && scrub::is_finite(y) && scrub::is_finite(angle_deg) && scrub::is_finite(cx) && scrub::is_finite(cy))) return {NaN, NaN};
  const f64 a = detail::rad(angle_deg), c = std::cos(a), s = std::sin(a), dx = x - cx, dy = y - cy;
  return {cx + c * dx - s * dy, cy + s * dx + c * dy};
}
// 2 x 2 counter-clockwise rotation matrix [[cos, -sin], [sin, cos]]
inline Matrix rotation_matrix_2d(f64 angle_deg) {
  if (!scrub::is_finite(angle_deg)) return Matrix{};
  const f64 a = detail::rad(angle_deg), c = std::cos(a), s = std::sin(a);
  Matrix m(2, 2, 0.0);
  m(0, 0) = c; m(0, 1) = -s; m(1, 0) = s; m(1, 1) = c;
  return m;
}
namespace detail {
inline bool unit_axis(std::span<const f64> axis, f64& x, f64& y, f64& z) {
  if (axis.size() != 3 || !finite_all(axis)) return false;
  const f64 n = std::sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
  if (!(n > 0.0)) return false;
  x = axis[0] / n; y = axis[1] / n; z = axis[2] / n;
  return true;
}
inline bool unit_quat(std::span<const f64> q, f64& w, f64& x, f64& y, f64& z) {
  if (q.size() != 4 || !finite_all(q)) return false;
  const f64 n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
  if (!(n > 0.0)) return false;
  w = q[0] / n; x = q[1] / n; y = q[2] / n; z = q[3] / n;
  return true;
}
}  // namespace detail
// 3 x 3 rotation matrix for a rotation of angle_deg about the axis (Rodrigues formula, right-hand rule); empty for a zero axis
inline Matrix rotation_matrix_axis(std::span<const f64> axis, f64 angle_deg) {
  f64 x, y, z;
  if (!detail::unit_axis(axis, x, y, z) || !scrub::is_finite(angle_deg)) return Matrix{};
  const f64 a = detail::rad(angle_deg), c = std::cos(a), s = std::sin(a), t = 1.0 - c;
  Matrix m(3, 3, 0.0);
  m(0, 0) = t * x * x + c;     m(0, 1) = t * x * y - s * z; m(0, 2) = t * x * z + s * y;
  m(1, 0) = t * x * y + s * z; m(1, 1) = t * y * y + c;     m(1, 2) = t * y * z - s * x;
  m(2, 0) = t * x * z - s * y; m(2, 1) = t * y * z + s * x; m(2, 2) = t * z * z + c;
  return m;
}
// unit quaternion [w, x, y, z] for a rotation of angle_deg about the axis (normalised); empty for a zero axis
inline std::vector<f64> quat_from_axis_angle(std::span<const f64> axis, f64 angle_deg) {
  f64 x, y, z;
  if (!detail::unit_axis(axis, x, y, z) || !scrub::is_finite(angle_deg)) return {};
  const f64 h = detail::rad(angle_deg) / 2.0, s = std::sin(h);
  return {std::cos(h), x * s, y * s, z * s};
}
// Hamilton product a * b of two quaternions [w, x, y, z] (not normalised): the rotation b followed by a
inline std::vector<f64> quat_multiply(std::span<const f64> a, std::span<const f64> b) {
  if (a.size() != 4 || b.size() != 4 || !detail::finite_all(a) || !detail::finite_all(b)) return {};
  return {a[0] * b[0] - a[1] * b[1] - a[2] * b[2] - a[3] * b[3], a[0] * b[1] + a[1] * b[0] + a[2] * b[3] - a[3] * b[2],
          a[0] * b[2] - a[1] * b[3] + a[2] * b[0] + a[3] * b[1], a[0] * b[3] + a[1] * b[2] - a[2] * b[1] + a[3] * b[0]};
}
// 3 x 3 rotation matrix of a quaternion [w, x, y, z] (normalised first); empty for a zero or malformed quaternion
inline Matrix quat_to_matrix(std::span<const f64> q) {
  f64 w, x, y, z;
  if (!detail::unit_quat(q, w, x, y, z)) return Matrix{};
  Matrix m(3, 3, 0.0);
  m(0, 0) = 1 - 2 * (y * y + z * z); m(0, 1) = 2 * (x * y - z * w);     m(0, 2) = 2 * (x * z + y * w);
  m(1, 0) = 2 * (x * y + z * w);     m(1, 1) = 1 - 2 * (x * x + z * z); m(1, 2) = 2 * (y * z - x * w);
  m(2, 0) = 2 * (x * z - y * w);     m(2, 1) = 2 * (y * z + x * w);     m(2, 2) = 1 - 2 * (x * x + y * y);
  return m;
}
// rotate the 3-vector v by the quaternion q = [w, x, y, z] (normalised first)
inline std::vector<f64> quat_rotate(std::span<const f64> q, std::span<const f64> v) {
  const Matrix m = quat_to_matrix(q);
  if (m.empty() || v.size() != 3 || !detail::finite_all(v)) return {};
  std::vector<f64> out(3);
  for (std::size_t r = 0; r < 3; ++r) out[r] = m(r, 0) * v[0] + m(r, 1) * v[1] + m(r, 2) * v[2];
  return out;
}
// spherical linear interpolation between unit quaternions a (t = 0) and b (t = 1) along the shortest arc; result normalised with w >= 0
inline std::vector<f64> quat_slerp(std::span<const f64> a, std::span<const f64> b, f64 t) {
  f64 aw, ax, ay, az, bw, bx, by, bz;
  if (!detail::unit_quat(a, aw, ax, ay, az) || !detail::unit_quat(b, bw, bx, by, bz) || !scrub::is_finite(t)) return {};
  f64 d = aw * bw + ax * bx + ay * by + az * bz;
  if (d < 0) { d = -d; bw = -bw; bx = -bx; by = -by; bz = -bz; }
  f64 ka, kb;
  if (d > 1.0 - 1e-10) { ka = 1.0 - t; kb = t; }
  else {
    const f64 th = std::acos(std::min(1.0, d)), s = std::sin(th);
    ka = std::sin((1.0 - t) * th) / s;
    kb = std::sin(t * th) / s;
  }
  std::vector<f64> r = {ka * aw + kb * bw, ka * ax + kb * bx, ka * ay + kb * by, ka * az + kb * bz};
  const f64 n = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2] + r[3] * r[3]);
  const f64 sgn = r[0] < 0 ? -1.0 : 1.0;
  for (f64& v : r) v = sgn * v / n;
  return r;
}
// angle in degrees (0 to 180) between two vectors of equal length; NaN for zero vectors or mismatched lengths
inline f64 angle_between_vectors(std::span<const f64> a, std::span<const f64> b) {
  if (a.size() != b.size() || a.empty() || !detail::finite_all(a) || !detail::finite_all(b)) return NaN;
  f64 na = 0, nb = 0;
  for (const f64 v : a) na += v * v;
  for (const f64 v : b) nb += v * v;
  na = std::sqrt(na); nb = std::sqrt(nb);
  if (!(na > 0.0) || !(nb > 0.0)) return NaN;
  f64 dm = 0, dp = 0;  // |u - v| and |u + v| of the unit vectors: angle = 2 atan2(|u - v|, |u + v|) is accurate for all angles
  for (std::size_t i = 0; i < a.size(); ++i) {
    const f64 u = a[i] / na, v = b[i] / nb;
    dm += (u - v) * (u - v);
    dp += (u + v) * (u + v);
  }
  return detail::deg(2.0 * std::atan2(std::sqrt(dm), std::sqrt(dp)));
}

}  // namespace scrub::math::geom

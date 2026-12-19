// Date-time functions on `time` (int64 ns since the Unix epoch, UTC) and `clock` (int64 ns since midnight).
// Table-driven time zones (no OS tz database). Invalid input yields time_invalid (INT64_MIN) or the documented sentinel.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "../core.hpp"

namespace scrub::math {

// Sentinel for "not a time" (parse failure, out of range, missing). Also used for invalid clock values.
inline constexpr std::int64_t time_invalid = std::numeric_limits<std::int64_t>::min();
inline constexpr std::int64_t clock_invalid = std::numeric_limits<std::int64_t>::min();

namespace detail::datetime {

using i64 = std::int64_t;
using i128 = __int128;
inline constexpr i64 kInvalid = std::numeric_limits<i64>::min();

constexpr i64 floor_div(i64 a, i64 b) noexcept {
  i64 q = a / b, r = a % b;
  return (r != 0 && ((r < 0) != (b < 0))) ? q - 1 : q;
}
constexpr i64 floor_mod(i64 a, i64 b) noexcept {
  i64 r = a % b;
  return (r != 0 && ((r < 0) != (b < 0))) ? r + b : r;
}
constexpr bool is_leap(i64 y) noexcept { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
constexpr int month_len(i64 y, int m) noexcept {
  constexpr int d[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return (m == 2 && is_leap(y)) ? 29 : d[m - 1];
}
// Days since 1970-01-01 for a proleptic Gregorian date (Hinnant's algorithm). Caller guarantees sane y, valid m and d.
constexpr i64 days_from_civil(i64 y, int m, int d) noexcept {
  y -= m <= 2;
  const i64 era = (y >= 0 ? y : y - 399) / 400;
  const i64 yoe = y - era * 400;
  const i64 doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  const i64 doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}
struct Civil {
  i64 y;
  int m;
  int d;
};
constexpr Civil civil_from_days(i64 z) noexcept {
  z += 719468;
  const i64 era = (z >= 0 ? z : z - 146096) / 146097;
  const i64 doe = z - era * 146097;
  const i64 yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const i64 y = yoe + era * 400;
  const i64 doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const i64 mp = (5 * doy + 2) / 153;
  const int d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  const int m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  return {y + (m <= 2), m, d};
}
constexpr int weekday_of_days(i64 days) noexcept { return static_cast<int>(floor_mod(days + 3, 7)); }  // 0 = Monday
constexpr bool valid_ymd(i64 y, i64 m, i64 d) noexcept {
  return y >= 1 && y <= 9999 && m >= 1 && m <= 12 && d >= 1 && d <= month_len(y, static_cast<int>(m));
}
constexpr i64 day_of_year_of(i64 y, int m, int d) noexcept { return days_from_civil(y, m, d) - days_from_civil(y, 1, 1) + 1; }

inline i64 compose(i64 days, i64 nod) noexcept {  // days since epoch + ns of day -> time, invalid when out of int64 range
  const i128 r = static_cast<i128>(days) * ns_per_day + nod;
  if (r <= static_cast<i128>(kInvalid) || r > static_cast<i128>(std::numeric_limits<i64>::max())) return kInvalid;
  return static_cast<i64>(r);
}
inline i64 days_of(i64 t) noexcept { return floor_div(t, ns_per_day); }
inline i64 nod_of(i64 t) noexcept { return floor_mod(t, ns_per_day); }
inline i64 add_ns(i64 t, i64 d) noexcept {
  i64 r;
  if (t == kInvalid || d == kInvalid || __builtin_add_overflow(t, d, &r) || r == kInvalid) return kInvalid;
  return r;
}
inline i64 mul_ns(i64 n, i64 unit) noexcept {
  i64 r;
  if (__builtin_mul_overflow(n, unit, &r)) return kInvalid;
  return r;
}

struct IsoWeek {
  i64 year;
  int week;
  int wd;  // 0 = Monday
};
inline IsoWeek iso_week_of_days(i64 days) noexcept {
  const int wd = weekday_of_days(days);
  const i64 thu = days - wd + 3;  // Thursday of this ISO week decides the ISO year
  const Civil c = civil_from_days(thu);
  const i64 doy = day_of_year_of(c.y, c.m, c.d);
  return {c.y, static_cast<int>((doy - 1) / 7 + 1), wd};
}

inline char lower(char c) noexcept { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }
inline std::string to_lower(std::string_view s) {
  std::string r(s);
  for (auto& c : r) c = lower(c);
  return r;
}
inline std::string_view trim(std::string_view s) noexcept {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\n' || s.front() == '\r')) s.remove_prefix(1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\n' || s.back() == '\r')) s.remove_suffix(1);
  return s;
}
inline bool is_digit(char c) noexcept { return c >= '0' && c <= '9'; }

inline constexpr const char* kWeekdayNames[7] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
inline constexpr const char* kMonthNames[12] = {"January", "February", "March",     "April",   "May",      "June",
                                                "July",    "August",   "September", "October", "November", "December"};

// Unit names: kind 0 invalid, 1 fixed ns, 2 week, 3 month, 4 year.
struct Unit {
  int kind;
  i64 ns;
};
inline Unit parse_unit(std::string_view u) {
  const std::string s = to_lower(trim(u));
  auto is = [&](std::initializer_list<const char*> names) {
    for (const char* n : names)
      if (s == n) return true;
    return false;
  };
  if (is({"ns", "nanosecond", "nanoseconds"})) return {1, 1};
  if (is({"us", "microsecond", "microseconds"})) return {1, 1000};
  if (is({"ms", "millisecond", "milliseconds"})) return {1, 1'000'000};
  if (is({"s", "sec", "secs", "second", "seconds"})) return {1, ns_per_sec};
  if (is({"min", "mins", "minute", "minutes"})) return {1, ns_per_min};
  if (is({"h", "hr", "hrs", "hour", "hours"})) return {1, ns_per_hour};
  if (is({"d", "day", "days"})) return {1, ns_per_day};
  if (is({"w", "wk", "wks", "week", "weeks"})) return {2, 7 * ns_per_day};
  if (is({"mo", "mon", "month", "months"})) return {3, 0};
  if (is({"y", "yr", "yrs", "year", "years"})) return {4, 0};
  return {0, 0};
}

// ---- add_months / add_years core: keeps time of day, clips the day of month ----
inline i64 add_months_impl(i64 t, i64 n) noexcept {
  if (t == kInvalid || n > 200000 || n < -200000) return kInvalid;
  const i64 days = days_of(t);
  const Civil c = civil_from_days(days);
  const i64 total = c.y * 12 + (c.m - 1) + n;
  const i64 y = floor_div(total, 12);
  const int m = static_cast<int>(floor_mod(total, 12)) + 1;
  if (y < 1 || y > 9999) return kInvalid;
  const int d = std::min(c.d, month_len(y, m));
  return compose(days_from_civil(y, m, d), nod_of(t));
}

// ---- grid floor/next for floor_time, ceil_time, round_time ----
struct Grid {
  i64 floor;
  i64 next;
};
inline Grid grid_of(i64 t, i64 n, std::string_view unit) noexcept {
  const Grid bad{kInvalid, kInvalid};
  if (t == kInvalid || n <= 0) return bad;
  const Unit u = parse_unit(unit);
  switch (u.kind) {
    case 1: {
      const i64 step = mul_ns(n, u.ns);
      if (step == kInvalid || step > 4'000'000'000'000'000'000LL) return bad;
      const i64 q = floor_div(t, step);
      i64 f;
      if (__builtin_mul_overflow(q, step, &f) || f == kInvalid) return bad;
      return {f, add_ns(f, step)};
    }
    case 2: {
      if (n > 1'000'000) return bad;
      const i64 w = 7 * n;
      const i64 d = floor_div(days_of(t) + 3, w) * w - 3;
      return {compose(d, 0), compose(d + w, 0)};
    }
    case 3: {
      if (n > 1'000'000) return bad;
      const Civil c = civil_from_days(days_of(t));
      const i64 idx = floor_div(c.y * 12 + (c.m - 1), n) * n;
      auto at = [&](i64 k) {
        const i64 y = floor_div(k, 12);
        if (y < 1 || y > 9999) return kInvalid;
        return compose(days_from_civil(y, static_cast<int>(floor_mod(k, 12)) + 1, 1), 0);
      };
      return {at(idx), at(idx + n)};
    }
    case 4: {
      if (n > 10000) return bad;
      const Civil c = civil_from_days(days_of(t));
      const i64 y = floor_div(c.y, n) * n;
      auto at = [&](i64 yy) { return (yy < 1 || yy > 9999) ? kInvalid : compose(days_from_civil(yy, 1, 1), 0); };
      return {at(y), at(y + n)};
    }
    default:
      return bad;
  }
}

// ---- add a (possibly fractional) amount of a unit ----
inline i64 add_scaled(i64 t, double x, i64 unit_ns) noexcept {
  if (t == kInvalid || !(std::fabs(x) < 1e18)) return kInvalid;
  if (x == std::floor(x) && std::fabs(x) < 9007199254740992.0) return add_ns(t, mul_ns(static_cast<i64>(x), unit_ns));
  const double d = x * static_cast<double>(unit_ns);
  if (!(std::fabs(d) < 9.2e18)) return kInvalid;
  return add_ns(t, static_cast<i64>(std::llround(d)));
}

// ---- number formatting helpers ----
inline void put_num(std::string& out, i64 v, int width, char pad) {
  std::string d = std::to_string(v < 0 ? -v : v);
  if (v < 0) out.push_back('-');
  for (int i = static_cast<int>(d.size()); i < width; ++i) out.push_back(pad);
  out += d;
}

// ---- time zones ----
enum class DstRule : int { none, us, eu, au };
struct ZoneInfo {
  const char* name;
  int std_off;  // seconds east of UTC in standard time
  DstRule rule;
  const char* std_abbr;
  const char* dst_abbr;
  int from_year;  // first year the table is reliable for (DST rules and offsets); earlier years: DST off
};
inline constexpr ZoneInfo kZones[] = {
    {"UTC", 0, DstRule::none, "UTC", "UTC", 1},
    {"America/New_York", -18000, DstRule::us, "EST", "EDT", 1967},
    {"America/Chicago", -21600, DstRule::us, "CST", "CDT", 1967},
    {"America/Denver", -25200, DstRule::us, "MST", "MDT", 1967},
    {"America/Los_Angeles", -28800, DstRule::us, "PST", "PDT", 1967},
    {"America/Toronto", -18000, DstRule::us, "EST", "EDT", 1976},
    {"America/Anchorage", -32400, DstRule::us, "AKST", "AKDT", 1984},
    {"America/Phoenix", -25200, DstRule::none, "MST", "MST", 1968},
    {"Pacific/Honolulu", -36000, DstRule::none, "HST", "HST", 1948},
    {"Europe/London", 0, DstRule::eu, "GMT", "BST", 1996},
    {"Europe/Berlin", 3600, DstRule::eu, "CET", "CEST", 1996},
    {"Europe/Paris", 3600, DstRule::eu, "CET", "CEST", 1996},
    {"Europe/Madrid", 3600, DstRule::eu, "CET", "CEST", 1996},
    {"Europe/Rome", 3600, DstRule::eu, "CET", "CEST", 1996},
    {"Europe/Amsterdam", 3600, DstRule::eu, "CET", "CEST", 1996},
    {"Europe/Zurich", 3600, DstRule::eu, "CET", "CEST", 1996},
    {"Europe/Brussels", 3600, DstRule::eu, "CET", "CEST", 1996},
    {"Europe/Vienna", 3600, DstRule::eu, "CET", "CEST", 1996},
    {"Europe/Stockholm", 3600, DstRule::eu, "CET", "CEST", 1996},
    {"Europe/Warsaw", 3600, DstRule::eu, "CET", "CEST", 1996},
    {"Europe/Athens", 7200, DstRule::eu, "EET", "EEST", 1996},
    {"Europe/Helsinki", 7200, DstRule::eu, "EET", "EEST", 1996},
    {"Asia/Tokyo", 32400, DstRule::none, "JST", "JST", 1952},
    {"Asia/Hong_Kong", 28800, DstRule::none, "HKT", "HKT", 1980},
    {"Asia/Singapore", 28800, DstRule::none, "SGT", "SGT", 1982},
    {"Asia/Shanghai", 28800, DstRule::none, "CST", "CST", 1992},
    {"Asia/Seoul", 32400, DstRule::none, "KST", "KST", 1989},
    {"Asia/Kolkata", 19800, DstRule::none, "IST", "IST", 1946},
    {"Asia/Dubai", 14400, DstRule::none, "GST", "GST", 1920},
    {"Australia/Sydney", 36000, DstRule::au, "AEST", "AEDT", 1987},
    {"Australia/Brisbane", 36000, DstRule::none, "AEST", "AEST", 1993},
};
struct ZoneAlias {
  const char* alias;
  const char* canonical;
};
inline constexpr ZoneAlias kZoneAliases[] = {
    {"etc/utc", "UTC"},          {"gmt", "UTC"},           {"z", "UTC"},          {"zulu", "UTC"},        {"uct", "UTC"},
    {"etc/gmt", "UTC"},          {"ny", "America/New_York"}, {"et", "America/New_York"}, {"us/eastern", "America/New_York"},
    {"new_york", "America/New_York"}, {"nyc", "America/New_York"}, {"ct", "America/Chicago"}, {"us/central", "America/Chicago"},
    {"chicago", "America/Chicago"},   {"mt", "America/Denver"},    {"us/mountain", "America/Denver"}, {"denver", "America/Denver"},
    {"pt", "America/Los_Angeles"},    {"us/pacific", "America/Los_Angeles"}, {"la", "America/Los_Angeles"},
    {"los_angeles", "America/Los_Angeles"}, {"toronto", "America/Toronto"}, {"london", "Europe/London"}, {"uk", "Europe/London"},
    {"gb", "Europe/London"},     {"berlin", "Europe/Berlin"}, {"cet", "Europe/Berlin"}, {"frankfurt", "Europe/Berlin"},
    {"paris", "Europe/Paris"},   {"tokyo", "Asia/Tokyo"},  {"jst", "Asia/Tokyo"},  {"japan", "Asia/Tokyo"},
    {"hong_kong", "Asia/Hong_Kong"}, {"hongkong", "Asia/Hong_Kong"}, {"hk", "Asia/Hong_Kong"}, {"hkt", "Asia/Hong_Kong"},
    {"singapore", "Asia/Singapore"}, {"sgt", "Asia/Singapore"}, {"sydney", "Australia/Sydney"},
    {"australia/melbourne", "Australia/Sydney"}, {"australia/canberra", "Australia/Sydney"}, {"melbourne", "Australia/Sydney"},
    {"kolkata", "Asia/Kolkata"}, {"asia/calcutta", "Asia/Kolkata"}, {"mumbai", "Asia/Kolkata"}, {"shanghai", "Asia/Shanghai"},
    {"seoul", "Asia/Seoul"},     {"dubai", "Asia/Dubai"},
};

struct ZoneR {
  bool ok = false;
  int std_off = 0;
  DstRule rule = DstRule::none;
  int from_year = 1;
  const char* std_abbr = "UTC";
  const char* dst_abbr = "UTC";
  std::string fixed_abbr;  // non-empty for fixed-offset zones like "+05:30"
};

inline bool parse_fixed_offset(std::string_view s, int& off, std::string& abbr) {
  std::string l = to_lower(trim(s));
  std::string_view v = l;
  if (v.rfind("utc", 0) == 0 || v.rfind("gmt", 0) == 0) v.remove_prefix(3);
  if (v.empty() || (v[0] != '+' && v[0] != '-')) return false;
  const int sign = v[0] == '-' ? -1 : 1;
  v.remove_prefix(1);
  int h = 0, m = 0;
  std::size_t i = 0;
  auto digits = [&](int mn, int mx, int& out) {
    int n = 0, val = 0;
    while (i < v.size() && is_digit(v[i]) && n < mx) val = val * 10 + (v[i++] - '0'), ++n;
    out = val;
    return n >= mn;
  };
  if (v.size() >= 4 && is_digit(v[0]) && is_digit(v[1]) && is_digit(v[2]) && is_digit(v[3]) && (v.size() == 4)) {
    h = (v[0] - '0') * 10 + (v[1] - '0');
    m = (v[2] - '0') * 10 + (v[3] - '0');
    i = 4;
  } else {
    if (!digits(1, 2, h)) return false;
    if (i < v.size()) {
      if (v[i] != ':') return false;
      ++i;
      if (!digits(2, 2, m)) return false;
    }
  }
  if (i != v.size() || h > 18 || m > 59) return false;
  off = sign * (h * 3600 + m * 60);
  abbr.clear();
  abbr.push_back(sign < 0 ? '-' : '+');
  put_num(abbr, h, 2, '0');
  abbr.push_back(':');
  put_num(abbr, m, 2, '0');
  return true;
}

inline bool ieq(std::string_view a, const char* b) noexcept {  // ASCII case-insensitive equality, no allocation
  std::size_t i = 0;
  for (; i < a.size(); ++i)
    if (b[i] == '\0' || lower(a[i]) != lower(b[i])) return false;
  return b[i] == '\0';
}

inline ZoneR resolve_zone(std::string_view name) {
  ZoneR z;
  const std::string_view l = trim(name);
  if (l.empty()) return z;
  std::string_view canon = l;
  for (const auto& a : kZoneAliases)
    if (ieq(l, a.alias)) {
      canon = a.canonical;
      break;
    }
  for (const auto& zi : kZones)
    if (ieq(canon, zi.name)) {
      z.ok = true;
      z.std_off = zi.std_off;
      z.rule = zi.rule;
      z.from_year = zi.from_year;
      z.std_abbr = zi.std_abbr;
      z.dst_abbr = zi.dst_abbr;
      return z;
    }
  int off = 0;
  std::string abbr;
  if (parse_fixed_offset(l, off, abbr)) {
    z.ok = true;
    z.std_off = off;
    z.fixed_abbr = abbr;
    return z;
  }
  return z;
}

// n-th (n >= 1) or last (n == -1) weekday `wd` (0 = Monday) of a month, as days since epoch.
inline i64 nth_weekday_days(i64 y, int m, int wd, int n) noexcept {
  if (n > 0) {
    const i64 first = days_from_civil(y, m, 1);
    const int w1 = weekday_of_days(first);
    return first + (wd - w1 + 7) % 7 + 7 * (n - 1);
  }
  const i64 last = days_from_civil(y, m, month_len(y, m));
  const int wl = weekday_of_days(last);
  return last - (wl - wd + 7) % 7;
}
// first weekday `wd` on or after the given date, as days since epoch.
inline i64 weekday_on_or_after(i64 y, int m, int d, int wd) noexcept {
  const i64 day = days_from_civil(y, m, d);
  return day + (wd - weekday_of_days(day) + 7) % 7;
}

struct Trans {
  bool has = false;
  bool south = false;
  i64 start = 0;  // UTC seconds
  i64 end = 0;
};
// DST start/end of calendar year `Y` for a zone (UTC seconds).
inline Trans transitions(const ZoneR& z, i64 Y) noexcept {
  Trans r;
  if (z.rule == DstRule::none || Y < z.from_year || Y > 9999) return r;
  const i64 sd = 86400;
  switch (z.rule) {
    case DstRule::us: {
      i64 s, e;
      if (Y >= 2007) {
        s = nth_weekday_days(Y, 3, 6, 2);
        e = nth_weekday_days(Y, 11, 6, 1);
      } else if (Y >= 1987) {
        s = nth_weekday_days(Y, 4, 6, 1);
        e = nth_weekday_days(Y, 10, 6, -1);
      } else if (Y >= 1967) {
        s = Y == 1974 ? days_from_civil(1974, 1, 6) : Y == 1975 ? days_from_civil(1975, 2, 23) : nth_weekday_days(Y, 4, 6, -1);
        e = nth_weekday_days(Y, 10, 6, -1);
      } else {
        return r;
      }
      r.has = true;
      r.start = s * sd + 7200 - z.std_off;
      r.end = e * sd + 7200 - (z.std_off + 3600);
      return r;
    }
    case DstRule::eu: {
      if (Y < 1996) return r;
      r.has = true;
      r.start = nth_weekday_days(Y, 3, 6, -1) * sd + 3600;
      r.end = nth_weekday_days(Y, 10, 6, -1) * sd + 3600;
      return r;
    }
    case DstRule::au: {
      if (Y < 1987) return r;
      i64 e, s;
      if (Y <= 1989) e = weekday_on_or_after(Y, 3, 15, 6);
      else if (Y <= 1995) e = weekday_on_or_after(Y, 3, 1, 6);
      else if (Y <= 2005) e = nth_weekday_days(Y, 3, 6, -1);
      else if (Y == 2006) e = weekday_on_or_after(Y, 4, 1, 6);
      else if (Y == 2007) e = nth_weekday_days(Y, 3, 6, -1);
      else e = weekday_on_or_after(Y, 4, 1, 6);
      if (Y == 2000) s = nth_weekday_days(Y, 8, 6, -1);
      else if (Y <= 2007) s = nth_weekday_days(Y, 10, 6, -1);
      else s = weekday_on_or_after(Y, 10, 1, 6);
      r.has = true;
      r.south = true;
      r.start = s * sd + 7200 - z.std_off;
      r.end = e * sd + 7200 - z.std_off;
      return r;
    }
    default:
      return r;
  }
}
inline bool is_dst_at(const ZoneR& z, i64 utc_sec) noexcept {
  if (z.rule == DstRule::none) return false;
  const i64 Y = civil_from_days(floor_div(utc_sec + z.std_off, 86400)).y;
  const Trans tr = transitions(z, Y);
  if (!tr.has) return false;
  return tr.south ? (utc_sec >= tr.start || utc_sec < tr.end) : (utc_sec >= tr.start && utc_sec < tr.end);
}
inline i64 offset_at(const ZoneR& z, i64 utc_sec) noexcept { return z.std_off + (is_dst_at(z, utc_sec) ? 3600 : 0); }
// Wall-clock seconds -> UTC seconds. Ambiguous (fall back): first occurrence. Gap (spring forward): pre-transition offset.
inline i64 local_to_utc_sec(const ZoneR& z, i64 local_sec) noexcept {
  const i64 o_dst = z.std_off + 3600, o_std = z.std_off;
  if (z.rule != DstRule::none && offset_at(z, local_sec - o_dst) == o_dst) return local_sec - o_dst;
  return local_sec - o_std;
}
inline std::string abbrev_of(const ZoneR& z, bool dst) {
  if (!z.fixed_abbr.empty()) return z.fixed_abbr;
  return dst ? z.dst_abbr : z.std_abbr;
}

inline i64 to_zone_impl(i64 t, const ZoneR& z) noexcept {
  if (t == kInvalid || !z.ok) return kInvalid;
  const i64 off = offset_at(z, floor_div(t, ns_per_sec));
  return add_ns(t, mul_ns(off, ns_per_sec));
}
inline i64 from_zone_impl(i64 local, const ZoneR& z) noexcept {
  if (local == kInvalid || !z.ok) return kInvalid;
  const i64 ls = floor_div(local, ns_per_sec);
  const i64 off = ls - local_to_utc_sec(z, ls);
  return add_ns(local, mul_ns(-off, ns_per_sec));
}

}  // namespace detail::datetime

// =====================================================================================================================
// Construction and validity
// =====================================================================================================================

inline bool is_valid_time(std::int64_t t) { return t != time_invalid; }

inline std::int64_t make_time(std::int64_t y, std::int64_t mo, std::int64_t d, std::int64_t h, std::int64_t mi, std::int64_t s,
                              std::int64_t ns) {
  using namespace detail::datetime;
  if (!valid_ymd(y, mo, d) || h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 || s > 59 || ns < 0 || ns > 999'999'999) return time_invalid;
  return compose(days_from_civil(y, static_cast<int>(mo), static_cast<int>(d)), ((h * 60 + mi) * 60 + s) * ns_per_sec + ns);
}
inline std::int64_t make_date(std::int64_t y, std::int64_t mo, std::int64_t d) { return make_time(y, mo, d, 0, 0, 0, 0); }

// =====================================================================================================================
// Components
// =====================================================================================================================

inline std::int64_t year(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? -1 : civil_from_days(days_of(t)).y;
}
inline std::int64_t month(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? -1 : civil_from_days(days_of(t)).m;
}
inline std::int64_t day(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? -1 : civil_from_days(days_of(t)).d;
}
inline std::int64_t hour(std::int64_t t) { return t == time_invalid ? -1 : detail::datetime::nod_of(t) / ns_per_hour; }
inline std::int64_t minute(std::int64_t t) { return t == time_invalid ? -1 : (detail::datetime::nod_of(t) / ns_per_min) % 60; }
inline std::int64_t second(std::int64_t t) { return t == time_invalid ? -1 : (detail::datetime::nod_of(t) / ns_per_sec) % 60; }
inline std::int64_t millisecond(std::int64_t t) { return t == time_invalid ? -1 : (detail::datetime::nod_of(t) % ns_per_sec) / 1'000'000; }
inline std::int64_t microsecond(std::int64_t t) { return t == time_invalid ? -1 : (detail::datetime::nod_of(t) % ns_per_sec) / 1000; }
inline std::int64_t nanosecond(std::int64_t t) { return t == time_invalid ? -1 : detail::datetime::nod_of(t) % ns_per_sec; }

inline std::int64_t weekday(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? -1 : weekday_of_days(days_of(t));
}
inline std::int64_t iso_weekday(std::int64_t t) { return t == time_invalid ? -1 : weekday(t) + 1; }
inline std::string weekday_name(std::int64_t t) {
  return t == time_invalid ? std::string() : std::string(detail::datetime::kWeekdayNames[weekday(t)]);
}
inline std::string weekday_short(std::int64_t t) {
  return t == time_invalid ? std::string() : std::string(detail::datetime::kWeekdayNames[weekday(t)]).substr(0, 3);
}
inline std::string month_name(std::int64_t t) {
  return t == time_invalid ? std::string() : std::string(detail::datetime::kMonthNames[month(t) - 1]);
}
inline std::string month_short(std::int64_t t) {
  return t == time_invalid ? std::string() : std::string(detail::datetime::kMonthNames[month(t) - 1]).substr(0, 3);
}
inline std::int64_t day_of_year(std::int64_t t) {
  using namespace detail::datetime;
  if (t == time_invalid) return -1;
  const Civil c = civil_from_days(days_of(t));
  return day_of_year_of(c.y, c.m, c.d);
}
inline std::int64_t week_of_year(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? -1 : iso_week_of_days(days_of(t)).week;
}
inline std::int64_t iso_year(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? -1 : iso_week_of_days(days_of(t)).year;
}
inline std::int64_t quarter(std::int64_t t) { return t == time_invalid ? -1 : (month(t) - 1) / 3 + 1; }
inline bool is_leap_year(std::int64_t y) { return detail::datetime::is_leap(y); }
inline std::int64_t days_in_month(std::int64_t y, std::int64_t m) {
  if (m < 1 || m > 12 || y < 1 || y > 9999) return -1;
  return detail::datetime::month_len(y, static_cast<int>(m));
}
inline std::int64_t days_in_year(std::int64_t y) { return (y < 1 || y > 9999) ? -1 : (detail::datetime::is_leap(y) ? 366 : 365); }
inline std::int64_t month_end_day(std::int64_t t) { return t == time_invalid ? -1 : days_in_month(year(t), month(t)); }

inline bool is_weekend(std::int64_t t) { return t != time_invalid && weekday(t) >= 5; }
inline bool is_weekday(std::int64_t t) { return t != time_invalid && weekday(t) < 5; }
inline bool same_day(std::int64_t t1, std::int64_t t2) {
  return t1 != time_invalid && t2 != time_invalid && detail::datetime::days_of(t1) == detail::datetime::days_of(t2);
}
inline bool same_month(std::int64_t t1, std::int64_t t2) {
  return t1 != time_invalid && t2 != time_invalid && year(t1) == year(t2) && month(t1) == month(t2);
}
inline bool same_year(std::int64_t t1, std::int64_t t2) { return t1 != time_invalid && t2 != time_invalid && year(t1) == year(t2); }
inline std::int64_t days_between(std::int64_t t1, std::int64_t t2) {
  using namespace detail::datetime;
  if (t1 == time_invalid || t2 == time_invalid) return time_invalid;
  return days_of(t2) - days_of(t1);
}

// =====================================================================================================================
// Start / end of periods
// =====================================================================================================================

inline std::int64_t start_of_day(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? time_invalid : compose(days_of(t), 0);
}
inline std::int64_t end_of_day(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? time_invalid : compose(days_of(t), ns_per_day - 1);
}
inline std::int64_t start_of_week(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? time_invalid : compose(days_of(t) - weekday_of_days(days_of(t)), 0);
}
inline std::int64_t end_of_week(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? time_invalid : compose(days_of(t) - weekday_of_days(days_of(t)) + 6, ns_per_day - 1);
}
inline std::int64_t start_of_month(std::int64_t t) {
  using namespace detail::datetime;
  if (t == time_invalid) return time_invalid;
  const Civil c = civil_from_days(days_of(t));
  return compose(days_from_civil(c.y, c.m, 1), 0);
}
inline std::int64_t end_of_month(std::int64_t t) {
  using namespace detail::datetime;
  if (t == time_invalid) return time_invalid;
  const Civil c = civil_from_days(days_of(t));
  return compose(days_from_civil(c.y, c.m, month_len(c.y, c.m)), ns_per_day - 1);
}
inline std::int64_t start_of_quarter(std::int64_t t) {
  using namespace detail::datetime;
  if (t == time_invalid) return time_invalid;
  const Civil c = civil_from_days(days_of(t));
  return compose(days_from_civil(c.y, (c.m - 1) / 3 * 3 + 1, 1), 0);
}
inline std::int64_t end_of_quarter(std::int64_t t) {
  using namespace detail::datetime;
  if (t == time_invalid) return time_invalid;
  const Civil c = civil_from_days(days_of(t));
  const int m = (c.m - 1) / 3 * 3 + 3;
  return compose(days_from_civil(c.y, m, month_len(c.y, m)), ns_per_day - 1);
}
inline std::int64_t start_of_year(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? time_invalid : compose(days_from_civil(civil_from_days(days_of(t)).y, 1, 1), 0);
}
inline std::int64_t end_of_year(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? time_invalid : compose(days_from_civil(civil_from_days(days_of(t)).y, 12, 31), ns_per_day - 1);
}
inline std::int64_t start_of_hour(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? time_invalid : add_ns(t, -floor_mod(t, ns_per_hour));
}
inline std::int64_t start_of_minute(std::int64_t t) {
  using namespace detail::datetime;
  return t == time_invalid ? time_invalid : add_ns(t, -floor_mod(t, ns_per_min));
}

// =====================================================================================================================
// Arithmetic
// =====================================================================================================================

inline std::int64_t add_nanoseconds(std::int64_t t, std::int64_t n) { return detail::datetime::add_ns(t, n); }
inline std::int64_t add_microseconds(std::int64_t t, std::int64_t n) {
  using namespace detail::datetime;
  const i64 d = mul_ns(n, 1000);
  return d == kInvalid ? time_invalid : add_ns(t, d);
}
inline std::int64_t add_milliseconds(std::int64_t t, std::int64_t n) {
  using namespace detail::datetime;
  const i64 d = mul_ns(n, 1'000'000);
  return d == kInvalid ? time_invalid : add_ns(t, d);
}
inline std::int64_t add_seconds(std::int64_t t, double s) { return detail::datetime::add_scaled(t, s, ns_per_sec); }
inline std::int64_t add_minutes(std::int64_t t, double m) { return detail::datetime::add_scaled(t, m, ns_per_min); }
inline std::int64_t add_hours(std::int64_t t, double h) { return detail::datetime::add_scaled(t, h, ns_per_hour); }
inline std::int64_t add_days(std::int64_t t, double d) { return detail::datetime::add_scaled(t, d, ns_per_day); }
inline std::int64_t add_weeks(std::int64_t t, double w) { return detail::datetime::add_scaled(t, w, 7 * ns_per_day); }
inline std::int64_t add_months(std::int64_t t, std::int64_t n) { return detail::datetime::add_months_impl(t, n); }
inline std::int64_t add_quarters(std::int64_t t, std::int64_t n) {
  return (n > 100000 || n < -100000) ? time_invalid : detail::datetime::add_months_impl(t, n * 3);
}
inline std::int64_t add_years(std::int64_t t, std::int64_t n) {
  return (n > 20000 || n < -20000) ? time_invalid : detail::datetime::add_months_impl(t, n * 12);
}

inline double time_diff(std::int64_t t1, std::int64_t t2, std::string_view unit) {
  using namespace detail::datetime;
  if (t1 == time_invalid || t2 == time_invalid) return NaN;
  const Unit u = parse_unit(unit);
  if (u.kind != 1 && u.kind != 2) return NaN;
  const i64 step = u.kind == 2 ? 7 * ns_per_day : u.ns;
  return static_cast<double>(static_cast<i128>(t2) - static_cast<i128>(t1)) / static_cast<double>(step);
}
inline double seconds_between(std::int64_t t1, std::int64_t t2) { return time_diff(t1, t2, "s"); }
inline double minutes_between(std::int64_t t1, std::int64_t t2) { return time_diff(t1, t2, "min"); }
inline double hours_between(std::int64_t t1, std::int64_t t2) { return time_diff(t1, t2, "h"); }
inline double weeks_between(std::int64_t t1, std::int64_t t2) { return time_diff(t1, t2, "w"); }
inline std::int64_t months_between(std::int64_t t1, std::int64_t t2) {
  using namespace detail::datetime;
  if (t1 == time_invalid || t2 == time_invalid) return time_invalid;
  if (t1 > t2) {
    const i64 r = months_between(t2, t1);
    return r == time_invalid ? r : -r;
  }
  const Civil a = civil_from_days(days_of(t1)), b = civil_from_days(days_of(t2));
  i64 m = (b.y - a.y) * 12 + (b.m - a.m);
  const i64 x = add_months_impl(t1, m);
  if (x == kInvalid || x > t2) --m;
  return m;
}
inline std::int64_t years_between(std::int64_t t1, std::int64_t t2) {
  const std::int64_t m = months_between(t1, t2);
  return m == time_invalid ? m : m / 12;
}

inline std::int64_t floor_time(std::int64_t t, std::int64_t n, std::string_view unit) {
  return detail::datetime::grid_of(t, n, unit).floor;
}
inline std::int64_t ceil_time(std::int64_t t, std::int64_t n, std::string_view unit) {
  const auto g = detail::datetime::grid_of(t, n, unit);
  if (g.floor == time_invalid) return time_invalid;
  return g.floor == t ? t : g.next;
}
inline std::int64_t round_time(std::int64_t t, std::int64_t n, std::string_view unit) {
  using namespace detail::datetime;
  const Grid g = grid_of(t, n, unit);
  if (g.floor == kInvalid || g.floor == t) return g.floor;
  if (g.next == kInvalid) return kInvalid;
  const i128 below = static_cast<i128>(t) - g.floor, above = static_cast<i128>(g.next) - t;
  return below < above ? g.floor : g.next;
}

// =====================================================================================================================
// Unix time
// =====================================================================================================================

inline std::int64_t to_unix_seconds(std::int64_t t) { return t == time_invalid ? time_invalid : detail::datetime::floor_div(t, ns_per_sec); }
inline std::int64_t to_unix_ms(std::int64_t t) { return t == time_invalid ? time_invalid : detail::datetime::floor_div(t, 1'000'000); }
inline std::int64_t to_unix_us(std::int64_t t) { return t == time_invalid ? time_invalid : detail::datetime::floor_div(t, 1000); }
inline std::int64_t to_unix_ns(std::int64_t t) { return t; }
inline double unix_seconds_float(std::int64_t t) { return t == time_invalid ? NaN : static_cast<double>(t) / 1e9; }
inline std::int64_t from_unix_seconds(std::int64_t s) { return detail::datetime::mul_ns(s, ns_per_sec); }
inline std::int64_t from_unix_ms(std::int64_t ms) { return detail::datetime::mul_ns(ms, 1'000'000); }
inline std::int64_t from_unix_us(std::int64_t us) { return detail::datetime::mul_ns(us, 1000); }
inline std::int64_t from_unix_ns(std::int64_t ns) { return ns; }
inline std::int64_t from_unix_float(double s) {
  if (!(std::fabs(s) < 9.2e9)) return time_invalid;
  return static_cast<std::int64_t>(std::llround(s * 1e9));
}

// =====================================================================================================================
// Clock of day
// =====================================================================================================================

inline bool is_valid_clock(std::int64_t c) { return c >= 0 && c < ns_per_day; }
inline std::int64_t clock_of(std::int64_t t) { return t == time_invalid ? clock_invalid : detail::datetime::nod_of(t); }
inline std::int64_t clock_from_hms(std::int64_t h, std::int64_t m, double s) {
  if (h < 0 || h > 23 || m < 0 || m > 59 || !(s >= 0.0 && s < 60.0)) return clock_invalid;
  return (h * 60 + m) * ns_per_min + static_cast<std::int64_t>(std::llround(s * 1e9));
}
inline std::int64_t clock_hour(std::int64_t c) { return is_valid_clock(c) ? c / ns_per_hour : -1; }
inline std::int64_t clock_minute(std::int64_t c) { return is_valid_clock(c) ? (c / ns_per_min) % 60 : -1; }
inline std::int64_t clock_second(std::int64_t c) { return is_valid_clock(c) ? (c / ns_per_sec) % 60 : -1; }
inline double clock_to_seconds(std::int64_t c) { return is_valid_clock(c) ? static_cast<double>(c) / 1e9 : NaN; }
inline std::int64_t clock_from_seconds(double s) {
  if (!(s >= 0.0 && s < 86400.0)) return clock_invalid;
  const auto ns = static_cast<std::int64_t>(std::llround(s * 1e9));
  return ns >= ns_per_day ? ns_per_day - 1 : ns;
}
inline std::int64_t clock_add_seconds(std::int64_t c, double s) {
  using namespace detail::datetime;
  if (!is_valid_clock(c) || !(std::fabs(s) < 9e9)) return clock_invalid;
  return floor_mod(c + static_cast<i64>(std::llround(s * 1e9)) % ns_per_day, ns_per_day);
}
inline std::int64_t clock_add_minutes(std::int64_t c, double m) { return clock_add_seconds(c, m * 60.0); }
inline double clock_diff_seconds(std::int64_t c1, std::int64_t c2) {
  return (is_valid_clock(c1) && is_valid_clock(c2)) ? static_cast<double>(c2 - c1) / 1e9 : NaN;
}
inline double time_between_clocks(std::int64_t c1, std::int64_t c2) {
  if (!is_valid_clock(c1) || !is_valid_clock(c2)) return NaN;
  return static_cast<double>(detail::datetime::floor_mod(c2 - c1, ns_per_day)) / 1e9;
}
inline std::int64_t with_clock(std::int64_t t, std::int64_t c) {
  using namespace detail::datetime;
  if (t == time_invalid || !is_valid_clock(c)) return time_invalid;
  return compose(days_of(t), c);
}
inline double day_fraction(std::int64_t t) {
  return t == time_invalid ? NaN : static_cast<double>(detail::datetime::nod_of(t)) / static_cast<double>(ns_per_day);
}
inline std::int64_t clock_from_hhmmss(std::int64_t n) {
  if (n < 0 || n > 235959) return clock_invalid;
  return clock_from_hms(n / 10000, (n / 100) % 100, static_cast<double>(n % 100));
}
inline std::int64_t hhmmss(std::int64_t t) {
  if (t == time_invalid) return -1;
  return hour(t) * 10000 + minute(t) * 100 + second(t);
}
inline std::int64_t yyyymmdd(std::int64_t t) { return t == time_invalid ? -1 : year(t) * 10000 + month(t) * 100 + day(t); }
inline std::int64_t from_yyyymmdd(std::int64_t n) {
  if (n < 10101 || n > 99991231) return time_invalid;
  return make_time(n / 10000, (n / 100) % 100, n % 100, 0, 0, 0, 0);
}

// =====================================================================================================================
// Formatting
// =====================================================================================================================

inline std::string format_time(std::int64_t t, std::string_view fmt) {
  using namespace detail::datetime;
  if (t == time_invalid) return {};
  const i64 days = days_of(t), nod = nod_of(t);
  const Civil c = civil_from_days(days);
  const int wd = weekday_of_days(days);  // 0 = Monday
  const int hh = static_cast<int>(nod / ns_per_hour), mi = static_cast<int>((nod / ns_per_min) % 60),
            ss = static_cast<int>((nod / ns_per_sec) % 60);
  const i64 sub = nod % ns_per_sec;
  const i64 doy = day_of_year_of(c.y, c.m, c.d);
  std::string out;
  for (std::size_t i = 0; i < fmt.size(); ++i) {
    const char ch = fmt[i];
    if (ch != '%' || i + 1 >= fmt.size()) {
      out.push_back(ch);
      continue;
    }
    ++i;
    bool nopad = false;
    if (fmt[i] == '-' && i + 1 < fmt.size()) {
      nopad = true;
      ++i;
    }
    auto num = [&](i64 v, int w, char pad = '0') { put_num(out, v, nopad ? 0 : w, pad); };
    switch (fmt[i]) {
      case 'Y': num(c.y, 4); break;
      case 'y': num(floor_mod(c.y, 100), 2); break;
      case 'C': num(c.y / 100, 2); break;
      case 'm': num(c.m, 2); break;
      case 'd': num(c.d, 2); break;
      case 'e': num(c.d, 2, ' '); break;
      case 'H': num(hh, 2); break;
      case 'I': num(hh % 12 == 0 ? 12 : hh % 12, 2); break;
      case 'M': num(mi, 2); break;
      case 'S': num(ss, 2); break;
      case 'f': num(sub / 1000, 6); break;
      case 'L': num(sub / 1'000'000, 3); break;
      case 'N': num(sub, 9); break;
      case 'p': out += hh < 12 ? "AM" : "PM"; break;
      case 'A': out += kWeekdayNames[wd]; break;
      case 'a': out += std::string(kWeekdayNames[wd]).substr(0, 3); break;
      case 'B': out += kMonthNames[c.m - 1]; break;
      case 'b':
      case 'h': out += std::string(kMonthNames[c.m - 1]).substr(0, 3); break;
      case 'j': num(doy, 3); break;
      case 'u': num(wd + 1, 1); break;
      case 'w': num((wd + 1) % 7, 1); break;
      case 'U': num((doy - 1 + 7 - (wd + 1) % 7) / 7, 2); break;
      case 'W': num((doy - 1 + 7 - wd) / 7, 2); break;
      case 'V': num(iso_week_of_days(days).week, 2); break;
      case 'G': num(iso_week_of_days(days).year, 4); break;
      case 'g': num(floor_mod(iso_week_of_days(days).year, 100), 2); break;
      case 'q': num((c.m - 1) / 3 + 1, 1); break;
      case 'Z': out += "UTC"; break;
      case 'z': out += "+0000"; break;
      case 'F': put_num(out, c.y, 4, '0'); out.push_back('-'); put_num(out, c.m, 2, '0'); out.push_back('-'); put_num(out, c.d, 2, '0'); break;
      case 'T': put_num(out, hh, 2, '0'); out.push_back(':'); put_num(out, mi, 2, '0'); out.push_back(':'); put_num(out, ss, 2, '0'); break;
      case 'R': put_num(out, hh, 2, '0'); out.push_back(':'); put_num(out, mi, 2, '0'); break;
      case 'D': put_num(out, c.m, 2, '0'); out.push_back('/'); put_num(out, c.d, 2, '0'); out.push_back('/'); put_num(out, floor_mod(c.y, 100), 2, '0'); break;
      case 's': put_num(out, floor_div(t, ns_per_sec), 0, '0'); break;
      case 'n': out.push_back('\n'); break;
      case 't': out.push_back('\t'); break;
      case '%': out.push_back('%'); break;
      default: out.push_back('%'); out.push_back(fmt[i]); break;
    }
  }
  return out;
}

inline std::string format_iso(std::int64_t t) {
  using namespace detail::datetime;
  if (t == time_invalid) return {};
  std::string s = format_time(t, "%Y-%m-%dT%H:%M:%S");
  const i64 sub = nod_of(t) % ns_per_sec;
  if (sub != 0) {
    s.push_back('.');
    std::string f = format_time(t, "%N");
    if (sub % 1'000'000 == 0) f.resize(3);
    else if (sub % 1000 == 0) f.resize(6);
    s += f;
  }
  s.push_back('Z');
  return s;
}
inline std::string format_date(std::int64_t t) { return format_time(t, "%Y-%m-%d"); }
inline std::string format_clock(std::int64_t c) {
  if (!is_valid_clock(c)) return {};
  std::string s = format_iso(c);  // "1970-01-01THH:MM:SS[.fff]Z"
  return s.substr(11, s.size() - 12);
}

// =====================================================================================================================
// Parsing
// =====================================================================================================================

namespace detail::datetime {
struct Scan {
  std::string_view s;
  std::size_t i = 0;
  bool end() const { return i >= s.size(); }
  char peek() const { return i < s.size() ? s[i] : '\0'; }
  bool num(int min_digits, int max_digits, i64& out) {
    int n = 0;
    i64 v = 0;
    while (i < s.size() && is_digit(s[i]) && n < max_digits) {
      v = v * 10 + (s[i] - '0');
      ++i;
      ++n;
    }
    out = v;
    return n >= min_digits;
  }
  // fractional seconds after the separator: 1..9 significant digits (extra digits are truncated)
  bool fraction(i64& ns) {
    int n = 0;
    i64 v = 0;
    while (i < s.size() && is_digit(s[i])) {
      if (n < 9) v = v * 10 + (s[i] - '0');
      ++n;
      ++i;
    }
    if (n == 0) return false;
    for (int k = std::min(n, 9); k < 9; ++k) v *= 10;
    ns = v;
    return true;
  }
  void skip_spaces() {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
  }
  bool word(const char* w) {  // case-insensitive literal
    std::size_t k = 0;
    while (w[k]) {
      if (i + k >= s.size() || lower(s[i + k]) != w[k]) return false;
      ++k;
    }
    i += k;
    return true;
  }
};
// "+HH", "+HHMM", "+HH:MM" (sign required) -> seconds east of UTC
inline bool scan_offset(Scan& sc, i64& off) {
  const char sg = sc.peek();
  if (sg != '+' && sg != '-') return false;
  ++sc.i;
  i64 h = 0, m = 0;
  if (!sc.num(2, 2, h)) return false;
  if (sc.peek() == ':') {
    ++sc.i;
    if (!sc.num(2, 2, m)) return false;
  } else if (is_digit(sc.peek())) {
    if (!sc.num(2, 2, m)) return false;
  }
  if (h > 23 || m > 59) return false;
  off = (sg == '-' ? -1 : 1) * (h * 3600 + m * 60);
  return true;
}
}  // namespace detail::datetime

inline std::int64_t parse_iso(std::string_view text) {
  using namespace detail::datetime;
  Scan sc{trim(text)};
  i64 y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0, ns = 0, off = 0;
  if (!sc.num(4, 4, y)) return time_invalid;
  const char sep = (sc.peek() == '-' || sc.peek() == '/') ? sc.peek() : '\0';
  if (sep) {
    ++sc.i;
    if (!sc.num(2, 2, mo) || sc.peek() != sep) return time_invalid;
    ++sc.i;
    if (!sc.num(2, 2, d)) return time_invalid;
  } else if (!sc.num(2, 2, mo) || !sc.num(2, 2, d)) {
    return time_invalid;
  }
  if (!sc.end() && (sc.peek() == 'T' || sc.peek() == 't' || sc.peek() == ' ')) {
    ++sc.i;
    if (!sc.num(2, 2, h)) return time_invalid;
    bool has_sec = false;
    if (sc.peek() == ':') {
      ++sc.i;
      if (!sc.num(2, 2, mi)) return time_invalid;
      if (sc.peek() == ':') {
        ++sc.i;
        if (!sc.num(2, 2, s)) return time_invalid;
        has_sec = true;
      }
    } else if (is_digit(sc.peek())) {  // compact HHMM[SS]
      if (!sc.num(2, 2, mi)) return time_invalid;
      if (is_digit(sc.peek())) {
        if (!sc.num(2, 2, s)) return time_invalid;
        has_sec = true;
      }
    }
    if (has_sec && (sc.peek() == '.' || sc.peek() == ',')) {
      ++sc.i;
      if (!sc.fraction(ns)) return time_invalid;
    }
    sc.skip_spaces();
    if (!sc.end()) {
      if (sc.peek() == 'Z' || sc.peek() == 'z') ++sc.i;
      else if (sc.word("utc") || sc.word("gmt")) {
        if (sc.peek() == '+' || sc.peek() == '-') {
          if (!scan_offset(sc, off)) return time_invalid;
        }
      } else if (!scan_offset(sc, off)) {
        return time_invalid;
      }
    }
  }
  if (!sc.end()) return time_invalid;
  const i64 t = make_time(y, mo, d, h, mi, s, ns);
  return t == time_invalid ? t : add_ns(t, mul_ns(-off, ns_per_sec));
}

inline std::int64_t parse_clock(std::string_view text) {
  using namespace detail::datetime;
  Scan sc{trim(text)};
  i64 h = 0, m = 0, s = 0, ns = 0;
  if (!sc.num(1, 2, h) || sc.peek() != ':') return clock_invalid;
  ++sc.i;
  if (!sc.num(2, 2, m)) return clock_invalid;
  if (sc.peek() == ':') {
    ++sc.i;
    if (!sc.num(2, 2, s)) return clock_invalid;
    if (sc.peek() == '.' || sc.peek() == ',') {
      ++sc.i;
      if (!sc.fraction(ns)) return clock_invalid;
    }
  }
  sc.skip_spaces();
  if (sc.word("pm")) {
    if (h < 1 || h > 12) return clock_invalid;
    h = h % 12 + 12;
  } else if (sc.word("am")) {
    if (h < 1 || h > 12) return clock_invalid;
    h = h % 12;
  }
  if (!sc.end() || h > 23 || m > 59 || s > 59) return clock_invalid;
  return ((h * 60 + m) * 60 + s) * ns_per_sec + ns;
}

// strptime subset. Unset year/month/day default to 1970/1/1. Whole input must be consumed.
inline std::int64_t parse_time(std::string_view text, std::string_view fmt) {
  using namespace detail::datetime;
  Scan sc{trim(text)};
  i64 y = 1970, mo = 1, d = 1, h = 0, mi = 0, s = 0, ns = 0, off = 0, doy = -1, unix_s = 0;
  bool have_unix = false, have_md = false, pm = false, am = false, hour12 = false;
  auto name_match = [&](const char* const* names, int count, bool allow_abbrev, i64& idx) {
    int best = -1;
    std::size_t best_len = 0;
    for (int k = 0; k < count; ++k) {
      std::string full = to_lower(names[k]);
      for (std::size_t len : {full.size(), std::size_t(3)}) {
        if (len == 3 && !allow_abbrev) continue;
        if (len <= sc.s.size() - sc.i && to_lower(sc.s.substr(sc.i, len)) == full.substr(0, len) && len > best_len) {
          best = k;
          best_len = len;
        }
      }
    }
    if (best < 0) return false;
    sc.i += best_len;
    idx = best;
    return true;
  };
  for (std::size_t k = 0; k < fmt.size(); ++k) {
    const char fc = fmt[k];
    if (fc == ' ' || fc == '\t') {
      sc.skip_spaces();
      continue;
    }
    if (fc != '%' || k + 1 >= fmt.size()) {
      if (sc.peek() != fc || sc.end()) return time_invalid;
      ++sc.i;
      continue;
    }
    ++k;
    i64 tmp = 0;
    switch (fmt[k]) {
      case 'Y': if (!sc.num(4, 4, y)) return time_invalid; break;
      case 'y': if (!sc.num(2, 2, tmp)) return time_invalid; y = tmp >= 69 ? 1900 + tmp : 2000 + tmp; break;
      case 'm': if (!sc.num(1, 2, mo)) return time_invalid; have_md = true; break;
      case 'd':
      case 'e': sc.skip_spaces(); if (!sc.num(1, 2, d)) return time_invalid; have_md = true; break;
      case 'H': if (!sc.num(1, 2, h)) return time_invalid; break;
      case 'I': if (!sc.num(1, 2, h)) return time_invalid; hour12 = true; break;
      case 'M': if (!sc.num(1, 2, mi)) return time_invalid; break;
      case 'S': if (!sc.num(1, 2, s)) return time_invalid; break;
      case 'f':
      case 'N': if (!sc.fraction(ns)) return time_invalid; break;
      case 'j': if (!sc.num(1, 3, doy)) return time_invalid; break;
      case 'p':
        if (sc.word("pm")) pm = true;
        else if (sc.word("am")) am = true;
        else return time_invalid;
        break;
      case 'b':
      case 'h': if (!name_match(kMonthNames, 12, true, tmp)) return time_invalid; mo = tmp + 1; have_md = true; break;
      case 'B': if (!name_match(kMonthNames, 12, true, tmp)) return time_invalid; mo = tmp + 1; have_md = true; break;
      case 'a':
      case 'A': if (!name_match(kWeekdayNames, 7, true, tmp)) return time_invalid; break;  // weekday name is accepted and ignored
      case 'z':
        if (sc.peek() == 'Z' || sc.peek() == 'z') ++sc.i;
        else if (!scan_offset(sc, off)) return time_invalid;
        break;
      case 'Z': while (!sc.end() && ((sc.peek() >= 'A' && sc.peek() <= 'Z') || (sc.peek() >= 'a' && sc.peek() <= 'z'))) ++sc.i; break;
      case 's': {
        bool neg = false;
        if (sc.peek() == '-') { neg = true; ++sc.i; }
        if (!sc.num(1, 18, unix_s)) return time_invalid;
        if (neg) unix_s = -unix_s;
        have_unix = true;
        break;
      }
      case 'F':
        if (!sc.num(4, 4, y) || sc.peek() != '-') return time_invalid;
        ++sc.i;
        if (!sc.num(2, 2, mo) || sc.peek() != '-') return time_invalid;
        ++sc.i;
        if (!sc.num(2, 2, d)) return time_invalid;
        have_md = true;
        break;
      case 'T':
        if (!sc.num(1, 2, h) || sc.peek() != ':') return time_invalid;
        ++sc.i;
        if (!sc.num(2, 2, mi) || sc.peek() != ':') return time_invalid;
        ++sc.i;
        if (!sc.num(2, 2, s)) return time_invalid;
        break;
      case 'R':
        if (!sc.num(1, 2, h) || sc.peek() != ':') return time_invalid;
        ++sc.i;
        if (!sc.num(2, 2, mi)) return time_invalid;
        break;
      case 'D':
        if (!sc.num(1, 2, mo) || sc.peek() != '/') return time_invalid;
        ++sc.i;
        if (!sc.num(1, 2, d) || sc.peek() != '/') return time_invalid;
        ++sc.i;
        if (!sc.num(2, 2, tmp)) return time_invalid;
        y = tmp >= 69 ? 1900 + tmp : 2000 + tmp;
        have_md = true;
        break;
      case '%': if (sc.peek() != '%') return time_invalid; ++sc.i; break;
      default: return time_invalid;
    }
  }
  if (!sc.end()) return time_invalid;
  if (have_unix) return from_unix_seconds(unix_s);
  if (hour12) {
    if (h < 1 || h > 12) return time_invalid;
    h = h % 12 + (pm ? 12 : 0);
    (void)am;
  } else if (pm || am) {
    if (h > 12) return time_invalid;
    if (pm && h < 12) h += 12;
    if (am && h == 12) h = 0;
  }
  if (doy >= 0 && !have_md) {
    if (doy < 1 || doy > (is_leap(y) ? 366 : 365)) return time_invalid;
    const Civil c = civil_from_days(days_from_civil(y, 1, 1) + doy - 1);
    mo = c.m;
    d = c.d;
  }
  const std::int64_t t = make_time(y, mo, d, h, mi, s, ns);
  return t == time_invalid ? t : add_ns(t, mul_ns(-off, ns_per_sec));
}

// =====================================================================================================================
// Sessions
// =====================================================================================================================

// True when the UTC clock of `t` lies in [start, end). start > end wraps midnight; start == end means all day.
inline bool in_session(std::int64_t t, std::int64_t start, std::int64_t end) {
  if (t == time_invalid || !is_valid_clock(start) || !is_valid_clock(end)) return false;
  const std::int64_t c = clock_of(t);
  if (start == end) return true;
  return start < end ? (c >= start && c < end) : (c >= start || c < end);
}

// =====================================================================================================================
// Time zones
// =====================================================================================================================

inline std::int64_t to_zone(std::int64_t t, std::string_view zone) {
  return detail::datetime::to_zone_impl(t, detail::datetime::resolve_zone(zone));
}
inline std::int64_t from_zone(std::int64_t local, std::string_view zone) {
  return detail::datetime::from_zone_impl(local, detail::datetime::resolve_zone(zone));
}
inline std::int64_t convert_zone(std::int64_t local, std::string_view from, std::string_view to) {
  const std::int64_t utc = from_zone(local, from);
  return utc == time_invalid ? time_invalid : to_zone(utc, to);
}
inline std::int64_t utc_offset_seconds(std::int64_t t, std::string_view zone) {
  using namespace detail::datetime;
  const ZoneR z = resolve_zone(zone);
  if (t == time_invalid || !z.ok) return time_invalid;
  return offset_at(z, floor_div(t, ns_per_sec));
}
inline bool is_dst(std::int64_t t, std::string_view zone) {
  using namespace detail::datetime;
  const ZoneR z = resolve_zone(zone);
  return t != time_invalid && z.ok && is_dst_at(z, floor_div(t, ns_per_sec));
}
inline std::string zone_abbrev(std::int64_t t, std::string_view zone) {
  using namespace detail::datetime;
  const ZoneR z = resolve_zone(zone);
  if (t == time_invalid || !z.ok) return {};
  return abbrev_of(z, is_dst_at(z, floor_div(t, ns_per_sec)));
}
inline bool is_valid_zone(std::string_view zone) { return detail::datetime::resolve_zone(zone).ok; }
inline std::int64_t to_zone_offset(std::int64_t t, std::int64_t offset_seconds) {
  using namespace detail::datetime;
  if (offset_seconds < -86400 || offset_seconds > 86400) return time_invalid;
  return add_ns(t, mul_ns(offset_seconds, ns_per_sec));
}
inline std::int64_t from_zone_offset(std::int64_t local, std::int64_t offset_seconds) {
  using namespace detail::datetime;
  if (offset_seconds < -86400 || offset_seconds > 86400) return time_invalid;
  return add_ns(local, mul_ns(-offset_seconds, ns_per_sec));
}

inline std::int64_t to_new_york(std::int64_t t) { return to_zone(t, "America/New_York"); }
inline std::int64_t from_new_york(std::int64_t local) { return from_zone(local, "America/New_York"); }
inline std::int64_t to_chicago(std::int64_t t) { return to_zone(t, "America/Chicago"); }
inline std::int64_t from_chicago(std::int64_t local) { return from_zone(local, "America/Chicago"); }
inline std::int64_t to_los_angeles(std::int64_t t) { return to_zone(t, "America/Los_Angeles"); }
inline std::int64_t from_los_angeles(std::int64_t local) { return from_zone(local, "America/Los_Angeles"); }
inline std::int64_t to_london(std::int64_t t) { return to_zone(t, "Europe/London"); }
inline std::int64_t from_london(std::int64_t local) { return from_zone(local, "Europe/London"); }
inline std::int64_t to_berlin(std::int64_t t) { return to_zone(t, "Europe/Berlin"); }
inline std::int64_t from_berlin(std::int64_t local) { return from_zone(local, "Europe/Berlin"); }
inline std::int64_t to_tokyo(std::int64_t t) { return to_zone(t, "Asia/Tokyo"); }
inline std::int64_t from_tokyo(std::int64_t local) { return from_zone(local, "Asia/Tokyo"); }
inline std::int64_t to_hong_kong(std::int64_t t) { return to_zone(t, "Asia/Hong_Kong"); }
inline std::int64_t from_hong_kong(std::int64_t local) { return from_zone(local, "Asia/Hong_Kong"); }
inline std::int64_t to_singapore(std::int64_t t) { return to_zone(t, "Asia/Singapore"); }
inline std::int64_t from_singapore(std::int64_t local) { return from_zone(local, "Asia/Singapore"); }
inline std::int64_t to_sydney(std::int64_t t) { return to_zone(t, "Australia/Sydney"); }
inline std::int64_t from_sydney(std::int64_t local) { return from_zone(local, "Australia/Sydney"); }

// In-session test on the wall clock of a zone.
inline bool in_session_zone(std::int64_t t, std::int64_t start, std::int64_t end, std::string_view zone) {
  const std::int64_t local = to_zone(t, zone);
  return local != time_invalid && in_session(local, start, end);
}
// Monday-Friday 09:30 <= New York wall clock < 16:00. Holidays and early closes are ignored (see is_us_rth in calendar).
inline bool in_us_rth_hours(std::int64_t t) {
  const std::int64_t local = to_new_york(t);
  if (local == time_invalid || weekday(local) >= 5) return false;
  const std::int64_t c = clock_of(local);
  return c >= 9 * ns_per_hour + 30 * ns_per_min && c < 16 * ns_per_hour;
}
// Trading-day label: midnight UTC of the date whose session contains `t`, where each local day rolls over at `rollover`.
inline std::int64_t session_day(std::int64_t t, std::int64_t utc_offset_sec, std::int64_t rollover) {
  using namespace detail::datetime;
  if (t == time_invalid || !is_valid_clock(rollover) || utc_offset_sec < -86400 || utc_offset_sec > 86400) return time_invalid;
  const i64 local = add_ns(t, mul_ns(utc_offset_sec, ns_per_sec));
  if (local == kInvalid) return kInvalid;
  return compose(days_of(local) + (nod_of(local) >= rollover ? 1 : 0), 0);
}
// CME Globex trading day: the session opens 18:00 New York time the evening before; weekend labels roll to Monday.
inline std::int64_t globex_trading_day(std::int64_t t) {
  using namespace detail::datetime;
  if (t == time_invalid) return time_invalid;
  const i64 local = to_new_york(t);
  if (local == kInvalid) return kInvalid;
  i64 d = days_of(local) + (nod_of(local) >= 18 * ns_per_hour ? 1 : 0);
  const int wd = weekday_of_days(d);
  if (wd == 5) d += 2;
  else if (wd == 6) d += 1;
  return compose(d, 0);
}

// =====================================================================================================================
// Misc
// =====================================================================================================================

inline std::int64_t next_weekday(std::int64_t t, std::int64_t wd) {
  if (t == time_invalid || wd < 0 || wd > 6) return time_invalid;
  const std::int64_t delta = (wd - weekday(t) + 6) % 7 + 1;  // 1..7, strictly after
  return add_days(t, static_cast<double>(delta));
}
inline std::int64_t prev_weekday(std::int64_t t, std::int64_t wd) {
  if (t == time_invalid || wd < 0 || wd > 6) return time_invalid;
  const std::int64_t delta = (weekday(t) - wd + 6) % 7 + 1;  // 1..7, strictly before
  return add_days(t, -static_cast<double>(delta));
}
inline std::int64_t weekday_from_name(std::string_view name) {
  using namespace detail::datetime;
  const std::string l = to_lower(trim(name));
  if (l.size() < 3) return -1;
  for (int k = 0; k < 7; ++k) {
    const std::string full = to_lower(kWeekdayNames[k]);
    if (l == full || l == full.substr(0, 3) || (l == "tues" && k == 1) || (l == "wednes" && k == 2) || (l == "thur" && k == 3) ||
        (l == "thurs" && k == 3))
      return k;
  }
  return -1;
}
inline std::int64_t month_from_name(std::string_view name) {
  using namespace detail::datetime;
  const std::string l = to_lower(trim(name));
  if (l.size() < 3) return -1;
  for (int k = 0; k < 12; ++k) {
    const std::string full = to_lower(kMonthNames[k]);
    if (l == full || l == full.substr(0, 3) || (l == "sept" && k == 8)) return k + 1;
  }
  return -1;
}
inline std::int64_t min_time(std::int64_t a, std::int64_t b) { return (a == time_invalid || b == time_invalid) ? time_invalid : std::min(a, b); }
inline std::int64_t max_time(std::int64_t a, std::int64_t b) { return (a == time_invalid || b == time_invalid) ? time_invalid : std::max(a, b); }
inline double fractional_year(std::int64_t t) {
  using namespace detail::datetime;
  if (t == time_invalid) return NaN;
  const i64 y = year(t);
  const i64 a = compose(days_from_civil(y, 1, 1), 0), b = compose(days_from_civil(y + 1, 1, 1), 0);
  if (a == kInvalid || b == kInvalid) return NaN;
  return static_cast<double>(y) + static_cast<double>(t - a) / static_cast<double>(b - a);
}

// Duration text such as "1d 2h 3m 4.5s". Rounds to milliseconds. NaN or infinity gives "".
inline std::string format_duration(double seconds) {
  using namespace detail::datetime;
  if (!(std::fabs(seconds) < 9e15)) return {};
  const bool neg = seconds < 0;
  const i64 total_ms = static_cast<i64>(std::llround(std::fabs(seconds) * 1000.0));
  const i64 d = total_ms / 86'400'000, h = (total_ms / 3'600'000) % 24, m = (total_ms / 60'000) % 60, s = (total_ms / 1000) % 60,
            ms = total_ms % 1000;
  std::string out;
  auto part = [&](i64 v, const char* unit) {
    if (!out.empty()) out.push_back(' ');
    out += std::to_string(v);
    out += unit;
  };
  if (d) part(d, "d");
  if (h) part(h, "h");
  if (m) part(m, "m");
  if (s || ms || out.empty()) {
    if (!out.empty()) out.push_back(' ');
    out += std::to_string(s);
    if (ms) {
      std::string f = std::to_string(ms + 1000).substr(1);
      while (f.back() == '0') f.pop_back();
      out += "." + f;
    }
    out += "s";
  }
  return neg ? "-" + out : out;
}
// Parses "1h30m", "90 minutes", "2d 3h", "1.5h", "250ms", "01:30:00", "05:30" (MM:SS) into seconds. Invalid -> NaN.
inline double parse_duration(std::string_view text) {
  using namespace detail::datetime;
  Scan sc{trim(text)};
  bool neg = false;
  if (sc.peek() == '-' || sc.peek() == '+') {
    neg = sc.peek() == '-';
    ++sc.i;
  }
  if (sc.end()) return NaN;
  const auto read_dec = [&](double& v) {
    const std::size_t start = sc.i;
    i64 whole = 0;
    if (!sc.num(0, 18, whole)) return false;
    v = static_cast<double>(whole);
    bool any = sc.i > start;
    if (sc.peek() == '.') {
      ++sc.i;
      double scale = 0.1;
      while (is_digit(sc.peek())) {
        v += (sc.peek() - '0') * scale;
        scale *= 0.1;
        ++sc.i;
        any = true;
      }
    }
    return any;
  };
  double total = 0;
  if (sc.s.find(':') != std::string_view::npos) {
    std::vector<double> f;
    for (;;) {
      double v = 0;
      if (!read_dec(v)) return NaN;
      f.push_back(v);
      if (sc.peek() == ':') {
        ++sc.i;
        continue;
      }
      break;
    }
    if (!sc.end() || f.size() < 2 || f.size() > 3) return NaN;
    total = f.size() == 3 ? f[0] * 3600 + f[1] * 60 + f[2] : f[0] * 60 + f[1];
  } else {
    int tokens = 0;
    for (;;) {
      while (sc.peek() == ' ' || sc.peek() == ',' || sc.peek() == '\t') ++sc.i;
      if (sc.end()) break;
      double v = 0;
      if (!read_dec(v)) return NaN;
      sc.skip_spaces();
      const std::size_t u0 = sc.i;
      while ((sc.peek() >= 'a' && sc.peek() <= 'z') || (sc.peek() >= 'A' && sc.peek() <= 'Z')) ++sc.i;
      const std::string_view unit = sc.s.substr(u0, sc.i - u0);
      ++tokens;
      if (unit.empty()) {
        if (tokens != 1 || !sc.end()) return NaN;
        total = v;
        break;
      }
      const Unit u = (unit == "m" || unit == "M") ? Unit{1, ns_per_min} : parse_unit(unit);
      if (u.kind != 1 && u.kind != 2) return NaN;
      total += v * static_cast<double>(u.kind == 2 ? 7 * ns_per_day : u.ns) / 1e9;
    }
    if (tokens == 0) return NaN;
  }
  return neg ? -total : total;
}

}  // namespace scrub::math

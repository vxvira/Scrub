// Calendar functions: business days, rule-based holidays (US federal, NYSE, CME equity-lite, UK bank), Easter, option and
// futures expiry dates, day-count conventions, ISO weeks, Julian/Excel dates, fiscal years, DST transition dates.
// All "date" arguments and results are `time` values; date semantics use the UTC calendar date of the argument and
// dates come back at 00:00 UTC. Convert with to_zone(...) first to use a local date. Invalid input gives time_invalid.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "datetime.hpp"

namespace scrub::math {

namespace detail::calendar {

namespace dt = scrub::math::detail::datetime;
using i64 = std::int64_t;
inline constexpr i64 kInvalid = dt::kInvalid;

inline i64 midnight(i64 days) noexcept { return dt::compose(days, 0); }
inline int wd_of(i64 days) noexcept { return dt::weekday_of_days(days); }  // 0 = Monday
inline bool is_weekend_days(i64 days) noexcept { return wd_of(days) >= 5; }

// Anonymous Gregorian algorithm (Meeus/Jones/Butcher): Easter Sunday as days since epoch.
inline i64 easter_days(i64 y) noexcept {
  const i64 a = y % 19, b = y / 100, c = y % 100, d = b / 4, e = b % 4, f = (b + 8) / 25, g = (b - f + 1) / 3;
  const i64 h = (19 * a + b - d - g + 15) % 30, i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7;
  const i64 m = (a + 11 * h + 22 * l) / 451;
  const i64 month = (h + l - 7 * m + 114) / 31, day = ((h + l - 7 * m + 114) % 31) + 1;
  return dt::days_from_civil(y, static_cast<int>(month), static_cast<int>(day));
}
// Orthodox Easter: Julian computus, then the Julian date is converted to the Gregorian calendar.
inline i64 orthodox_easter_days(i64 y) noexcept {
  const i64 a = y % 4, b = y % 7, c = y % 19, d = (19 * c + 15) % 30, e = (2 * a + 4 * b - d + 34) % 7;
  const i64 month = (d + e + 114) / 31, day = ((d + e + 114) % 31) + 1;
  const i64 cy = month <= 2 ? y - 1 : y;
  return dt::days_from_civil(y, static_cast<int>(month), static_cast<int>(day)) + (cy / 100 - cy / 400 - 2);
}

// Saturday -> Friday, Sunday -> Monday.
inline i64 observed(i64 days) noexcept {
  const int w = wd_of(days);
  return w == 5 ? days - 1 : (w == 6 ? days + 1 : days);
}
inline i64 nth_wd(i64 y, int m, int wd, int n) noexcept { return dt::nth_weekday_days(y, m, wd, n); }

struct Hol {
  i64 days;
  const char* name;
};
struct HolList {
  std::array<Hol, 24> a{};
  int n = 0;
  void add(i64 d, const char* name) {
    if (n < 24) a[static_cast<std::size_t>(n++)] = {d, name};
  }
  const char* find(i64 d) const {
    for (int i = 0; i < n; ++i)
      if (a[static_cast<std::size_t>(i)].days == d) return a[static_cast<std::size_t>(i)].name;
    return nullptr;
  }
};

inline HolList us_federal(i64 y) {
  HolList L;
  const i64 j1 = dt::days_from_civil(y, 1, 1);
  if (wd_of(j1) == 6) L.add(j1 + 1, "New Year's Day");
  else if (wd_of(j1) != 5) L.add(j1, "New Year's Day");
  const i64 jn = dt::days_from_civil(y + 1, 1, 1);
  if (wd_of(jn) == 5) L.add(jn - 1, "New Year's Day");
  if (y >= 1986) L.add(nth_wd(y, 1, 0, 3), "Martin Luther King Jr. Day");
  if (y >= 1971) L.add(nth_wd(y, 2, 0, 3), "Washington's Birthday");
  if (y >= 1971) L.add(nth_wd(y, 5, 0, -1), "Memorial Day");
  if (y >= 2021) L.add(observed(dt::days_from_civil(y, 6, 19)), "Juneteenth National Independence Day");
  L.add(observed(dt::days_from_civil(y, 7, 4)), "Independence Day");
  L.add(nth_wd(y, 9, 0, 1), "Labor Day");
  if (y >= 1971) L.add(nth_wd(y, 10, 0, 2), "Columbus Day");
  if (y >= 1978) L.add(observed(dt::days_from_civil(y, 11, 11)), "Veterans Day");
  L.add(nth_wd(y, 11, 3, 4), "Thanksgiving Day");
  L.add(observed(dt::days_from_civil(y, 12, 25)), "Christmas Day");
  return L;
}

struct Special {
  int y, m, d;
  const char* name;
};
// Unscheduled full-day NYSE closures (mourning days, 9/11, storms, blackouts).
inline constexpr Special kNyseSpecial[] = {
    {1977, 7, 14, "New York City blackout"},
    {1985, 9, 27, "Hurricane Gloria"},
    {1994, 4, 27, "National Day of Mourning (Richard Nixon)"},
    {2001, 9, 11, "September 11 attacks"},
    {2001, 9, 12, "September 11 attacks"},
    {2001, 9, 13, "September 11 attacks"},
    {2001, 9, 14, "September 11 attacks"},
    {2004, 6, 11, "National Day of Mourning (Ronald Reagan)"},
    {2007, 1, 2, "National Day of Mourning (Gerald Ford)"},
    {2012, 10, 29, "Hurricane Sandy"},
    {2012, 10, 30, "Hurricane Sandy"},
    {2018, 12, 5, "National Day of Mourning (George H. W. Bush)"},
    {2025, 1, 9, "National Day of Mourning (Jimmy Carter)"},
};

inline HolList nyse_regular(i64 y) {
  HolList L;
  const i64 j1 = dt::days_from_civil(y, 1, 1);
  if (wd_of(j1) == 6) L.add(j1 + 1, "New Year's Day");
  else if (wd_of(j1) != 5) L.add(j1, "New Year's Day");  // a Saturday Jan 1 is not observed on Friday Dec 31
  if (y >= 1998) L.add(nth_wd(y, 1, 0, 3), "Martin Luther King Jr. Day");
  L.add(nth_wd(y, 2, 0, 3), "Washington's Birthday");
  L.add(easter_days(y) - 2, "Good Friday");
  L.add(nth_wd(y, 5, 0, -1), "Memorial Day");
  if (y >= 2022) L.add(observed(dt::days_from_civil(y, 6, 19)), "Juneteenth National Independence Day");
  L.add(observed(dt::days_from_civil(y, 7, 4)), "Independence Day");
  L.add(nth_wd(y, 9, 0, 1), "Labor Day");
  L.add(nth_wd(y, 11, 3, 4), "Thanksgiving Day");
  L.add(observed(dt::days_from_civil(y, 12, 25)), "Christmas Day");
  return L;
}
inline HolList nyse_all(i64 y) {
  HolList L = nyse_regular(y);
  for (const auto& s : kNyseSpecial)
    if (s.y == y) L.add(dt::days_from_civil(y, s.m, s.d), s.name);
  return L;
}

inline HolList uk_bank(i64 y) {
  HolList L;
  const i64 j1 = dt::days_from_civil(y, 1, 1);
  const int w = wd_of(j1);
  L.add(w == 5 ? j1 + 2 : (w == 6 ? j1 + 1 : j1), "New Year's Day");
  const i64 e = easter_days(y);
  L.add(e - 2, "Good Friday");
  L.add(e + 1, "Easter Monday");
  if (y >= 1978) {
    if (y == 1995) L.add(dt::days_from_civil(1995, 5, 8), "Early May bank holiday (VE Day)");
    else if (y == 2020) L.add(dt::days_from_civil(2020, 5, 8), "Early May bank holiday (VE Day)");
    else L.add(nth_wd(y, 5, 0, 1), "Early May bank holiday");
  }
  if (y == 2002) {
    L.add(dt::days_from_civil(2002, 6, 3), "Spring bank holiday");
    L.add(dt::days_from_civil(2002, 6, 4), "Golden Jubilee");
  } else if (y == 2012) {
    L.add(dt::days_from_civil(2012, 6, 4), "Spring bank holiday");
    L.add(dt::days_from_civil(2012, 6, 5), "Diamond Jubilee");
  } else if (y == 2022) {
    L.add(dt::days_from_civil(2022, 6, 2), "Spring bank holiday");
    L.add(dt::days_from_civil(2022, 6, 3), "Platinum Jubilee");
  } else if (y >= 1971) {
    L.add(nth_wd(y, 5, 0, -1), "Spring bank holiday");
  }
  if (y >= 1971) L.add(nth_wd(y, 8, 0, -1), "Summer bank holiday");
  if (y == 2011) L.add(dt::days_from_civil(2011, 4, 29), "Royal wedding");
  if (y == 2022) L.add(dt::days_from_civil(2022, 9, 19), "State funeral of Queen Elizabeth II");
  if (y == 2023) L.add(dt::days_from_civil(2023, 5, 8), "Coronation of King Charles III");
  const i64 xmas = dt::days_from_civil(y, 12, 25);
  const int wx = wd_of(xmas);
  L.add(wx >= 5 ? dt::days_from_civil(y, 12, 27) : xmas, "Christmas Day");
  const i64 box = dt::days_from_civil(y, 12, 26);
  const int wb = wd_of(box);
  L.add(wb >= 5 ? dt::days_from_civil(y, 12, 28) : box, "Boxing Day");
  return L;
}

enum Cal { kBad = 0, kNone = 1, kUs = 2, kNyse = 3, kCme = 4, kUk = 5 };
inline int cal_id(std::string_view s) {
  std::string l;
  for (char c : dt::trim(s)) {
    if (c == ' ' || c == '_' || c == '-') continue;
    l.push_back(dt::lower(c));
  }
  if (l == "none" || l == "weekends" || l == "weekend" || l == "business") return kNone;
  if (l == "us" || l == "usa" || l == "usfederal" || l == "federal") return kUs;
  if (l == "nyse" || l == "usmarket" || l == "usmarkets" || l == "nasdaq" || l == "us_market" || l == "equities") return kNyse;
  if (l == "cme" || l == "cmeequity" || l == "globex") return kCme;
  if (l == "uk" || l == "gb" || l == "ukbank" || l == "lse" || l == "england") return kUk;
  return kBad;
}
inline const char* holiday_of_days(i64 days, int cal) {
  if (cal == kNone || cal == kBad) return nullptr;
  const i64 y = dt::civil_from_days(days).y;
  switch (cal) {
    case kUs: return us_federal(y).find(days);
    case kNyse: return nyse_all(y).find(days);
    case kCme: return nyse_regular(y).find(days);
    case kUk: return uk_bank(y).find(days);
    default: return nullptr;
  }
}
inline bool is_trading_days(i64 days, int cal) { return !is_weekend_days(days) && holiday_of_days(days, cal) == nullptr; }

// Stepping n trading days (n != 0) from `days`; returns days or kInvalid when |n| is unreasonably large.
inline i64 step_days(i64 days, i64 n, int cal) {
  if (n > 400000 || n < -400000) return kInvalid;
  if (cal == kNone) {  // closed form for weekends-only
    if (n == 0) return days;
    i64 d = days;
    int w = wd_of(d);
    if (w >= 5) d = n > 0 ? d - (w - 4) : d + (7 - w);  // snap to Friday (forward) or Monday (backward)
    w = wd_of(d);
    const i64 total = w + n;
    return d - w + 7 * dt::floor_div(total, 5) + dt::floor_mod(total, 5);
  }
  i64 d = days;
  const i64 dir = n > 0 ? 1 : -1;
  for (i64 left = n > 0 ? n : -n; left > 0;) {
    d += dir;
    if (is_trading_days(d, cal)) --left;
  }
  return d;
}
// Trading days in [a, b) (negative when b < a).
inline i64 count_days(i64 a, i64 b, int cal) {
  if (a == b) return 0;
  if (a > b) return -count_days(b, a, cal);
  if (cal == kNone) {
    auto bd_before = [](i64 d) {  // business days in [epoch-day 0 .. d)
      const i64 w = dt::floor_div(d, 7), r = dt::floor_mod(d, 7);  // 1970-01-01 is Thursday (wd 3)
      // count business days in the first r days of a week that starts on the weekday of day 0 .. simplest: brute remainder
      i64 cnt = w * 5;
      for (i64 k = 0; k < r; ++k)
        if (wd_of(w * 7 + k) < 5) ++cnt;
      return cnt;
    };
    return bd_before(b) - bd_before(a);
  }
  if (b - a > 4'000'000) return kInvalid;
  i64 c = 0;
  for (i64 d = a; d < b; ++d)
    if (is_trading_days(d, cal)) ++c;
  return c;
}

inline bool is_early_close_days(i64 days) {
  const dt::Civil c = dt::civil_from_days(days);
  if (wd_of(days) >= 5 || holiday_of_days(days, kNyse) != nullptr) return false;
  if (days == nth_wd(c.y, 11, 3, 4) + 1) return true;  // day after Thanksgiving
  if (c.m == 7 && c.d == 3 && wd_of(days) <= 3) return true;
  if (c.m == 12 && c.d == 24 && wd_of(days) <= 3) return true;
  return false;
}

inline i64 third_friday_days(i64 y, int m) { return nth_wd(y, m, 4, 3); }
inline i64 prev_trading_days(i64 days, int cal) {
  i64 d = days;
  for (int k = 0; k < 20; ++k) {
    --d;
    if (is_trading_days(d, cal)) return d;
  }
  return d;
}
inline i64 options_expiry_days(i64 y, int m) {
  i64 d = third_friday_days(y, m);
  if (!is_trading_days(d, kNyse)) d = prev_trading_days(d, kNyse);
  return d;
}

inline bool ymd_ok(std::int64_t y) { return y >= 1 && y <= 9999; }

// day-count helpers
inline i64 d30_360(i64 y1, int m1, int d1, i64 y2, int m2, int d2) { return 360 * (y2 - y1) + 30 * (m2 - m1) + (d2 - d1); }
inline bool is_last_feb(i64 y, int m, int d) { return m == 2 && d == dt::month_len(y, 2); }

}  // namespace detail::calendar

// =====================================================================================================================
// Business days (weekends only)
// =====================================================================================================================

inline bool is_business_day(std::int64_t t) { return is_weekday(t); }

inline std::int64_t add_business_days(std::int64_t t, std::int64_t n) {
  using namespace detail::calendar;
  if (t == time_invalid) return time_invalid;
  const i64 d = step_days(dt::days_of(t), n, kNone);
  return d == kInvalid ? time_invalid : dt::compose(d, dt::nod_of(t));
}
inline std::int64_t business_days_between(std::int64_t t1, std::int64_t t2) {
  using namespace detail::calendar;
  if (t1 == time_invalid || t2 == time_invalid) return time_invalid;
  return count_days(dt::days_of(t1), dt::days_of(t2), kNone);
}
inline std::int64_t next_business_day(std::int64_t t) { return add_business_days(t, 1); }
inline std::int64_t prev_business_day(std::int64_t t) { return add_business_days(t, -1); }
inline std::int64_t business_days_in_month(std::int64_t y, std::int64_t m) {
  using namespace detail::calendar;
  if (!ymd_ok(y) || m < 1 || m > 12) return -1;
  const i64 a = dt::days_from_civil(y, static_cast<int>(m), 1);
  return count_days(a, a + dt::month_len(y, static_cast<int>(m)), kNone);
}
inline std::int64_t first_business_day_of_month(std::int64_t y, std::int64_t m) {
  using namespace detail::calendar;
  if (!ymd_ok(y) || m < 1 || m > 12) return time_invalid;
  i64 d = dt::days_from_civil(y, static_cast<int>(m), 1);
  while (is_weekend_days(d)) ++d;
  return midnight(d);
}
inline std::int64_t last_business_day_of_month(std::int64_t y, std::int64_t m) {
  using namespace detail::calendar;
  if (!ymd_ok(y) || m < 1 || m > 12) return time_invalid;
  i64 d = dt::days_from_civil(y, static_cast<int>(m), dt::month_len(y, static_cast<int>(m)));
  while (is_weekend_days(d)) --d;
  return midnight(d);
}
inline bool is_last_day_of_month(std::int64_t t) { return t != time_invalid && day(t) == month_end_day(t); }
inline bool is_last_business_day_of_month(std::int64_t t) {
  return t != time_invalid && is_weekday(t) && same_day(t, last_business_day_of_month(year(t), month(t)));
}
inline bool is_first_business_day_of_month(std::int64_t t) {
  return t != time_invalid && is_weekday(t) && same_day(t, first_business_day_of_month(year(t), month(t)));
}

// =====================================================================================================================
// Weekday-of-month helpers
// =====================================================================================================================

// n-th weekday (0 = Monday) of a month; n = 1..5, or -1 for the last. Missing 5th occurrences give time_invalid.
inline std::int64_t nth_weekday_of_month(std::int64_t y, std::int64_t m, std::int64_t wd, std::int64_t n) {
  using namespace detail::calendar;
  if (!ymd_ok(y) || m < 1 || m > 12 || wd < 0 || wd > 6 || n == 0 || n < -1 || n > 5) return time_invalid;
  const i64 d = nth_wd(y, static_cast<int>(m), static_cast<int>(wd), static_cast<int>(n));
  const dt::Civil c = dt::civil_from_days(d);
  if (c.y != y || c.m != m) return time_invalid;
  return midnight(d);
}
inline std::int64_t first_weekday_of_month(std::int64_t y, std::int64_t m, std::int64_t wd) { return nth_weekday_of_month(y, m, wd, 1); }
inline std::int64_t last_weekday_of_month(std::int64_t y, std::int64_t m, std::int64_t wd) { return nth_weekday_of_month(y, m, wd, -1); }
inline std::int64_t week_of_month(std::int64_t t) {
  using namespace detail::calendar;
  if (t == time_invalid) return -1;
  const dt::Civil c = dt::civil_from_days(dt::days_of(t));
  const int w1 = wd_of(dt::days_from_civil(c.y, c.m, 1));
  return (c.d - 1 + w1) / 7 + 1;
}

// =====================================================================================================================
// Easter and movable feasts
// =====================================================================================================================

inline std::int64_t easter(std::int64_t y) { return detail::calendar::ymd_ok(y) ? detail::calendar::midnight(detail::calendar::easter_days(y)) : time_invalid; }
inline std::int64_t orthodox_easter(std::int64_t y) {
  return detail::calendar::ymd_ok(y) ? detail::calendar::midnight(detail::calendar::orthodox_easter_days(y)) : time_invalid;
}
inline std::int64_t good_friday(std::int64_t y) { return detail::calendar::ymd_ok(y) ? detail::calendar::midnight(detail::calendar::easter_days(y) - 2) : time_invalid; }
inline std::int64_t easter_monday(std::int64_t y) { return detail::calendar::ymd_ok(y) ? detail::calendar::midnight(detail::calendar::easter_days(y) + 1) : time_invalid; }
inline std::int64_t ash_wednesday(std::int64_t y) { return detail::calendar::ymd_ok(y) ? detail::calendar::midnight(detail::calendar::easter_days(y) - 46) : time_invalid; }
inline std::int64_t palm_sunday(std::int64_t y) { return detail::calendar::ymd_ok(y) ? detail::calendar::midnight(detail::calendar::easter_days(y) - 7) : time_invalid; }
inline std::int64_t ascension_day(std::int64_t y) { return detail::calendar::ymd_ok(y) ? detail::calendar::midnight(detail::calendar::easter_days(y) + 39) : time_invalid; }
inline std::int64_t pentecost(std::int64_t y) { return detail::calendar::ymd_ok(y) ? detail::calendar::midnight(detail::calendar::easter_days(y) + 49) : time_invalid; }

// =====================================================================================================================
// US holidays (dates)
// =====================================================================================================================

#define SCRUB_HOLIDAY_FN(NAME, EXPR)                                                                   \
  inline std::int64_t NAME(std::int64_t y) {                                                           \
    using namespace detail::calendar;                                                                  \
    return ymd_ok(y) ? midnight(EXPR) : time_invalid;                                                  \
  }
SCRUB_HOLIDAY_FN(mlk_day, nth_wd(y, 1, 0, 3))
SCRUB_HOLIDAY_FN(presidents_day, nth_wd(y, 2, 0, 3))
SCRUB_HOLIDAY_FN(memorial_day, nth_wd(y, 5, 0, -1))
SCRUB_HOLIDAY_FN(juneteenth_observed, observed(dt::days_from_civil(y, 6, 19)))
SCRUB_HOLIDAY_FN(independence_day_observed, observed(dt::days_from_civil(y, 7, 4)))
SCRUB_HOLIDAY_FN(labor_day, nth_wd(y, 9, 0, 1))
SCRUB_HOLIDAY_FN(columbus_day, nth_wd(y, 10, 0, 2))
SCRUB_HOLIDAY_FN(veterans_day_observed, observed(dt::days_from_civil(y, 11, 11)))
SCRUB_HOLIDAY_FN(thanksgiving, nth_wd(y, 11, 3, 4))
SCRUB_HOLIDAY_FN(day_after_thanksgiving, nth_wd(y, 11, 3, 4) + 1)
SCRUB_HOLIDAY_FN(christmas_observed, observed(dt::days_from_civil(y, 12, 25)))
#undef SCRUB_HOLIDAY_FN
inline std::int64_t new_year_observed(std::int64_t y) {
  using namespace detail::calendar;
  return ymd_ok(y) ? midnight(observed(dt::days_from_civil(y, 1, 1))) : time_invalid;
}

// =====================================================================================================================
// Holiday predicates and names
// =====================================================================================================================

inline bool is_us_federal_holiday(std::int64_t t) {
  using namespace detail::calendar;
  return t != time_invalid && holiday_of_days(dt::days_of(t), kUs) != nullptr;
}
inline std::string us_federal_holiday_name(std::int64_t t) {
  using namespace detail::calendar;
  const char* n = t == time_invalid ? nullptr : holiday_of_days(dt::days_of(t), kUs);
  return n ? n : "";
}
inline bool is_us_market_holiday(std::int64_t t) {
  using namespace detail::calendar;
  return t != time_invalid && holiday_of_days(dt::days_of(t), kNyse) != nullptr;
}
inline std::string us_market_holiday_name(std::int64_t t) {
  using namespace detail::calendar;
  const char* n = t == time_invalid ? nullptr : holiday_of_days(dt::days_of(t), kNyse);
  return n ? n : "";
}
inline bool is_early_close(std::int64_t t) { return t != time_invalid && detail::calendar::is_early_close_days(detail::datetime::days_of(t)); }
inline bool is_cme_equity_holiday(std::int64_t t) {
  using namespace detail::calendar;
  return t != time_invalid && holiday_of_days(dt::days_of(t), kCme) != nullptr;
}
inline bool is_uk_bank_holiday(std::int64_t t) {
  using namespace detail::calendar;
  return t != time_invalid && holiday_of_days(dt::days_of(t), kUk) != nullptr;
}
inline std::string uk_bank_holiday_name(std::int64_t t) {
  using namespace detail::calendar;
  const char* n = t == time_invalid ? nullptr : holiday_of_days(dt::days_of(t), kUk);
  return n ? n : "";
}
inline bool is_holiday(std::int64_t t, std::string_view cal) {
  using namespace detail::calendar;
  const int id = cal_id(cal);
  return t != time_invalid && id != kBad && holiday_of_days(dt::days_of(t), id) != nullptr;
}
inline std::string holiday_name(std::int64_t t, std::string_view cal) {
  using namespace detail::calendar;
  const int id = cal_id(cal);
  const char* n = (t == time_invalid || id == kBad) ? nullptr : holiday_of_days(dt::days_of(t), id);
  return n ? n : "";
}
inline bool is_trading_day(std::int64_t t, std::string_view cal) {
  using namespace detail::calendar;
  const int id = cal_id(cal);
  return t != time_invalid && id != kBad && is_trading_days(dt::days_of(t), id);
}
inline std::int64_t add_trading_days(std::int64_t t, std::int64_t n, std::string_view cal) {
  using namespace detail::calendar;
  const int id = cal_id(cal);
  if (t == time_invalid || id == kBad) return time_invalid;
  const i64 d = step_days(dt::days_of(t), n, id);
  return d == kInvalid ? time_invalid : dt::compose(d, dt::nod_of(t));
}
inline std::int64_t next_trading_day(std::int64_t t, std::string_view cal) { return add_trading_days(t, 1, cal); }
inline std::int64_t prev_trading_day(std::int64_t t, std::string_view cal) { return add_trading_days(t, -1, cal); }
inline std::int64_t trading_days_between(std::int64_t t1, std::int64_t t2, std::string_view cal) {
  using namespace detail::calendar;
  const int id = cal_id(cal);
  if (t1 == time_invalid || t2 == time_invalid || id == kBad) return time_invalid;
  return count_days(dt::days_of(t1), dt::days_of(t2), id);
}
inline std::int64_t trading_days_in_month(std::int64_t y, std::int64_t m, std::string_view cal) {
  using namespace detail::calendar;
  const int id = cal_id(cal);
  if (!ymd_ok(y) || m < 1 || m > 12 || id == kBad) return -1;
  const i64 a = dt::days_from_civil(y, static_cast<int>(m), 1);
  return count_days(a, a + dt::month_len(y, static_cast<int>(m)), id);
}
inline std::int64_t first_trading_day_of_month(std::int64_t y, std::int64_t m, std::string_view cal) {
  using namespace detail::calendar;
  const int id = cal_id(cal);
  if (!ymd_ok(y) || m < 1 || m > 12 || id == kBad) return time_invalid;
  i64 d = dt::days_from_civil(y, static_cast<int>(m), 1);
  while (!is_trading_days(d, id)) ++d;
  return midnight(d);
}
inline std::int64_t last_trading_day_of_month(std::int64_t y, std::int64_t m, std::string_view cal) {
  using namespace detail::calendar;
  const int id = cal_id(cal);
  if (!ymd_ok(y) || m < 1 || m > 12 || id == kBad) return time_invalid;
  i64 d = dt::days_from_civil(y, static_cast<int>(m), dt::month_len(y, static_cast<int>(m)));
  while (!is_trading_days(d, id)) --d;
  return midnight(d);
}

// US regular trading hours on the New York wall clock: 09:30-16:00 (13:00 close on early-close days).
inline bool is_us_rth(std::int64_t t) {
  using namespace detail::calendar;
  const std::int64_t local = to_new_york(t);
  if (local == time_invalid) return false;
  const i64 days = dt::days_of(local);
  if (!is_trading_days(days, kNyse)) return false;
  const std::int64_t c = dt::nod_of(local);
  const std::int64_t close = (is_early_close_days(days) ? 13 : 16) * ns_per_hour;
  return c >= 9 * ns_per_hour + 30 * ns_per_min && c < close;
}
inline std::int64_t us_market_open(std::int64_t t) {
  using namespace detail::calendar;
  const std::int64_t local = to_new_york(t);
  if (local == time_invalid || !is_trading_days(dt::days_of(local), kNyse)) return time_invalid;
  return from_new_york(dt::compose(dt::days_of(local), 9 * ns_per_hour + 30 * ns_per_min));
}
inline std::int64_t us_market_close(std::int64_t t) {
  using namespace detail::calendar;
  const std::int64_t local = to_new_york(t);
  if (local == time_invalid || !is_trading_days(dt::days_of(local), kNyse)) return time_invalid;
  return from_new_york(dt::compose(dt::days_of(local), (is_early_close_days(dt::days_of(local)) ? 13 : 16) * ns_per_hour));
}

// =====================================================================================================================
// Expiry dates
// =====================================================================================================================

inline std::int64_t third_friday(std::int64_t y, std::int64_t m) {
  using namespace detail::calendar;
  return (!ymd_ok(y) || m < 1 || m > 12) ? time_invalid : midnight(third_friday_days(y, static_cast<int>(m)));
}
// Standard monthly equity option expiry: third Friday, moved to the previous trading day when the exchange is closed.
inline std::int64_t monthly_options_expiry(std::int64_t y, std::int64_t m) {
  using namespace detail::calendar;
  return (!ymd_ok(y) || m < 1 || m > 12) ? time_invalid : midnight(options_expiry_days(y, static_cast<int>(m)));
}
// Quarterly (March, June, September, December) index futures/options expiry for quarter q = 1..4.
inline std::int64_t quarterly_expiry(std::int64_t y, std::int64_t q) {
  using namespace detail::calendar;
  return (!ymd_ok(y) || q < 1 || q > 4) ? time_invalid : midnight(options_expiry_days(y, static_cast<int>(q * 3)));
}
inline std::int64_t next_quarterly_expiry(std::int64_t t) {
  using namespace detail::calendar;
  if (t == time_invalid) return time_invalid;
  const i64 today = dt::days_of(t), y = dt::civil_from_days(today).y;
  for (i64 yy = y; yy <= y + 1; ++yy)
    for (int q = 1; q <= 4; ++q) {
      const i64 e = options_expiry_days(yy, q * 3);
      if (e >= today) return midnight(e);
    }
  return time_invalid;
}
// Common ES/NQ roll date: the Thursday eight days before the quarterly expiry Friday.
inline std::int64_t futures_roll_date(std::int64_t y, std::int64_t q) {
  using namespace detail::calendar;
  return (!ymd_ok(y) || q < 1 || q > 4) ? time_invalid : midnight(third_friday_days(y, static_cast<int>(q * 3)) - 8);
}
// Cboe VIX expiry in month m: the Wednesday 30 days before the third Friday of the next month (earlier if a holiday).
inline std::int64_t vix_expiry(std::int64_t y, std::int64_t m) {
  using namespace detail::calendar;
  if (!ymd_ok(y) || m < 1 || m > 12) return time_invalid;
  const i64 ny = m == 12 ? y + 1 : y, nm = m == 12 ? 1 : m + 1;
  i64 d = third_friday_days(ny, static_cast<int>(nm)) - 30;
  if (!is_trading_days(d, kNyse)) d = prev_trading_days(d, kNyse);
  return midnight(d);
}
inline double days_to_expiry(std::int64_t t, std::int64_t expiry) {
  if (t == time_invalid || expiry == time_invalid) return NaN;
  return static_cast<double>(static_cast<detail::datetime::i128>(expiry) - t) / static_cast<double>(ns_per_day);
}
inline double years_to_expiry(std::int64_t t, std::int64_t expiry) { return days_to_expiry(t, expiry) / 365.0; }
inline std::int64_t trading_days_to_expiry(std::int64_t t, std::int64_t expiry, std::string_view cal) {
  return trading_days_between(t, expiry, cal);
}

// =====================================================================================================================
// Day-count conventions
// =====================================================================================================================

inline std::int64_t days_30_360_us(std::int64_t t1, std::int64_t t2) {
  using namespace detail::calendar;
  if (t1 == time_invalid || t2 == time_invalid) return time_invalid;
  const dt::Civil a = dt::civil_from_days(dt::days_of(t1)), b = dt::civil_from_days(dt::days_of(t2));
  int d1 = a.d, d2 = b.d;
  if (is_last_feb(a.y, a.m, a.d) && is_last_feb(b.y, b.m, b.d)) d2 = 30;
  if (is_last_feb(a.y, a.m, a.d)) d1 = 30;
  if (d2 == 31 && d1 >= 30) d2 = 30;
  if (d1 == 31) d1 = 30;
  return d30_360(a.y, a.m, d1, b.y, b.m, d2);
}
inline std::int64_t days_30_360_bond(std::int64_t t1, std::int64_t t2) {
  using namespace detail::calendar;
  if (t1 == time_invalid || t2 == time_invalid) return time_invalid;
  const dt::Civil a = dt::civil_from_days(dt::days_of(t1)), b = dt::civil_from_days(dt::days_of(t2));
  int d1 = std::min(a.d, 30), d2 = b.d;
  if (d2 == 31 && d1 == 30) d2 = 30;
  return d30_360(a.y, a.m, d1, b.y, b.m, d2);
}
inline std::int64_t days_30_360_eu(std::int64_t t1, std::int64_t t2) {
  using namespace detail::calendar;
  if (t1 == time_invalid || t2 == time_invalid) return time_invalid;
  const dt::Civil a = dt::civil_from_days(dt::days_of(t1)), b = dt::civil_from_days(dt::days_of(t2));
  return d30_360(a.y, a.m, std::min(a.d, 30), b.y, b.m, std::min(b.d, 30));
}
inline double act_365(std::int64_t t1, std::int64_t t2) {
  const std::int64_t d = days_between(t1, t2);
  return d == time_invalid ? NaN : static_cast<double>(d) / 365.0;
}
inline double act_360(std::int64_t t1, std::int64_t t2) {
  const std::int64_t d = days_between(t1, t2);
  return d == time_invalid ? NaN : static_cast<double>(d) / 360.0;
}
inline double thirty_360_us(std::int64_t t1, std::int64_t t2) {
  const std::int64_t d = days_30_360_us(t1, t2);
  return d == time_invalid ? NaN : static_cast<double>(d) / 360.0;
}
inline double thirty_360_bond(std::int64_t t1, std::int64_t t2) {
  const std::int64_t d = days_30_360_bond(t1, t2);
  return d == time_invalid ? NaN : static_cast<double>(d) / 360.0;
}
inline double thirty_360_eu(std::int64_t t1, std::int64_t t2) {
  const std::int64_t d = days_30_360_eu(t1, t2);
  return d == time_invalid ? NaN : static_cast<double>(d) / 360.0;
}
// ISDA Actual/Actual: days in each calendar year divided by that year's length (365 or 366).
inline double act_act_isda(std::int64_t t1, std::int64_t t2) {
  using namespace detail::calendar;
  if (t1 == time_invalid || t2 == time_invalid) return NaN;
  if (t1 > t2) return -act_act_isda(t2, t1);
  const i64 d1 = dt::days_of(t1), d2 = dt::days_of(t2);
  const i64 y1 = dt::civil_from_days(d1).y, y2 = dt::civil_from_days(d2).y;
  auto ylen = [](i64 y) { return dt::is_leap(y) ? 366.0 : 365.0; };
  if (y1 == y2) return static_cast<double>(d2 - d1) / ylen(y1);
  double r = static_cast<double>(dt::days_from_civil(y1 + 1, 1, 1) - d1) / ylen(y1);
  r += static_cast<double>(y2 - y1 - 1);
  r += static_cast<double>(d2 - dt::days_from_civil(y2, 1, 1)) / ylen(y2);
  return r;
}
// Convention names (case-insensitive; spaces, '_' and '-' ignored): act/365, act/360, act/365.25, 30/360 (us), 30/360 bond,
// 30e/360 (eurobond), act/act (isda).
inline double year_fraction(std::int64_t t1, std::int64_t t2, std::string_view convention) {
  std::string c;
  for (char ch : detail::datetime::trim(convention))
    if (ch != ' ' && ch != '_' && ch != '-') c.push_back(detail::datetime::lower(ch));
  if (c == "act/365" || c == "actual/365" || c == "act/365f" || c == "act/365fixed") return act_365(t1, t2);
  if (c == "act/360" || c == "actual/360") return act_360(t1, t2);
  if (c == "act/365.25") {
    const std::int64_t d = days_between(t1, t2);
    return d == time_invalid ? NaN : static_cast<double>(d) / 365.25;
  }
  if (c == "30/360" || c == "30u/360" || c == "30/360us" || c == "bond" || c == "30/360us" || c == "30us/360") return thirty_360_us(t1, t2);
  if (c == "30/360bond" || c == "30/360isda") return thirty_360_bond(t1, t2);
  if (c == "30e/360" || c == "eurobond" || c == "30/360eu" || c == "30/360e") return thirty_360_eu(t1, t2);
  if (c == "act/act" || c == "act/actisda" || c == "actual/actual" || c == "act/act(isda)" || c == "actual/actualisda") return act_act_isda(t1, t2);
  return NaN;
}

// =====================================================================================================================
// ISO week dates, Julian days, Excel serials
// =====================================================================================================================

inline std::int64_t iso_weeks_in_year(std::int64_t y) {
  using namespace detail::calendar;
  if (!ymd_ok(y)) return -1;
  // A year has 53 ISO weeks when Dec 28 falls in week 53 (equivalently Jan 1 is Thursday, or leap year starting Wednesday).
  return dt::iso_week_of_days(dt::days_from_civil(y, 12, 28)).week;
}
// Date of ISO week-date (iso_year, week 1..53, weekday 1 = Monday .. 7 = Sunday).
inline std::int64_t from_iso_week(std::int64_t iso_year_, std::int64_t week, std::int64_t iso_weekday_) {
  using namespace detail::calendar;
  if (!ymd_ok(iso_year_) || week < 1 || week > iso_weeks_in_year(iso_year_) || iso_weekday_ < 1 || iso_weekday_ > 7) return time_invalid;
  const i64 jan4 = dt::days_from_civil(iso_year_, 1, 4);
  const i64 week1_monday = jan4 - wd_of(jan4);
  return midnight(week1_monday + (week - 1) * 7 + (iso_weekday_ - 1));
}
inline std::string iso_week_text(std::int64_t t) {
  if (t == time_invalid) return {};
  return format_time(t, "%G-W%V-%u");
}
inline double julian_day(std::int64_t t) {
  using namespace detail::datetime;
  if (t == time_invalid) return NaN;
  return static_cast<double>(days_of(t)) + 2440587.5 + static_cast<double>(nod_of(t)) / static_cast<double>(ns_per_day);
}
inline double modified_julian_day(std::int64_t t) {
  using namespace detail::datetime;
  if (t == time_invalid) return NaN;
  return static_cast<double>(days_of(t)) + 40587.0 + static_cast<double>(nod_of(t)) / static_cast<double>(ns_per_day);
}
inline std::int64_t from_julian_day(double jd) {
  using namespace detail::datetime;
  if (!(std::fabs(jd) < 1e8)) return time_invalid;
  const double x = jd - 2440587.5, whole = std::floor(x);
  i64 ns = static_cast<i64>(std::llround((x - whole) * static_cast<double>(ns_per_day)));
  i64 d = static_cast<i64>(whole);
  if (ns >= ns_per_day) {
    ns -= ns_per_day;
    ++d;
  }
  return compose(d, ns);
}
inline std::int64_t from_modified_julian_day(double mjd) { return from_julian_day(mjd + 2400000.5); }
// Excel 1900 date system (includes Excel's fictitious 1900-02-29). Serial 1 = 1900-01-01. Earlier dates give NaN.
inline double to_excel_serial(std::int64_t t) {
  using namespace detail::datetime;
  if (t == time_invalid) return NaN;
  const i64 d = days_of(t), base = days_from_civil(1900, 3, 1);  // serial 61
  if (d < days_from_civil(1900, 1, 1)) return NaN;
  const double serial = d >= base ? static_cast<double>(d - base + 61) : static_cast<double>(d - days_from_civil(1900, 1, 1) + 1);
  return serial + static_cast<double>(nod_of(t)) / static_cast<double>(ns_per_day);
}
inline std::int64_t from_excel_serial(double serial) {
  using namespace detail::datetime;
  if (!(serial >= 1.0 && serial < 3e6)) return time_invalid;
  const double whole = std::floor(serial);
  if (whole == 60.0) return time_invalid;  // the non-existent 1900-02-29
  i64 ns = static_cast<i64>(std::llround((serial - whole) * static_cast<double>(ns_per_day)));
  i64 w = static_cast<i64>(whole);
  if (ns >= ns_per_day) {
    ns -= ns_per_day;
    ++w;
    if (w == 60) return time_invalid;
  }
  const i64 days = w >= 61 ? days_from_civil(1900, 3, 1) + (w - 61) : days_from_civil(1900, 1, 1) + (w - 1);
  return compose(days, ns);
}
inline std::int64_t day_of_year_to_date(std::int64_t y, std::int64_t doy) {
  using namespace detail::calendar;
  if (!ymd_ok(y) || doy < 1 || doy > (dt::is_leap(y) ? 366 : 365)) return time_invalid;
  return midnight(dt::days_from_civil(y, 1, 1) + doy - 1);
}
inline std::int64_t days_remaining_in_year(std::int64_t t) {
  if (t == time_invalid) return -1;
  return days_in_year(year(t)) - day_of_year(t);
}
inline std::int64_t leap_years_between(std::int64_t y1, std::int64_t y2) {
  if (y1 > y2) std::swap(y1, y2);
  if (y1 < 1 || y2 > 9999) return -1;
  auto upto = [](std::int64_t y) { return y / 4 - y / 100 + y / 400; };
  return upto(y2) - upto(y1 - 1);
}

// =====================================================================================================================
// Ages, quarters, fiscal years
// =====================================================================================================================

inline std::int64_t age_in_years(std::int64_t birth, std::int64_t t) {
  if (birth == time_invalid || t == time_invalid) return time_invalid;
  return t < birth ? -1 : years_between(birth, t);
}
inline std::int64_t age_in_months(std::int64_t birth, std::int64_t t) {
  if (birth == time_invalid || t == time_invalid) return time_invalid;
  return t < birth ? -1 : months_between(birth, t);
}
inline std::int64_t quarter_start(std::int64_t y, std::int64_t q) {
  using namespace detail::calendar;
  return (!ymd_ok(y) || q < 1 || q > 4) ? time_invalid : midnight(dt::days_from_civil(y, static_cast<int>(q * 3 - 2), 1));
}
inline std::int64_t quarter_end(std::int64_t y, std::int64_t q) {
  using namespace detail::calendar;
  if (!ymd_ok(y) || q < 1 || q > 4) return time_invalid;
  const int m = static_cast<int>(q * 3);
  return midnight(dt::days_from_civil(y, m, dt::month_len(y, m)));
}
// Fiscal year labelled by the calendar year in which it ends (start_month = 10 -> FY2024 begins 2023-10-01).
inline std::int64_t fiscal_year(std::int64_t t, std::int64_t start_month) {
  if (t == time_invalid || start_month < 1 || start_month > 12) return -1;
  return year(t) + ((start_month != 1 && month(t) >= start_month) ? 1 : 0);
}
inline std::int64_t fiscal_month(std::int64_t t, std::int64_t start_month) {
  if (t == time_invalid || start_month < 1 || start_month > 12) return -1;
  return (month(t) - start_month + 12) % 12 + 1;
}
inline std::int64_t fiscal_quarter(std::int64_t t, std::int64_t start_month) {
  const std::int64_t fm = fiscal_month(t, start_month);
  return fm < 0 ? -1 : (fm - 1) / 3 + 1;
}
inline std::int64_t fiscal_year_start(std::int64_t t, std::int64_t start_month) {
  using namespace detail::calendar;
  if (t == time_invalid || start_month < 1 || start_month > 12) return time_invalid;
  const i64 y = year(t) - (month(t) < start_month ? 1 : 0);
  return ymd_ok(y) ? midnight(dt::days_from_civil(y, static_cast<int>(start_month), 1)) : time_invalid;
}
inline std::int64_t fiscal_year_end(std::int64_t t, std::int64_t start_month) {
  const std::int64_t s = fiscal_year_start(t, start_month);
  if (s == time_invalid) return time_invalid;
  const std::int64_t next = add_months(s, 12);
  return next == time_invalid ? time_invalid : add_days(next, -1.0);
}

// =====================================================================================================================
// DST transition instants (UTC) for a calendar year
// =====================================================================================================================

// Instant at which daylight saving time starts in calendar year `y`. time_invalid for zones/years without DST.
inline std::int64_t dst_start(std::int64_t y, std::string_view zone) {
  using namespace detail::datetime;
  const ZoneR z = resolve_zone(zone);
  if (!z.ok || y < 1 || y > 9999) return time_invalid;
  const Trans tr = transitions(z, y);
  return tr.has ? mul_ns(tr.start, ns_per_sec) : time_invalid;
}
// Instant at which daylight saving time ends in calendar year `y` (southern hemisphere: the April/March end of that year).
inline std::int64_t dst_end(std::int64_t y, std::string_view zone) {
  using namespace detail::datetime;
  const ZoneR z = resolve_zone(zone);
  if (!z.ok || y < 1 || y > 9999) return time_invalid;
  const Trans tr = transitions(z, y);
  return tr.has ? mul_ns(tr.end, ns_per_sec) : time_invalid;
}

}  // namespace scrub::math

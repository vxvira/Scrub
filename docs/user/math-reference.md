# Math reference

3124 functions and 52 constants. This page is generated from the function catalog; the app's **Docs** view searches the same data by name, by what you want to do, or by formula.

How to read the tables: `pure` functions take numbers and give a number (`sqrt(x)`). `series` functions take a whole column or list (`mean(xs)`). `stream` functions are per-row indicators used inside `over` (`sma(close, 20)`), and are `nan` until they have enough rows. See [The math library](math.md).

## Contents

- [bits](#bits) (37)
- [calendar](#calendar) (98)
- [changes](#changes) (34)
- [charting](#charting) (5)
- [combinatorics](#combinatorics) (17)
- [datetime](#datetime) (141)
- [elementary](#elementary) (188)
- [finance](#finance) (357)
- [geometry](#geometry) (25)
- [interpolation](#interpolation) (52)
- [levels](#levels) (8)
- [linear_algebra](#linear-algebra) (141)
- [ml](#ml) (36)
- [momentum](#momentum) (50)
- [numbertheory](#numbertheory) (104)
- [numerical](#numerical) (188)
- [patterns](#patterns) (21)
- [performance](#performance) (201)
- [polynomial](#polynomial) (96)
- [price](#price) (4)
- [probability](#probability) (244)
- [random](#random) (30)
- [regression](#regression) (94)
- [series](#series) (3)
- [signal](#signal) (115)
- [special](#special) (37)
- [statistics](#statistics) (374)
- [text](#text) (199)
- [timeseries](#timeseries) (106)
- [trend](#trend) (56)
- [units](#units) (24)
- [volatility](#volatility) (20)
- [volume](#volume) (19)
- [constants](#constants) (52)

## bits

### bits/count

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bit_length` | `(x: int) -> int` | Number of bits needed to write \|x\| in binary. | pure |
| `clz` <br>*also count_leading_zeros* | `(x: int) -> int` | Number of leading zero bits (out of 64). | pure |
| `ctz` <br>*also count_trailing_zeros* | `(x: int) -> int` | Number of trailing zero bits (out of 64). | pure |
| `highest_bit_index` <br>*also msb_index* | `(x: int) -> int` | Index (0 = lowest) of the highest 1 bit, or -1 for 0. | pure |
| `highest_set_bit` <br>*also msb* | `(x: int) -> int` | Value of the highest 1 bit: the largest power of two not above x. | pure |
| `leading_ones` | `(x: int) -> int` | Number of leading 1 bits (out of 64). | pure |
| `lowest_bit_index` <br>*also lsb_index* | `(x: int) -> int` | Index (0 = lowest) of the lowest 1 bit, or -1 for 0. | pure |
| `lowest_set_bit` <br>*also lsb* | `(x: int) -> int` | Value of the lowest 1 bit: x & -x. | pure |
| `parity` <br>*also bit_parity* | `(x: int) -> int` | 1 when x has an odd number of 1 bits, otherwise 0. | pure |
| `popcount` <br>*also bit_count, count_ones, hamming_weight* | `(x: int) -> int` | Number of 1 bits in the 64-bit pattern of x. | pure |
| `trailing_ones` | `(x: int) -> int` | Number of trailing 1 bits. | pure |

### bits/fields

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bit_hamming_distance` <br>*also hamming_distance_bits, bit_difference_count* | `(a: int, b: int) -> int` | Number of bit positions in which a and b differ. | pure |
| `bit_mask` <br>*also low_mask* | `(n: int) -> int` | A mask with the lowest n bits set: 2^n - 1. | pure |
| `clear_bit` | `(x: int, i: int) -> int` | x with bit i cleared to 0. | pure |
| `extract_bits` <br>*also bit_field, bit_slice* | `(x: int, lo: int, count: int) -> int` | The `count` bits of x starting at bit lo, as a number (bit field extraction). | pure |
| `flip_bit` <br>*also toggle_bit* | `(x: int, i: int) -> int` | x with bit i toggled. | pure |
| `get_bit` <br>*also test_bit, bit_at* | `(x: int, i: int) -> bool` | Value of bit i (0 = lowest) of x. | pure |
| `set_bit` | `(x: int, i: int) -> int` | x with bit i set to 1. | pure |

### bits/logic

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bit_and` | `(a: int, b: int) -> int` | Bitwise AND of two integers. | pure |
| `bit_andnot` | `(a: int, b: int) -> int` | a AND NOT b: clear in a every bit that is set in b. | pure |
| `bit_not` <br>*also bit_invert* | `(a: int) -> int` | Bitwise NOT (flip every bit): -a - 1. | pure |
| `bit_or` | `(a: int, b: int) -> int` | Bitwise OR of two integers. | pure |
| `bit_xnor` | `(a: int, b: int) -> int` | Bitwise XNOR: 1 where the inputs agree. | pure |
| `bit_xor` | `(a: int, b: int) -> int` | Bitwise exclusive OR of two integers. | pure |

### bits/power_of_two

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `is_power_of_two` <br>*also is_pow2* | `(x: int) -> bool` | True when x is 1, 2, 4, 8, ... (a positive power of two). | pure |
| `next_power_of_two` <br>*also ceil_pow2, bit_ceil* | `(x: int) -> int` | Smallest power of two that is at least x. | pure |
| `prev_power_of_two` <br>*also floor_pow2, bit_floor* | `(x: int) -> int` | Largest power of two that is at most x. | pure |

### bits/shift

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `rotate_left` <br>*also rotl, rol* | `(x: int, k: int) -> int` | Rotate the 64-bit pattern of x left by k places (bits wrap around). | pure |
| `rotate_right` <br>*also rotr, ror* | `(x: int, k: int) -> int` | Rotate the 64-bit pattern of x right by k places (bits wrap around). | pure |
| `shift_left` <br>*also shl* | `(x: int, k: int) -> int` | Shift the bits of x left by k places, filling with zeros (x * 2^k without overflow check). | pure |
| `shift_right` <br>*also shr, shift_right_arithmetic* | `(x: int, k: int) -> int` | Arithmetic right shift: floor(x / 2^k), keeping the sign. | pure |
| `shift_right_logical` <br>*also ushr, shift_right_unsigned* | `(x: int, k: int) -> int` | Logical right shift: zeros enter from the left, ignoring the sign. | pure |

### bits/transform

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bit_reverse` | `(x: int) -> int` | Reverse the order of all 64 bits. | pure |
| `bit_reverse_n` | `(x: int, nbits: int) -> int` | Reverse the lowest nbits bits of x (higher bits are dropped). | pure |
| `byte_swap` <br>*also bswap* | `(x: int) -> int` | Reverse the byte order of the 64-bit pattern (endianness swap). | pure |
| `gray_code` <br>*also binary_to_gray* | `(n: int) -> int` | Binary-reflected Gray code of n: n XOR (n >> 1). | pure |
| `gray_decode` <br>*also gray_to_binary* | `(g: int) -> int` | Inverse of gray_code: the number whose Gray code is g. | pure |

## calendar

### calendar/business

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `add_business_days` <br>*also add_workdays, workday* | `(t: time, n: int) -> time` | Move a date by n business days (Monday to Friday), forward or backward. | pure |
| `business_days_between` <br>*also networkdays, workdays_between* | `(t1: time, t2: time) -> int` | Number of business days from t1 up to but not including t2. | pure |
| `business_days_in_month` <br>*also workdays_in_month* | `(y: int, m: int) -> int` | Number of Monday-to-Friday days in a month. | pure |
| `first_business_day_of_month` | `(y: int, m: int) -> time` | First Monday-to-Friday date of a month. | pure |
| `is_business_day` <br>*also is_workday* | `(t: time) -> bool` | True when the date is Monday to Friday (weekends-only calendar). | pure |
| `is_first_business_day_of_month` | `(t: time) -> bool` | True when the date is the first Monday-to-Friday date of its month. | pure |
| `is_last_business_day_of_month` | `(t: time) -> bool` | True when the date is the last Monday-to-Friday date of its month. | pure |
| `is_last_day_of_month` <br>*also is_month_end* | `(t: time) -> bool` | True when the date is the last calendar day of its month. | pure |
| `last_business_day_of_month` | `(y: int, m: int) -> time` | Last Monday-to-Friday date of a month. | pure |
| `next_business_day` <br>*also next_workday* | `(t: time) -> time` | The next Monday-to-Friday date after t. | pure |
| `prev_business_day` <br>*also prev_workday* | `(t: time) -> time` | The previous Monday-to-Friday date before t. | pure |

### calendar/conversion

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `day_of_year_to_date` <br>*also ordinal_to_date* | `(y: int, doy: int) -> time` | Date of the n-th day of a year (1 to 365 or 366). | pure |
| `days_remaining_in_year` | `(t: time) -> int` | Calendar days left in the year after the date of t. | pure |
| `from_excel_serial` <br>*also from_xl_serial* | `(serial: float) -> time` | Time from an Excel serial date number (1900 date system). | pure |
| `from_iso_week` <br>*also date_from_iso_week* | `(iso_year: int, week: int, iso_weekday: int) -> time` | Date of an ISO week date: year, week 1-53 and weekday 1 (Monday) to 7 (Sunday). | pure |
| `from_julian_day` <br>*also from_jd* | `(jd: float) -> time` | Time from a Julian Day number. | pure |
| `from_modified_julian_day` <br>*also from_mjd* | `(mjd: float) -> time` | Time from a Modified Julian Day number. | pure |
| `iso_week_text` | `(t: time) -> text` | ISO 8601 week date as text, for example 2024-W11-5. | pure |
| `iso_weeks_in_year` | `(y: int) -> int` | Number of ISO weeks in a year: 52 or 53. | pure |
| `julian_day` <br>*also jd* | `(t: time) -> float` | Julian Day Number with fraction: days since noon UTC on 1 January 4713 BC (Julian calendar). | pure |
| `leap_years_between` | `(y1: int, y2: int) -> int` | Number of leap years from y1 to y2, both included. | pure |
| `modified_julian_day` <br>*also mjd* | `(t: time) -> float` | Modified Julian Day: Julian Day minus 2400000.5 (days since 1858-11-17 00:00 UTC). | pure |
| `to_excel_serial` <br>*also excel_serial* | `(t: time) -> float` | Excel serial date number (1900 date system) for a time. | pure |

### calendar/daycount

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `act_360` | `(t1: time, t2: time) -> float` | Year fraction Actual/360: calendar days divided by 360. | pure |
| `act_365` | `(t1: time, t2: time) -> float` | Year fraction Actual/365 Fixed: calendar days divided by 365. | pure |
| `act_act_isda` | `(t1: time, t2: time) -> float` | Year fraction Actual/Actual (ISDA): days in each calendar year over that year's length. | pure |
| `days_30_360_bond` | `(t1: time, t2: time) -> int` | Day count between two dates under the 30/360 Bond Basis (ISDA) rule. | pure |
| `days_30_360_eu` | `(t1: time, t2: time) -> int` | Day count between two dates under the European 30E/360 (Eurobond basis) rule. | pure |
| `days_30_360_us` | `(t1: time, t2: time) -> int` | Day count between two dates under the US (NASD) 30/360 rule. | pure |
| `thirty_360_bond` | `(t1: time, t2: time) -> float` | Year fraction under the Bond Basis 30/360 convention: 30/360 day count divided by 360. | pure |
| `thirty_360_eu` | `(t1: time, t2: time) -> float` | Year fraction under the European 30E/360 convention: 30/360 day count divided by 360. | pure |
| `thirty_360_us` | `(t1: time, t2: time) -> float` | Year fraction under the US (NASD) 30/360 convention: 30/360 day count divided by 360. | pure |
| `year_fraction` <br>*also yearfrac, day_count_fraction* | `(t1: time, t2: time, convention: text = "act/365") -> float` | Year fraction between two dates for a named day-count convention. | pure |

### calendar/easter

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `ascension_day` | `(y: int) -> time` | Ascension Day: 39 days after Easter Sunday (a Thursday). | pure |
| `ash_wednesday` | `(y: int) -> time` | Ash Wednesday: 46 days before Easter Sunday, the start of Lent. | pure |
| `easter` | `(y: int) -> time` | Easter Sunday (Western, Gregorian) of a year. | pure |
| `easter_monday` | `(y: int) -> time` | Easter Monday: the day after Easter Sunday. | pure |
| `good_friday` | `(y: int) -> time` | Good Friday: two days before Easter Sunday. | pure |
| `orthodox_easter` | `(y: int) -> time` | Orthodox Easter Sunday (Julian computus, shown in the Gregorian calendar). | pure |
| `palm_sunday` | `(y: int) -> time` | Palm Sunday: the Sunday before Easter. | pure |
| `pentecost` <br>*also whit_sunday* | `(y: int) -> time` | Pentecost (Whit Sunday): 49 days after Easter Sunday. | pure |

### calendar/expiry

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `days_to_expiry` <br>*also dte* | `(t: time, expiry: time) -> float` | Calendar days from t to the expiry (fractional, negative once expired). | pure |
| `futures_roll_date` <br>*also roll_date* | `(y: int, q: int) -> time` | Typical ES/NQ roll date: the Thursday eight days before the quarterly expiry Friday. | pure |
| `monthly_options_expiry` <br>*also opex_date* | `(y: int, m: int) -> time` | Monthly equity option expiry: third Friday, or the Thursday before if the exchange is closed. | pure |
| `next_quarterly_expiry` | `(t: time) -> time` | The next quarterly expiry on or after the date of t. | pure |
| `quarterly_expiry` | `(y: int, q: int) -> time` | Quarterly index futures/options expiry (March, June, September, December) for quarter q = 1 to 4. | pure |
| `third_friday` | `(y: int, m: int) -> time` | Third Friday of a month, the standard monthly option expiry date. | pure |
| `trading_days_to_expiry` | `(t: time, expiry: time, cal: text = "nyse") -> int` | Trading days from t up to but not including the expiry date. | pure |
| `vix_expiry` | `(y: int, m: int) -> time` | Cboe VIX expiry of month m: the Wednesday 30 days before next month third Friday. | pure |
| `years_to_expiry` <br>*also time_to_maturity* | `(t: time, expiry: time) -> float` | Years from t to the expiry on an Act/365 basis: days_to_expiry / 365. | pure |

### calendar/fiscal

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `age_in_months` | `(birth: time, t: time) -> int` | Completed months between a birth date and t. | pure |
| `age_in_years` | `(birth: time, t: time) -> int` | Completed years between a birth date and t. | pure |
| `dst_end` | `(y: int, zone: text) -> time` | UTC instant at which daylight saving time ends in a time zone in a given year. | pure |
| `dst_start` | `(y: int, zone: text) -> time` | UTC instant at which daylight saving time starts in a time zone in a given year. | pure |
| `fiscal_month` | `(t: time, start_month: int) -> int` | Month number inside the fiscal year, 1 to 12. | pure |
| `fiscal_quarter` | `(t: time, start_month: int) -> int` | Fiscal quarter 1 to 4 of a date. | pure |
| `fiscal_year` | `(t: time, start_month: int) -> int` | Fiscal year of a date, named by the calendar year in which it ends. | pure |
| `fiscal_year_end` | `(t: time, start_month: int) -> time` | Last day of the fiscal year that contains the date. | pure |
| `fiscal_year_start` | `(t: time, start_month: int) -> time` | First day of the fiscal year that contains the date. | pure |
| `quarter_end` | `(y: int, q: int) -> time` | Last day of quarter q (1 to 4) of a year. | pure |
| `quarter_start` | `(y: int, q: int) -> time` | First day of quarter q (1 to 4) of a year. | pure |

### calendar/holidays

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `christmas_observed` | `(y: int) -> time` | Christmas holiday date: December 25, moved to Friday or Monday when it falls on a weekend. | pure |
| `columbus_day` | `(y: int) -> time` | Columbus Day (Indigenous Peoples' Day): second Monday of October. | pure |
| `day_after_thanksgiving` <br>*also black_friday* | `(y: int) -> time` | The Friday after US Thanksgiving (Black Friday, early close for US stocks). | pure |
| `holiday_name` | `(t: time, cal: text = "nyse") -> text` | Name of the holiday on the date in the named calendar, or empty text. | pure |
| `independence_day_observed` <br>*also july_4_observed* | `(y: int) -> time` | US Independence Day holiday date: July 4, moved to Friday or Monday when it falls on a weekend. | pure |
| `is_cme_equity_holiday` | `(t: time) -> bool` | True on the main CME equity-index (ES/NQ) full-day holidays. | pure |
| `is_early_close` <br>*also is_half_day* | `(t: time) -> bool` | True when US stock exchanges close early (13:00 New York) that day. | pure |
| `is_holiday` | `(t: time, cal: text = "nyse") -> bool` | True when the date is a holiday in the named calendar. | pure |
| `is_uk_bank_holiday` | `(t: time) -> bool` | True when the date is a bank holiday in England and Wales. | pure |
| `is_us_federal_holiday` | `(t: time) -> bool` | True when the date is a US federal holiday (observed date). | pure |
| `is_us_market_holiday` <br>*also is_nyse_holiday* | `(t: time) -> bool` | True when the NYSE/Nasdaq are closed all day on that date (weekdays only count). | pure |
| `juneteenth_observed` | `(y: int) -> time` | Juneteenth holiday date: June 19, moved to Friday or Monday when it falls on a weekend. | pure |
| `labor_day` | `(y: int) -> time` | Labor Day: first Monday of September. | pure |
| `memorial_day` | `(y: int) -> time` | Memorial Day: last Monday of May. | pure |
| `mlk_day` <br>*also martin_luther_king_day* | `(y: int) -> time` | Martin Luther King Jr. Day: third Monday of January. | pure |
| `new_year_observed` | `(y: int) -> time` | New Year's Day holiday date: January 1, moved to Friday or Monday when it falls on a weekend. | pure |
| `presidents_day` <br>*also washingtons_birthday* | `(y: int) -> time` | Presidents' Day (Washington's Birthday): third Monday of February. | pure |
| `thanksgiving` <br>*also thanksgiving_day* | `(y: int) -> time` | US Thanksgiving: fourth Thursday of November. | pure |
| `uk_bank_holiday_name` | `(t: time) -> text` | Name of the UK bank holiday on that date, or empty text. | pure |
| `us_federal_holiday_name` | `(t: time) -> text` | Name of the US federal holiday on that date, or empty text. | pure |
| `us_market_holiday_name` | `(t: time) -> text` | Name of the NYSE holiday on that date, or empty text. | pure |
| `veterans_day_observed` | `(y: int) -> time` | US Veterans Day holiday date: November 11, moved to Friday or Monday when it falls on a weekend. | pure |

### calendar/trading

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `add_trading_days` | `(t: time, n: int, cal: text = "nyse") -> time` | Move a date by n trading days (weekends and holidays skipped), forward or backward. | pure |
| `first_trading_day_of_month` | `(y: int, m: int, cal: text = "nyse") -> time` | First trading day of a month. | pure |
| `is_trading_day` | `(t: time, cal: text = "nyse") -> bool` | True when the date is a trading day: Monday to Friday and not a holiday of the calendar. | pure |
| `is_us_rth` <br>*also is_market_open* | `(t: time) -> bool` | True when the UTC instant falls inside US regular trading hours. | pure |
| `last_trading_day_of_month` | `(y: int, m: int, cal: text = "nyse") -> time` | Last trading day of a month. | pure |
| `next_trading_day` | `(t: time, cal: text = "nyse") -> time` | The next trading day after t. | pure |
| `prev_trading_day` | `(t: time, cal: text = "nyse") -> time` | The previous trading day before t. | pure |
| `trading_days_between` | `(t1: time, t2: time, cal: text = "nyse") -> int` | Number of trading days from t1 up to but not including t2. | pure |
| `trading_days_in_month` | `(y: int, m: int, cal: text = "nyse") -> int` | Number of trading days in a month. | pure |
| `us_market_close` | `(t: time) -> time` | The UTC instant of the New York close (16:00, or 13:00 on early-close days) on the trading day of t. | pure |
| `us_market_open` | `(t: time) -> time` | The UTC instant of the 09:30 New York open on the trading day of t. | pure |

### calendar/weekday

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `first_weekday_of_month` | `(y: int, m: int, wd: int) -> time` | The first occurrence of a weekday (0 = Monday ... 6 = Sunday) in a month. | pure |
| `last_weekday_of_month` | `(y: int, m: int, wd: int) -> time` | The last occurrence of a weekday (0 = Monday ... 6 = Sunday) in a month. | pure |
| `nth_weekday_of_month` | `(y: int, m: int, wd: int, n: int) -> time` | The n-th given weekday of a month, for example the third Friday. | pure |
| `week_of_month` | `(t: time) -> int` | Week number inside the month (1 to 6), weeks starting on Monday. | pure |

## changes

### changes/crossing

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `cross_above` <br>*also crossover, crosses_up* | `(a: float, b: float) -> float` | 1 on the row where a rises above b, otherwise 0. | stream |
| `cross_above_level` <br>*also crosses_up_level* | `(x: float, level: float) -> float` | 1 on the row where x rises through a fixed level, otherwise 0. | stream |
| `cross_below` <br>*also crossunder, crosses_down* | `(a: float, b: float) -> float` | 1 on the row where a falls below b, otherwise 0. | stream |
| `cross_below_level` <br>*also crosses_down_level* | `(x: float, level: float) -> float` | 1 on the row where x falls through a fixed level, otherwise 0. | stream |
| `cross_signal` <br>*also cross_direction* | `(a: float, b: float) -> float` | +1 when a crosses above b, -1 when it crosses below, 0 otherwise. | stream |
| `cum_sign_changes` <br>*also cum_zero_crossings* | `(x: float) -> float` | Total number of sign flips since the first row. | stream |
| `sign_changes` <br>*also rolling_sign_changes* | `(x: float, n: int) -> float` | Number of sign flips (positive <-> negative) among the last n rows. | stream |

### changes/events

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bars_since` <br>*also rows_since, since_true* | `(cond: bool) -> float` | Rows since a condition was last true (0 on a true row). | stream |
| `bars_since_change` <br>*also age_of_value* | `(x: float) -> float` | Rows since x last changed value (0 on a row where it changed). | stream |
| `changed` <br>*also value_changed* | `(x: float) -> float` | 1 when x differs from the previous row, else 0. | stream |

### changes/gaps

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `gap_pct` <br>*also opening_gap_pct* | `(open: float, close: float) -> float` | Opening gap as a fraction of the previous close. | stream |
| `opening_gap` <br>*also gap* | `(open: float, close: float) -> float` | Opening gap: today's open minus the previous close. | stream |
| `true_return` | `(high: float, low: float, close: float) -> float` | True range as a fraction of the previous close. | stream |

### changes/lag

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `abs_change` <br>*also absolute_change* | `(x: float, n: int = 1) -> float` | Absolute change over n rows: \|x - x[n rows ago]\|. | stream |
| `acceleration` | `(x: float, n: int = 1) -> float` | Second difference per squared lag: (x - 2 x[n ago] + x[2n ago]) / n^2. | stream |
| `avg_change` <br>*also change_per_row, mean_change* | `(x: float, n: int = 1) -> float` | Average change per row over the last n rows: (x - x[n rows ago]) / n. | stream |
| `change_sign` <br>*also direction, sign_of_change* | `(x: float, n: int = 1) -> float` | Direction of the change over n rows: +1 up, 0 unchanged, -1 down. | stream |
| `diff` <br>*also change, delta* | `(x: float, n: int = 1) -> float` | Change over n rows: x - x[n rows ago]. | stream |
| `diff2` <br>*also second_difference* | `(x: float, n: int = 1) -> float` | Second difference at lag n: x - 2 x[n ago] + x[2n ago]. | stream |
| `down_move` <br>*also loss* | `(x: float) -> float` | Downward move since the previous row: max(previous x - x, 0). | stream |
| `log_change` <br>*also log_diff, log_roc* | `(x: float, n: int = 1) -> float` | Log return over n rows: ln(x / x[n rows ago]). | stream |
| `pct_change` <br>*also pct_chg, fractional_change_n* | `(x: float, n: int = 1) -> float` | Fractional change over n rows: x / x[n rows ago] - 1. | stream |
| `roc` <br>*also rate_of_change* | `(x: float, n: int = 1) -> float` | Rate of change in percent: 100 * (x / x[n rows ago] - 1). | stream |
| `rocr` <br>*also rate_of_change_ratio* | `(x: float, n: int = 1) -> float` | Ratio of x to its value n rows ago: x / x[n rows ago]. | stream |
| `rocr100` | `(x: float, n: int = 1) -> float` | 100 * x / x[n rows ago]: price as a percentage of its value n rows ago. | stream |
| `up_move` <br>*also gain* | `(x: float) -> float` | Upward move since the previous row: max(x - previous x, 0). | stream |

### changes/rebase

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `change_since_open` <br>*also since_open* | `(x: float, reset: bool) -> float` | Change in x since the last reset row (for example since the session open). | stream |
| `normalize_first` <br>*also rebase_first, index_to_base* | `(x: float, base: float = 100.0) -> float` | Rebase a series so that its first valid value equals base (default 100). | stream |
| `pct_since_open` | `(x: float, reset: bool) -> float` | Fractional change in x since the last reset row (for example since the session open). | stream |

### changes/streaks

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `consecutive_false` <br>*also false_run* | `(cond: bool) -> float` | Length of the current run of false rows (0 when the condition is true). | stream |
| `consecutive_true` <br>*also true_run* | `(cond: bool) -> float` | Length of the current run of true rows (0 when the condition is false). | stream |
| `streak` <br>*also signed_streak, run_length* | `(x: float) -> float` | Signed streak: +k after k rises in a row, -k after k falls, 0 when unchanged. | stream |
| `streak_down` <br>*also down_streak* | `(x: float) -> float` | Number of consecutive falls in x ending on this row. | stream |
| `streak_up` <br>*also up_streak* | `(x: float) -> float` | Number of consecutive rises in x ending on this row. | stream |

## charting

### charting/heikin_ashi

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `ha_close` | `(open: float, high: float, low: float, close: float) -> float` | Heikin-Ashi close as a single value. | stream |
| `ha_high` | `(open: float, high: float, low: float, close: float) -> float` | Heikin-Ashi high as a single value. | stream |
| `ha_low` | `(open: float, high: float, low: float, close: float) -> float` | Heikin-Ashi low as a single value. | stream |
| `ha_open` | `(open: float, high: float, low: float, close: float) -> float` | Heikin-Ashi open as a single value. | stream |
| `heikin_ashi` <br>*also heiken_ashi* | `(open: float, high: float, low: float, close: float) -> (open: float, high: float, low: float, close: float)` | Heikin-Ashi candles: smoothed (open, high, low, close). | stream |

## combinatorics

### combinatorics/counting

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bell_number` | `(n: int) -> int` | Bell number B(n): the number of set partitions of n items (1, 1, 2, 5, 15, 52, ...). | pure |
| `catalan_number` | `(n: int) -> int` | Catalan number C(n) = binomial(2n, n) / (n + 1): 1, 1, 2, 5, 14, 42, ... | pure |
| `derangements` | `(n: int) -> int` | Number of derangements (permutations with no fixed point) of n items: 1, 0, 1, 2, 9, 44, ... | pure |
| `eulerian_number` | `(n: int, k: int) -> int` | Eulerian number A(n, k): permutations of n items with exactly k ascents. | pure |
| `multinomial_coefficient` | `(ks: ints) -> int` | Multinomial coefficient (k1 + k2 + ...)! / (k1! k2! ...): ways to split into given group sizes. | series |
| `narayana_number` | `(n: int, k: int) -> int` | Narayana number N(n, k) = C(n, k) C(n, k-1) / n: Dyck paths of semilength n with k peaks. | pure |
| `necklace_count` | `(n: int, k: int) -> int` | Number of necklaces of n beads in k colours, counting rotations as the same. | pure |
| `partitions_into_k_parts` | `(n: int, k: int) -> int` | Number of ways to write n as a sum of exactly k positive integers, order ignored. | pure |
| `stirling1` | `(n: int, k: int) -> int` | Unsigned Stirling number of the first kind c(n, k): permutations of n items with k cycles. | pure |
| `stirling2` | `(n: int, k: int) -> int` | Stirling number of the second kind S(n, k): ways to split n items into k non-empty groups. | pure |

### combinatorics/permutations

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `combination_rank` | `(c: ints, n: int) -> int` | 0-based lexicographic rank of a combination (increasing values in 0 .. n-1) among all C(n, k). | series |
| `combination_unrank` | `(n: int, k: int, rank: int) -> ints` | The k-combination of 0 .. n-1 with the given 0-based lexicographic rank. | pure |
| `combinations_list` | `(n: int, k: int) -> matrix` | All k-combinations of 0 .. n-1, one per row, in lexicographic order. | pure |
| `next_permutation` | `(a: ints) -> ints` | Next permutation of a sequence in lexicographic order (repeats allowed); empty after the last. | series |
| `permutation_rank` | `(p: ints) -> int` | 0-based lexicographic rank of a permutation of 0 .. n-1 (n <= 20). | series |
| `permutation_unrank` | `(n: int, rank: int) -> ints` | Permutation of 0 .. n-1 with the given 0-based lexicographic rank (n <= 20). | pure |
| `permutations_list` | `(n: int) -> matrix` | All n! permutations of 0 .. n-1, one per row, in lexicographic order. | pure |

## datetime

### datetime/arithmetic

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `add_days` | `(t: time, x: float) -> time` | Add days to a time (negative to subtract). | pure |
| `add_hours` | `(t: time, x: float) -> time` | Add hours to a time (negative to subtract). | pure |
| `add_microseconds` | `(t: time, n: int) -> time` | Add microseconds to a time (negative to subtract). | pure |
| `add_milliseconds` | `(t: time, n: int) -> time` | Add milliseconds to a time (negative to subtract). | pure |
| `add_minutes` | `(t: time, x: float) -> time` | Add minutes to a time (negative to subtract). | pure |
| `add_months` | `(t: time, n: int) -> time` | Add calendar months, clipping the day to the end of shorter months. | pure |
| `add_nanoseconds` | `(t: time, n: int) -> time` | Add nanoseconds to a time (negative to subtract). | pure |
| `add_quarters` | `(t: time, n: int) -> time` | Add calendar quarters (3 months each), clipping like add_months. | pure |
| `add_seconds` | `(t: time, x: float) -> time` | Add seconds to a time (negative to subtract). | pure |
| `add_weeks` | `(t: time, x: float) -> time` | Add weeks to a time (negative to subtract). | pure |
| `add_years` | `(t: time, n: int) -> time` | Add calendar years; Feb 29 clips to Feb 28 in non-leap years. | pure |
| `hours_between` | `(t1: time, t2: time) -> float` | Hours from t1 to t2 (fractional, signed). | pure |
| `minutes_between` | `(t1: time, t2: time) -> float` | Minutes from t1 to t2 (fractional, signed). | pure |
| `months_between` | `(t1: time, t2: time) -> int` | Whole calendar months from t1 to t2 (truncated toward zero). | pure |
| `seconds_between` | `(t1: time, t2: time) -> float` | Seconds from t1 to t2 (fractional, signed). | pure |
| `time_diff` | `(t1: time, t2: time, unit: text) -> float` | Elapsed time t2 - t1 expressed in a unit (fractional). | pure |
| `weeks_between` | `(t1: time, t2: time) -> float` | Weeks (7 x 24 h) from t1 to t2 (fractional, signed). | pure |
| `years_between` | `(t1: time, t2: time) -> int` | Whole calendar years from t1 to t2 (truncated toward zero). | pure |

### datetime/clock

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `clock_add_minutes` | `(c: clock, m: float) -> clock` | Add minutes to a clock, wrapping around midnight. | pure |
| `clock_add_seconds` | `(c: clock, s: float) -> clock` | Add seconds to a clock, wrapping around midnight. | pure |
| `clock_diff_seconds` | `(c1: clock, c2: clock) -> float` | Signed seconds from clock c1 to c2 within the same day. | pure |
| `clock_from_hhmmss` | `(n: int) -> clock` | Convert an integer such as 93015 (09:30:15) to a clock. | pure |
| `clock_from_hms` | `(h: int, m: int, s: float = 0) -> clock` | Build a clock (time of day) from hours, minutes and seconds. | pure |
| `clock_from_seconds` | `(s: float) -> clock` | Clock from seconds since midnight (0 <= s < 86400). | pure |
| `clock_hour` | `(c: clock) -> int` | Hour 0-23 of a clock. | pure |
| `clock_minute` | `(c: clock) -> int` | Minute 0-59 of a clock. | pure |
| `clock_of` | `(t: time) -> clock` | Time of day (nanoseconds since midnight UTC) of a time. | pure |
| `clock_second` | `(c: clock) -> int` | Whole second 0-59 of a clock. | pure |
| `clock_to_seconds` | `(c: clock) -> float` | Seconds since midnight as a float. | pure |
| `day_fraction` | `(t: time) -> float` | Fraction of the UTC day elapsed, in [0, 1). | pure |
| `format_clock` | `(c: clock) -> text` | Format a clock as HH:MM:SS, with fractional seconds only when non-zero. | pure |
| `is_valid_clock` | `(c: clock) -> bool` | True when a clock value lies within one day (0 <= c < 24 h). | pure |
| `parse_clock` | `(s: text) -> clock` | Parse a time of day such as 09:30, 16:00:15.5 or 9:30 PM. | pure |
| `time_between_clocks` | `(c1: clock, c2: clock) -> float` | Forward duration in seconds from clock c1 to the next occurrence of c2. | pure |
| `with_clock` | `(t: time, c: clock) -> time` | Replace the time of day of a time with a clock value (same UTC date). | pure |

### datetime/components

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `day` | `(t: time) -> int` | Day of the month 1-31 of a time (UTC). | pure |
| `day_of_year` <br>*also doy* | `(t: time) -> int` | Ordinal day of the year, 1-366. | pure |
| `days_between` | `(t1: time, t2: time) -> int` | Whole calendar days from the date of t1 to the date of t2 (UTC dates). | pure |
| `days_in_month` | `(y: int, m: int) -> int` | Number of days in a month of a year (28-31). | pure |
| `days_in_year` | `(y: int) -> int` | 365 or 366 depending on the leap-year rule. | pure |
| `hour` | `(t: time) -> int` | Hour 0-23 of a time (UTC). | pure |
| `is_leap_year` <br>*also leap_year* | `(y: int) -> bool` | True when the Gregorian year is a leap year. | pure |
| `is_weekday` | `(t: time) -> bool` | True when the UTC date is Monday to Friday. | pure |
| `is_weekend` | `(t: time) -> bool` | True when the UTC date is a Saturday or Sunday. | pure |
| `iso_weekday` | `(t: time) -> int` | ISO day of the week, 1 = Monday ... 7 = Sunday. | pure |
| `iso_year` | `(t: time) -> int` | ISO 8601 week-numbering year. | pure |
| `microsecond` | `(t: time) -> int` | Microsecond part 0-999999 of the sub-second fraction. | pure |
| `millisecond` | `(t: time) -> int` | Millisecond part 0-999 of the sub-second fraction. | pure |
| `minute` | `(t: time) -> int` | Minute 0-59 of a time (UTC). | pure |
| `month` | `(t: time) -> int` | Month number 1-12 of a time (UTC). | pure |
| `month_end_day` | `(t: time) -> int` | Number of days in the month of the time (28-31). | pure |
| `month_name` | `(t: time) -> text` | English month name, such as March. | pure |
| `month_short` | `(t: time) -> text` | Three-letter month abbreviation, such as Mar. | pure |
| `nanosecond` | `(t: time) -> int` | Nanosecond part 0-999999999 of the sub-second fraction. | pure |
| `quarter` | `(t: time) -> int` | Calendar quarter 1-4. | pure |
| `same_day` | `(t1: time, t2: time) -> bool` | True when both times fall on the same UTC calendar date. | pure |
| `same_month` | `(t1: time, t2: time) -> bool` | True when both times are in the same month of the same year. | pure |
| `same_year` | `(t1: time, t2: time) -> bool` | True when both times are in the same calendar year. | pure |
| `second` | `(t: time) -> int` | Whole second 0-59 of a time (UTC). | pure |
| `week_of_year` <br>*also iso_week* | `(t: time) -> int` | ISO 8601 week number 1-53. | pure |
| `weekday` <br>*also day_of_week* | `(t: time) -> int` | Day of the week as 0 = Monday ... 6 = Sunday. | pure |
| `weekday_name` | `(t: time) -> text` | English weekday name, such as Friday. | pure |
| `weekday_short` | `(t: time) -> text` | Three-letter weekday abbreviation, such as Fri. | pure |
| `year` | `(t: time) -> int` | Calendar year of a time (UTC). | pure |

### datetime/construct

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `from_yyyymmdd` | `(n: int) -> time` | Convert an integer such as 20240315 to a date (midnight UTC). | pure |
| `hhmmss` | `(t: time) -> int` | Encode the UTC time of day as an integer such as 93015. | pure |
| `is_valid_time` | `(t: time) -> bool` | True unless the time is the invalid sentinel (INT64_MIN). | pure |
| `make_date` | `(y: int, mo: int, d: int) -> time` | Build a date (midnight UTC) from year, month and day. | pure |
| `make_time` <br>*also datetime_from_parts* | `(y: int, mo: int, d: int, h: int = 0, mi: int = 0, s: int = 0, ns: int = 0) -> time` | Build a UTC time from year, month, day, hour, minute, second and nanosecond. | pure |
| `yyyymmdd` | `(t: time) -> int` | Encode the UTC date as an integer such as 20240315. | pure |

### datetime/format

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `format_date` | `(t: time) -> text` | Date text such as 2024-03-15 (UTC). | pure |
| `format_iso` | `(t: time) -> text` | ISO 8601 text such as 2024-03-15T09:30:00Z (UTC). | pure |
| `format_time` | `(t: time, fmt: text) -> text` | Format a UTC time with a strftime-style pattern. | pure |

### datetime/misc

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `format_duration` | `(seconds: float) -> text` | Human-readable duration such as 1d 2h 3m 4.5s. | pure |
| `fractional_year` | `(t: time) -> float` | Decimal year such as 2024.5 (year plus elapsed fraction of that year). | pure |
| `max_time` | `(a: time, b: time) -> time` | The later of two times (invalid if either is invalid). | pure |
| `min_time` | `(a: time, b: time) -> time` | The earlier of two times (invalid if either is invalid). | pure |
| `month_from_name` | `(name: text) -> int` | Month number 1-12 from an English month name or abbreviation. | pure |
| `next_weekday` | `(t: time, wd: int) -> time` | The next date strictly after t that is weekday wd (0 = Monday), same time of day. | pure |
| `parse_duration` | `(s: text) -> float` | Parse a duration such as 1h30m, 90 minutes or 01:30:00 into seconds. | pure |
| `prev_weekday` | `(t: time, wd: int) -> time` | The previous date strictly before t that is weekday wd (0 = Monday), same time of day. | pure |
| `weekday_from_name` | `(name: text) -> int` | Weekday number (0 = Monday) from an English name or abbreviation. | pure |

### datetime/parse

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `parse_iso` | `(s: text) -> time` | Parse ISO 8601 text (date, date-time, optional fraction and zone) to a UTC time. | pure |
| `parse_time` | `(s: text, fmt: text) -> time` | Parse text with a strptime-style pattern into a UTC time. | pure |

### datetime/periods

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `end_of_day` | `(t: time) -> time` | Last nanosecond (23:59:59.999999999) of the date. | pure |
| `end_of_month` | `(t: time) -> time` | Last nanosecond of the last day of the month. | pure |
| `end_of_quarter` | `(t: time) -> time` | Last nanosecond of the last day of the calendar quarter. | pure |
| `end_of_week` | `(t: time) -> time` | Last nanosecond of the Sunday ending the ISO week. | pure |
| `end_of_year` | `(t: time) -> time` | Last nanosecond of December 31 of the time's year. | pure |
| `start_of_day` <br>*also midnight, date_of* | `(t: time) -> time` | Midnight (00:00:00 UTC) at the start of the date. | pure |
| `start_of_hour` | `(t: time) -> time` | The time truncated to the hour. | pure |
| `start_of_minute` | `(t: time) -> time` | The time truncated to the minute. | pure |
| `start_of_month` | `(t: time) -> time` | First day of the month at 00:00 UTC. | pure |
| `start_of_quarter` | `(t: time) -> time` | First day of the calendar quarter at 00:00 UTC. | pure |
| `start_of_week` | `(t: time) -> time` | Monday 00:00 UTC of the ISO week containing the time. | pure |
| `start_of_year` | `(t: time) -> time` | January 1 at 00:00 UTC of the time's year. | pure |

### datetime/rounding

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `ceil_time` | `(t: time, n: int, unit: text) -> time` | Round a time up to a multiple of n units (next bar boundary). | pure |
| `floor_time` | `(t: time, n: int, unit: text) -> time` | Round a time down to a multiple of n units (bar start). | pure |
| `round_time` | `(t: time, n: int, unit: text) -> time` | Round a time to the nearest multiple of n units (ties round up). | pure |

### datetime/session

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `globex_trading_day` | `(t: time) -> time` | CME Globex trading date of a UTC time (session opens 18:00 New York the evening before). | pure |
| `in_session` | `(t: time, start: clock, end: clock) -> bool` | True when the UTC time of day is in [start, end); handles overnight sessions. | pure |
| `in_session_zone` | `(t: time, start: clock, end: clock, zone: text) -> bool` | Like in_session, but start and end are wall-clock times in a time zone. | pure |
| `in_us_rth_hours` | `(t: time) -> bool` | True Monday-Friday 09:30-16:00 New York time (holidays ignored). | pure |
| `session_day` | `(t: time, utc_offset_sec: int, rollover: clock) -> time` | Trading-day label: date whose session contains t, with a daily rollover at a local clock time. | pure |

### datetime/unix

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `from_unix_float` | `(s: float) -> time` | Convert fractional Unix seconds to a time (rounded to the nearest nanosecond). | pure |
| `from_unix_ms` | `(x: int) -> time` | Convert Unix milliseconds to a time. | pure |
| `from_unix_ns` | `(x: int) -> time` | Convert Unix nanoseconds to a time. | pure |
| `from_unix_seconds` | `(x: int) -> time` | Convert Unix seconds to a time. | pure |
| `from_unix_us` | `(x: int) -> time` | Convert Unix microseconds to a time. | pure |
| `to_unix_ms` | `(t: time) -> int` | Unix milliseconds since 1970-01-01T00:00:00Z (floored). | pure |
| `to_unix_ns` | `(t: time) -> int` | Unix nanoseconds since 1970-01-01T00:00:00Z (floored). | pure |
| `to_unix_seconds` | `(t: time) -> int` | Unix seconds since 1970-01-01T00:00:00Z (floored). | pure |
| `to_unix_us` | `(t: time) -> int` | Unix microseconds since 1970-01-01T00:00:00Z (floored). | pure |
| `unix_seconds_float` | `(t: time) -> float` | Unix time in seconds as a float, with fractional part. | pure |

### datetime/zones

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `convert_zone` | `(local: time, from_zone_name: text, to_zone_name: text) -> time` | Convert a wall-clock time from one zone to another (both as naive times). | pure |
| `from_berlin` | `(local: time) -> time` | UTC instant for a naive wall-clock time in Berlin (CET/CEST). | pure |
| `from_chicago` | `(local: time) -> time` | UTC instant for a naive wall-clock time in Chicago (US Central). | pure |
| `from_hong_kong` | `(local: time) -> time` | UTC instant for a naive wall-clock time in Hong Kong (HKT). | pure |
| `from_london` | `(local: time) -> time` | UTC instant for a naive wall-clock time in London (GMT/BST). | pure |
| `from_los_angeles` | `(local: time) -> time` | UTC instant for a naive wall-clock time in Los Angeles (US Pacific). | pure |
| `from_new_york` | `(local: time) -> time` | UTC instant for a naive wall-clock time in New York (US Eastern). | pure |
| `from_singapore` | `(local: time) -> time` | UTC instant for a naive wall-clock time in Singapore (SGT). | pure |
| `from_sydney` | `(local: time) -> time` | UTC instant for a naive wall-clock time in Sydney (AEST/AEDT). | pure |
| `from_tokyo` | `(local: time) -> time` | UTC instant for a naive wall-clock time in Tokyo (JST, no daylight saving). | pure |
| `from_zone` | `(local: time, zone: text) -> time` | Interpret a naive wall-clock time as local time in a zone and return the UTC instant. | pure |
| `from_zone_offset` | `(local: time, offset_sec: int) -> time` | Convert a naive wall-clock time with a fixed UTC offset (seconds) back to UTC. | pure |
| `is_dst` | `(t: time, zone: text) -> bool` | True when daylight saving time is in effect in the zone at a UTC instant. | pure |
| `is_valid_zone` | `(zone: text) -> bool` | True when the zone name or fixed offset is recognised. | pure |
| `to_berlin` | `(t: time) -> time` | Wall-clock time in Berlin (CET/CEST) for a UTC time. | pure |
| `to_chicago` | `(t: time) -> time` | Wall-clock time in Chicago (US Central) for a UTC time. | pure |
| `to_hong_kong` | `(t: time) -> time` | Wall-clock time in Hong Kong (HKT) for a UTC time. | pure |
| `to_london` | `(t: time) -> time` | Wall-clock time in London (GMT/BST) for a UTC time. | pure |
| `to_los_angeles` | `(t: time) -> time` | Wall-clock time in Los Angeles (US Pacific) for a UTC time. | pure |
| `to_new_york` | `(t: time) -> time` | Wall-clock time in New York (US Eastern) for a UTC time. | pure |
| `to_singapore` | `(t: time) -> time` | Wall-clock time in Singapore (SGT) for a UTC time. | pure |
| `to_sydney` | `(t: time) -> time` | Wall-clock time in Sydney (AEST/AEDT) for a UTC time. | pure |
| `to_tokyo` | `(t: time) -> time` | Wall-clock time in Tokyo (JST, no daylight saving) for a UTC time. | pure |
| `to_zone` | `(t: time, zone: text) -> time` | Wall-clock time in a zone, as a naive time value (shift of the UTC instant by the zone offset). | pure |
| `to_zone_offset` | `(t: time, offset_sec: int) -> time` | Shift a UTC time by a fixed offset in seconds (naive local wall clock). | pure |
| `utc_offset_seconds` | `(t: time, zone: text) -> int` | UTC offset in seconds in force in a zone at a UTC instant (east positive). | pure |
| `zone_abbrev` | `(t: time, zone: text) -> text` | Zone abbreviation in force at the instant, such as EST, EDT, BST, CET, AEDT. | pure |

## elementary

### elementary/activation

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `elu` | `(x: float, alpha: float = 1.0) -> float` | Exponential linear unit. | pure |
| `gelu` | `(x: float) -> float` | Gaussian error linear unit, x * Phi(x). | pure |
| `gelu_tanh` | `(x: float) -> float` | Fast tanh approximation of gelu. | pure |
| `hard_sigmoid` | `(x: float) -> float` | Piecewise-linear sigmoid: clamp(x / 6 + 0.5, 0, 1). | pure |
| `hard_swish` | `(x: float) -> float` | x * hard_sigmoid(x), cheap swish. | pure |
| `hard_tanh` | `(x: float) -> float` | x limited to [-1, 1]. | pure |
| `leaky_relu` | `(x: float, alpha: float = 0.01) -> float` | relu with a small slope alpha for negative inputs. | pure |
| `lecun_tanh` | `(x: float) -> float` | LeCun's scaled tanh, 1.7159 * tanh(2x/3). | pure |
| `logit` | `(p: float) -> float` | Log-odds of a probability, ln(p / (1 - p)). | pure |
| `mish` | `(x: float) -> float` | Mish activation, x * tanh(softplus(x)). | pure |
| `relu` <br>*also positive_part* | `(x: float) -> float` | Rectified linear unit: max(0, x). | pure |
| `relu6` | `(x: float) -> float` | relu capped at 6: min(max(0, x), 6). | pure |
| `selu` | `(x: float) -> float` | Scaled exponential linear unit (self-normalising). | pure |
| `sigmoid` <br>*also logistic, expit* | `(x: float) -> float` | Logistic sigmoid, 1 / (1 + e^-x), squashing any number into (0, 1). | pure |
| `signed_expm1` | `(x: float) -> float` | Inverse of signed_log1p: sign(x) * (e^\|x\| - 1). | pure |
| `signed_log1p` | `(x: float) -> float` | Sign-preserving log: sign(x) * ln(1 + \|x\|). | pure |
| `signed_pow` | `(x: float, p: float) -> float` | Sign-preserving power: sign(x) * \|x\|^p. | pure |
| `signed_sqrt` | `(x: float) -> float` | Sign-preserving square root: sign(x) * sqrt(\|x\|). | pure |
| `softplus` | `(x: float) -> float` | Smooth ramp ln(1 + e^x), a smooth version of relu. | pure |
| `softsign` | `(x: float) -> float` | x / (1 + \|x\|), a polynomially saturating tanh-like curve. | pure |
| `swish` <br>*also silu* | `(x: float, beta: float = 1.0) -> float` | x * sigmoid(beta * x), a smooth self-gated activation. | pure |

### elementary/algebra

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `quadratic_discriminant` | `(a: float, b: float, c: float) -> float` | Discriminant b^2 - 4ac of a quadratic. | pure |
| `quadratic_roots` | `(a: float, b: float, c: float) -> (low: float, high: float)` | Real roots of a x^2 + b x + c = 0, smaller first. | pure |
| `quadratic_vertex` | `(a: float, b: float, c: float) -> (x: float, y: float)` | Vertex (turning point) of the parabola y = a x^2 + b x + c. | pure |

### elementary/angles

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `angle_diff_deg` | `(from: float, to: float) -> float` | Shortest signed turn from one heading to another, in degrees (-180, 180]. | pure |
| `angle_diff_rad` | `(from: float, to: float) -> float` | Shortest signed turn from one angle to another, in radians (-pi, pi]. | pure |
| `deg2grad` | `(x: float) -> float` | Degrees to gradians (gon). | pure |
| `deg2rad` <br>*also to_radians, radians* | `(x: float) -> float` | Degrees to radians. | pure |
| `deg2turns` | `(x: float) -> float` | Degrees to full turns. | pure |
| `dms_to_deg` | `(d: float, m: float, s: float) -> float` | Degrees, arc-minutes and arc-seconds to decimal degrees. | pure |
| `grad2deg` | `(x: float) -> float` | Gradians (gon) to degrees. | pure |
| `grad2rad` | `(x: float) -> float` | Gradians (gon) to radians. | pure |
| `rad2deg` <br>*also to_degrees, degrees* | `(x: float) -> float` | Radians to degrees. | pure |
| `rad2grad` | `(x: float) -> float` | Radians to gradians (gon). | pure |
| `rad2turns` | `(x: float) -> float` | Radians to full turns. | pure |
| `turns2deg` | `(x: float) -> float` | Full turns to degrees. | pure |
| `turns2rad` | `(x: float) -> float` | Full turns to radians. | pure |
| `wrap_degrees` | `(x: float) -> float` | Wraps an angle in degrees into [0, 360). | pure |
| `wrap_degrees_signed` | `(x: float) -> float` | Wraps an angle in degrees into [-180, 180). | pure |
| `wrap_radians` | `(x: float) -> float` | Wraps an angle in radians into [0, 2*pi). | pure |
| `wrap_radians_signed` | `(x: float) -> float` | Wraps an angle in radians into [-pi, pi). | pure |

### elementary/basic

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `abs` <br>*also absolute* | `(x: float) -> float` | Absolute value (distance from zero). | pure |
| `abs` | `(x: int) -> int` | Absolute value of a whole number. | pure |
| `abs_diff` | `(a: float, b: float) -> float` | Distance between two numbers, \|a - b\|. | pure |
| `approx_equal` <br>*also is_close* | `(a: float, b: float, rel_tol: float = 1e-9, abs_tol: float = 0.0) -> bool` | True if a and b agree within a relative or absolute tolerance. | pure |
| `cbrt` | `(x: float) -> float` | Cube root, real-valued for negative numbers. | pure |
| `clamp` <br>*also clip* | `(x: float, lo: float, hi: float) -> float` | Limits x to the range [lo, hi]. | pure |
| `clamp` | `(x: int, lo: int, hi: int) -> int` | Limits a whole number to the range [lo, hi]. | pure |
| `clamp01` <br>*also saturate* | `(x: float) -> float` | Limits x to the range [0, 1]. | pure |
| `copysign` | `(x: float, s: float) -> float` | Magnitude of x with the sign of s. | pure |
| `cube` | `(x: float) -> float` | x cubed. | pure |
| `cube` | `(x: int) -> int` | A whole number cubed. | pure |
| `exp` | `(x: float) -> float` | e raised to x. | pure |
| `exp10` <br>*also pow10* | `(x: float) -> float` | 10 raised to x. | pure |
| `exp2` | `(x: float) -> float` | 2 raised to x. | pure |
| `expm1` | `(x: float) -> float` | exp(x) - 1, accurate for tiny x. | pure |
| `fma` | `(x: float, y: float, z: float) -> float` | x * y + z with a single rounding. | pure |
| `hypot` | `(x: float, y: float) -> float` | Length of the hypotenuse, sqrt(x^2 + y^2), without overflow. | pure |
| `hypot3` | `(x: float, y: float, z: float) -> float` | Length of a 3D vector, sqrt(x^2 + y^2 + z^2), without overflow. | pure |
| `int_pow` <br>*also ipow* | `(base: int, exp: int) -> int` | Exact whole-number power. | pure |
| `max` | `(a: float, b: float) -> float` | Larger of two numbers. | pure |
| `max` | `(a: int, b: int) -> int` | Larger of two whole numbers. | pure |
| `max3` | `(a: float, b: float, c: float) -> float` | Largest of three numbers. | pure |
| `max3` | `(a: int, b: int, c: int) -> int` | Largest of three whole numbers. | pure |
| `median3` | `(a: float, b: float, c: float) -> float` | Middle value of three numbers. | pure |
| `min` | `(a: float, b: float) -> float` | Smaller of two numbers. | pure |
| `min` | `(a: int, b: int) -> int` | Smaller of two whole numbers. | pure |
| `min3` | `(a: float, b: float, c: float) -> float` | Smallest of three numbers. | pure |
| `min3` | `(a: int, b: int, c: int) -> int` | Smallest of three whole numbers. | pure |
| `nth_root` | `(x: float, n: int) -> float` | The n-th root of x. | pure |
| `pow` <br>*also power* | `(x: float, y: float) -> float` | x raised to the power y. | pure |
| `reciprocal` | `(x: float) -> float` | One divided by x. | pure |
| `sign` <br>*also signum* | `(x: float) -> float` | Sign of a number: -1, 0 or 1. | pure |
| `sign` | `(x: int) -> int` | Sign of a whole number: -1, 0 or 1. | pure |
| `sqrt` | `(x: float) -> float` | Square root. | pure |
| `square` | `(x: float) -> float` | x squared. | pure |
| `square` | `(x: int) -> int` | A whole number squared. | pure |

### elementary/growth

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `compound_growth` | `(principal: float, rate: float, periods: float) -> float` | Value after compounding a rate for a number of periods. | pure |
| `compound_periods` | `(start: float, end: float, rate: float) -> float` | How many periods growing at rate takes start to end. | pure |
| `compound_rate` | `(start: float, end: float, periods: float) -> float` | Constant rate per period that grows start into end (CAGR). | pure |
| `continuous_growth` | `(principal: float, rate: float, t: float) -> float` | Value under continuous compounding: principal * e^(rate * t). | pure |
| `continuous_rate` | `(effective: float) -> float` | Continuously compounded rate equivalent to an effective rate: ln(1 + effective). | pure |
| `effective_rate` | `(nominal: float, periods_per_year: float) -> float` | Effective annual rate from a nominal rate compounded several times a year. | pure |
| `rule_of_72` | `(rate_percent: float) -> float` | Quick estimate of doubling time: 72 / rate in percent. | pure |

### elementary/hyperbolic

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `acosh` <br>*also arccosh* | `(x: float) -> float` | Inverse hyperbolic cosine. | pure |
| `acoth` <br>*also arccoth* | `(x: float) -> float` | Inverse hyperbolic cotangent. | pure |
| `acsch` <br>*also arccsch* | `(x: float) -> float` | Inverse hyperbolic cosecant. | pure |
| `asech` <br>*also arcsech* | `(x: float) -> float` | Inverse hyperbolic secant. | pure |
| `asinh` <br>*also arcsinh* | `(x: float) -> float` | Inverse hyperbolic sine. | pure |
| `atanh` <br>*also arctanh* | `(x: float) -> float` | Inverse hyperbolic tangent. | pure |
| `cosh` | `(x: float) -> float` | Hyperbolic cosine. | pure |
| `coth` | `(x: float) -> float` | Hyperbolic cotangent, 1 / tanh(x). | pure |
| `csch` | `(x: float) -> float` | Hyperbolic cosecant, 1 / sinh(x). | pure |
| `sech` | `(x: float) -> float` | Hyperbolic secant, 1 / cosh(x). | pure |
| `sinh` | `(x: float) -> float` | Hyperbolic sine. | pure |
| `tanh` | `(x: float) -> float` | Hyperbolic tangent. | pure |

### elementary/inspection

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bits_to_float` | `(bits: int) -> float` | The float whose raw IEEE 754 bit pattern is the given int. | pure |
| `exponent` | `(x: float) -> int` | Binary exponent of x such that x = mantissa * 2^exponent. | pure |
| `float_to_bits` | `(x: float) -> int` | The raw 64-bit IEEE 754 pattern of x as an int. | pure |
| `if_nan` <br>*also coalesce, fill_nan* | `(x: float, fallback: float) -> float` | x, or fallback when x is NaN. | pure |
| `is_finite` | `(x: float) -> bool` | True if x is a normal number (not NaN and not infinite). | pure |
| `is_inf` | `(x: float) -> bool` | True if x is positive or negative infinity. | pure |
| `is_nan` | `(x: float) -> bool` | True if x is not a number. | pure |
| `is_whole` | `(x: float) -> bool` | True if x has no fractional part. | pure |
| `ldexp` | `(m: float, e: int) -> float` | m * 2^e, computed exactly. | pure |
| `mantissa` | `(x: float) -> float` | Fraction part of x written as mantissa * 2^exponent (mantissa in [0.5, 1)). | pure |
| `nan_to_num` | `(x: float, fill: float = 0.0) -> float` | Replaces NaN with fill and infinities with the largest finite numbers. | pure |
| `next_after` | `(x: float, toward: float) -> float` | The next representable float from x in the direction of toward. | pure |
| `next_float` | `(x: float) -> float` | The next representable float above x. | pure |
| `prev_float` | `(x: float) -> float` | The next representable float below x. | pure |
| `safe_div` | `(a: float, b: float, fallback: float = 0.0) -> float` | a / b, or fallback when b is zero. | pure |
| `ulp` | `(x: float) -> float` | Gap between x and the next larger representable float. | pure |

### elementary/interpolation

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `heaviside` | `(x: float) -> float` | Step function: 0 below zero, 1 above, 0.5 at zero. | pure |
| `inverse_lerp` | `(a: float, b: float, v: float) -> float` | Position of v between a and b as a fraction. | pure |
| `lerp` | `(a: float, b: float, t: float) -> float` | Linear interpolation between a and b. | pure |
| `remap` | `(x: float, in_lo: float, in_hi: float, out_lo: float, out_hi: float) -> float` | Maps x from one range onto another. | pure |
| `smootherstep` | `(edge0: float, edge1: float, x: float) -> float` | Smoother 0-to-1 ramp (quintic, zero first and second slope at the ends). | pure |
| `smoothstep` | `(edge0: float, edge1: float, x: float) -> float` | Smooth 0-to-1 ramp between two edges (cubic). | pure |
| `wrap` | `(x: float, lo: float, hi: float) -> float` | Wraps x into the half-open range [lo, hi). | pure |

### elementary/logs

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `log` <br>*also ln* | `(x: float) -> float` | Natural logarithm (base e). | pure |
| `log10` | `(x: float) -> float` | Base-10 logarithm. | pure |
| `log1p` | `(x: float) -> float` | log(1 + x), accurate for tiny x. | pure |
| `log2` | `(x: float) -> float` | Base-2 logarithm. | pure |
| `log_base` | `(x: float, base: float) -> float` | Logarithm of x to an arbitrary base. | pure |
| `logaddexp` | `(a: float, b: float) -> float` | log(exp(a) + exp(b)) without overflow. | pure |
| `xlogy` | `(x: float, y: float) -> float` | x * log(y), defined as 0 when x is 0. | pure |

### elementary/means

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `geometric_mean2` | `(a: float, b: float) -> float` | Geometric mean of two numbers, sqrt(a * b). | pure |
| `harmonic_mean2` | `(a: float, b: float) -> float` | Harmonic mean of two numbers, 2ab / (a + b). | pure |
| `mean2` <br>*also midpoint* | `(a: float, b: float) -> float` | Midpoint (arithmetic mean) of two numbers. | pure |
| `rms2` | `(a: float, b: float) -> float` | Root mean square of two numbers. | pure |
| `weighted_mean2` | `(a: float, b: float, weight_a: float, weight_b: float) -> float` | Weighted average of two values. | pure |

### elementary/percent

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `add_percent` | `(x: float, pct: float) -> float` | x increased by pct percent. | pure |
| `fractional_change` | `(a: float, b: float) -> float` | Change from a to b as a fraction of \|a\| (0.25 means +25%). | pure |
| `log_return` | `(a: float, b: float) -> float` | Logarithmic return ln(b / a). | pure |
| `percent_change` | `(a: float, b: float) -> float` | Change from a to b as a percentage of \|a\|. | pure |
| `percent_diff` | `(a: float, b: float) -> float` | Symmetric percent difference between two values. | pure |
| `percent_of` | `(pct: float, whole: float) -> float` | pct percent of a number: percent_of(15, 80) is 12. | pure |
| `percentage_of` | `(part: float, whole: float) -> float` | What percentage part is of whole. | pure |
| `sub_percent` | `(x: float, pct: float) -> float` | x decreased by pct percent. | pure |

### elementary/rounding

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `ceil` <br>*also ceiling* | `(x: float) -> float` | Smallest whole number not below x (as a float). | pure |
| `ceil_div` | `(a: int, b: int) -> int` | Whole-number division rounded up. | pure |
| `ceil_to_multiple` | `(x: float, m: float) -> float` | Smallest multiple of m not below x. | pure |
| `floor` | `(x: float) -> float` | Largest whole number not above x (as a float). | pure |
| `floor_div` | `(a: float, b: float) -> float` | Division rounded down: floor(a / b). | pure |
| `floor_div` | `(a: int, b: int) -> int` | Whole-number division rounded down. | pure |
| `floor_mod` <br>*also modulo* | `(a: float, b: float) -> float` | Remainder with the sign of the divisor (Python's %). | pure |
| `floor_mod` | `(a: int, b: int) -> int` | Whole-number remainder with the sign of the divisor. | pure |
| `floor_to_multiple` | `(x: float, m: float) -> float` | Largest multiple of m not above x. | pure |
| `fmod` | `(a: float, b: float) -> float` | C-style remainder: sign follows the dividend a. | pure |
| `frac` | `(x: float) -> float` | Fractional part of x, with the sign of x. | pure |
| `remainder` | `(a: float, b: float) -> float` | IEEE remainder: a minus b times the nearest whole quotient. | pure |
| `round` | `(x: float) -> int` | Rounds to the nearest whole number; halves go away from zero. | pure |
| `round` | `(x: float, places: int) -> float` | Rounds to a number of decimal places; halves go away from zero. | pure |
| `round_half_even` | `(x: float, places: int = 0) -> float` | Banker's rounding: halves go to the nearest even digit. | pure |
| `round_sig` | `(x: float, digits: int) -> float` | Rounds to a number of significant digits. | pure |
| `round_to_multiple` <br>*also round_to_tick* | `(x: float, m: float) -> float` | Rounds x to the nearest multiple of m. | pure |
| `trunc` | `(x: float) -> float` | Drops the fractional part (rounds toward zero). | pure |

### elementary/trig

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `acos` <br>*also arccos* | `(x: float) -> float` | Inverse cosine (arccosine), result in radians. | pure |
| `acot` <br>*also arccot* | `(x: float) -> float` | Inverse cotangent in radians. | pure |
| `acsc` <br>*also arccsc* | `(x: float) -> float` | Inverse cosecant in radians. | pure |
| `asec` <br>*also arcsec* | `(x: float) -> float` | Inverse secant in radians. | pure |
| `asin` <br>*also arcsin* | `(x: float) -> float` | Inverse sine (arcsine), result in radians. | pure |
| `atan` <br>*also arctan* | `(x: float) -> float` | Inverse tangent (arctangent), result in radians. | pure |
| `atan2` | `(y: float, x: float) -> float` | Angle of the point (x, y) in radians, in (-pi, pi], using both signs. | pure |
| `cos` | `(x: float) -> float` | Cosine of an angle in radians. | pure |
| `cospi` | `(x: float) -> float` | cos(pi * x), exact at multiples of one half. | pure |
| `cot` <br>*also cotan* | `(x: float) -> float` | Cotangent, 1 / tan(x). | pure |
| `csc` <br>*also cosec* | `(x: float) -> float` | Cosecant, 1 / sin(x). | pure |
| `hav` | `(x: float) -> float` | Haversine of an angle, sin^2(x/2). | pure |
| `sec` | `(x: float) -> float` | Secant, 1 / cos(x). | pure |
| `sin` | `(x: float) -> float` | Sine of an angle in radians. | pure |
| `sinc` | `(x: float) -> float` | Sinc function sin(x) / x, with sinc(0) = 1. | pure |
| `sinc_norm` <br>*also normalized_sinc* | `(x: float) -> float` | Normalised sinc sin(pi x) / (pi x); exactly zero at non-zero integers. | pure |
| `sincos` | `(x: float) -> (sin: float, cos: float)` | Sine and cosine of x in one call. | pure |
| `sinpi` | `(x: float) -> float` | sin(pi * x), exact at multiples of one half. | pure |
| `tan` | `(x: float) -> float` | Tangent of an angle in radians. | pure |
| `tanpi` | `(x: float) -> float` | tan(pi * x); NaN at odd multiples of one half, exactly 0 at integers. | pure |
| `versine` <br>*also versin* | `(x: float) -> float` | Versine, 1 - cos(x). | pure |

### elementary/trig_degrees

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `acos_deg` | `(x: float) -> float` | Inverse cosine, result in degrees. | pure |
| `asin_deg` | `(x: float) -> float` | Inverse sine, result in degrees. | pure |
| `atan2_deg` | `(y: float, x: float) -> float` | Angle of the point (x, y) in degrees, in (-180, 180]. | pure |
| `atan_deg` | `(x: float) -> float` | Inverse tangent, result in degrees. | pure |
| `cos_deg` | `(x: float) -> float` | Cosine of an angle in degrees. | pure |
| `cot_deg` | `(x: float) -> float` | Cotangent of an angle in degrees. | pure |
| `csc_deg` | `(x: float) -> float` | Cosecant of an angle in degrees. | pure |
| `sec_deg` | `(x: float) -> float` | Secant of an angle in degrees. | pure |
| `sin_deg` | `(x: float) -> float` | Sine of an angle in degrees. | pure |
| `tan_deg` | `(x: float) -> float` | Tangent of an angle in degrees; NaN at 90 + 180k. | pure |

## finance

### finance/annuities

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `annuity_cumipmt` | `(rate: float, nper: float, pv: float, start: int, end: int, type: float = 0.0) -> float` | Spreadsheet CUMIPMT: cumulative interest between two payments (Excel sign). | pure |
| `annuity_cumprinc` | `(rate: float, nper: float, pv: float, start: int, end: int, type: float = 0.0) -> float` | Spreadsheet CUMPRINC: cumulative principal between two payments (Excel sign). | pure |
| `annuity_factor` | `(rate: float, n: float, type: float = 0.0) -> float` | Present value factor of n unit payments (ordinary annuity or annuity due). | pure |
| `annuity_fv` | `(rate: float, nper: float, pmt: float, pv: float = 0.0, type: float = 0.0) -> float` | Spreadsheet FV: future value of an annuity (Excel sign convention). | pure |
| `annuity_ipmt` | `(rate: float, per: float, nper: float, pv: float, fv: float = 0.0, type: float = 0.0) -> float` | Spreadsheet IPMT: interest part of payment number per (Excel sign). | pure |
| `annuity_nper` | `(rate: float, pmt: float, pv: float, fv: float = 0.0, type: float = 0.0) -> float` | Spreadsheet NPER: number of periods of an annuity (Excel sign). | pure |
| `annuity_pmt` | `(rate: float, nper: float, pv: float, fv: float = 0.0, type: float = 0.0) -> float` | Spreadsheet PMT: periodic payment of a loan or annuity (Excel sign). | pure |
| `annuity_ppmt` | `(rate: float, per: float, nper: float, pv: float, fv: float = 0.0, type: float = 0.0) -> float` | Spreadsheet PPMT: principal part of payment number per (Excel sign). | pure |
| `annuity_pv` | `(rate: float, nper: float, pmt: float, fv: float = 0.0, type: float = 0.0) -> float` | Spreadsheet PV: present value of an annuity (Excel sign convention). | pure |
| `annuity_rate` | `(nper: float, pmt: float, pv: float, fv: float = 0.0, type: float = 0.0, guess: float = 0.1) -> float` | Spreadsheet RATE: interest rate per period of an annuity (Excel sign). | pure |

### finance/bonds

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `accrued_interest` | `(face: float, coupon_rate: float, days_accrued: float, days_in_period: float, freq: int = 2) -> float` | Accrued coupon interest from a day count: coupon * days accrued / days in period. | pure |
| `bond_accrued_interest` | `(face: float, coupon_rate: float, years: float, freq: int = 2) -> float` | Accrued interest implied by the time left to maturity. | pure |
| `bond_bootstrap_discount_factors` | `(prices: series, coupon_rates: series, freq: int = 1) -> series` | Discount factors bootstrapped from coupon-bond prices per 100 face. | series |
| `bond_cashflows` | `(face: float, coupon_rate: float, years: float, freq: int = 2) -> matrix` | Remaining cash flows of a bond as rows of (time in years, amount). | series |
| `bond_convexity` | `(face: float, coupon_rate: float, ytm: float, years: float, freq: int = 2) -> float` | Convexity in years^2: second derivative of price w.r.t. yield over price. | pure |
| `bond_current_yield` | `(price: float, face: float, coupon_rate: float) -> float` | Current yield: annual coupon divided by price. | pure |
| `bond_dirty_price` | `(face: float, coupon_rate: float, ytm: float, years: float, freq: int = 2) -> float` | Dirty (full) price of a fixed-coupon bond: clean price plus accrued interest. | pure |
| `bond_dv01` <br>*also bond_pv01* | `(face: float, coupon_rate: float, ytm: float, years: float, freq: int = 2) -> float` | DV01 / PV01: price decrease for a +1 basis point yield move (per face amount). | pure |
| `bond_effective_convexity` | `(face: float, coupon_rate: float, ytm: float, years: float, freq: int = 2, dy: float = 0.0001) -> float` | Effective convexity by a symmetric yield bump: (P+ + P- - 2 P)/(P dy^2). | pure |
| `bond_effective_duration` | `(face: float, coupon_rate: float, ytm: float, years: float, freq: int = 2, dy: float = 0.0001) -> float` | Effective duration by a symmetric yield bump: (P- - P+)/(2 P dy). | pure |
| `bond_macaulay_duration` | `(face: float, coupon_rate: float, ytm: float, years: float, freq: int = 2) -> float` | Macaulay duration in years: PV-weighted average time of the cash flows. | pure |
| `bond_modified_duration` | `(face: float, coupon_rate: float, ytm: float, years: float, freq: int = 2) -> float` | Modified duration: Macaulay duration / (1 + y/freq). | pure |
| `bond_price` <br>*also bond_clean_price* | `(face: float, coupon_rate: float, ytm: float, years: float, freq: int = 2) -> float` | Clean price of a fixed-coupon bond from its yield to maturity. | pure |
| `bond_price_change_approx` | `(price: float, modified_duration: float, convexity: float, dy: float) -> float` | Estimated change in price (currency units) for a yield change dy. | pure |
| `bond_price_change_pct` | `(modified_duration: float, convexity: float, dy: float) -> float` | Duration-convexity estimate of the fractional price change for a yield change dy. | pure |
| `bond_price_redemption` | `(face: float, coupon_rate: float, ytm: float, years: float, redemption: float, freq: int = 2) -> float` | Clean price of a bond that redeems at a value other than face. | pure |
| `bond_yield_to_call` | `(price: float, face: float, coupon_rate: float, years_to_call: float, call_price: float, freq: int = 2) -> float` | Yield to call: the yield if the bond is redeemed at call_price on the call date. | pure |
| `bond_yield_to_worst` | `(price: float, face: float, coupon_rate: float, years_to_maturity: float, years_to_call: float, call_price: float, freq: int = 2) -> float` | Yield to worst for a single call date: min(yield to maturity, yield to call). | pure |
| `bond_ytm` | `(price: float, face: float, coupon_rate: float, years: float, freq: int = 2) -> float` | Yield to maturity from a clean price (Brent solver). | pure |
| `bond_ytm_approx` | `(price: float, face: float, coupon_rate: float, years: float) -> float` | Approximate yield to maturity (annual coupon / average price formula). | pure |
| `bond_z_spread` | `(price: float, cf_times: series, cashflows: series, zero_times: series, zero_rates: series) -> float` | Z-spread: the constant spread to a zero curve that reprices the bond. | series |
| `cashflow_convexity` | `(times: series, cashflows: series, ytm: float, freq: int = 1) -> float` | Convexity (years^2) of arbitrary cash flows. | series |
| `cashflow_macaulay_duration` | `(times: series, cashflows: series, ytm: float, freq: int = 1) -> float` | Macaulay duration of arbitrary cash flows (years). | series |
| `cashflow_modified_duration` | `(times: series, cashflows: series, ytm: float, freq: int = 1) -> float` | Modified duration of arbitrary cash flows. | series |
| `cashflow_price` | `(times: series, cashflows: series, ytm: float, freq: int = 1) -> float` | Price of arbitrary cash flows at a yield compounded freq times a year. | series |
| `cashflow_price_zero_curve` | `(cf_times: series, cashflows: series, zero_times: series, zero_rates: series, spread: float = 0.0) -> float` | Present value of cash flows on a zero curve plus a parallel spread. | series |
| `duration_gap` | `(asset_duration: float, liability_duration: float, assets: float, liabilities: float) -> float` | Duration gap: D_A - (L/A) D_L. | pure |
| `forward_rates_from_bond_prices` | `(prices: series, coupon_rates: series, freq: int = 1, m: float = 0.0) -> series` | Forward rates between consecutive maturities from coupon-bond prices. | series |
| `frn_discount_margin` | `(price: float, face: float, index_rate: float, quoted_margin: float, years: float, freq: int = 2) -> float` | Discount margin of a floating-rate note from its price (flat index). | pure |
| `frn_price` | `(face: float, index_rate: float, quoted_margin: float, discount_margin: float, years: float, freq: int = 2) -> float` | Price of a floating-rate note at a reset date (flat index assumption). | pure |
| `immunization_weights` | `(liability_duration: float, duration1: float, duration2: float) -> float` | Weight of bond 1 in a two-bond portfolio whose duration matches the liability. | pure |
| `key_rate_duration` | `(cf_times: series, cashflows: series, key_times: series, key_rates: series, key_index: int, bump: float = 0.0001) -> float` | Key-rate duration of cash flows with respect to one pillar of the zero curve. | series |
| `key_rate_durations` | `(cf_times: series, cashflows: series, key_times: series, key_rates: series, bump: float = 0.0001) -> series` | Key-rate durations for every pillar of the zero curve. | series |
| `portfolio_duration` | `(weights: series, durations: series) -> float` | Duration of a bond portfolio: the market-value-weighted average of durations. | series |
| `spot_rates_from_bond_prices` | `(prices: series, coupon_rates: series, freq: int = 1, m: float = 0.0) -> series` | Spot (zero) rates bootstrapped from coupon-bond prices (m = 0 continuous). | series |
| `zero_coupon_price` | `(face: float, ytm: float, years: float, freq: int = 2) -> float` | Price of a zero-coupon bond: face / (1 + y/freq)^(freq years). | pure |
| `zero_coupon_yield` | `(price: float, face: float, years: float, freq: int = 2) -> float` | Yield of a zero-coupon bond compounded freq times a year. | pure |

### finance/cashflows

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `discounted_payback_period` | `(cashflows: series, rate: float) -> float` | Discounted payback period in periods, linearly interpolated. | series |
| `irr` | `(cashflows: series, guess: float = 0.1) -> float` | Internal rate of return of equally spaced cash flows (first at time 0). | series |
| `mirr` | `(cashflows: series, finance_rate: float, reinvest_rate: float) -> float` | Modified internal rate of return (negatives financed, positives reinvested). | series |
| `npv` | `(rate: float, cashflows: series) -> float` | Net present value with the first cash flow at time 0. | series |
| `npv_excel` | `(rate: float, cashflows: series) -> float` | Spreadsheet NPV: first cash flow discounted one period. | series |
| `payback_period` | `(cashflows: series) -> float` | Payback period in periods, linearly interpolated. | series |
| `pv_at_times` | `(cashflows: series, times: series, rate: float, m: float = 1.0) -> float` | Present value of cash flows at arbitrary times (years). | series |
| `xirr` | `(cashflows: series, days: series, guess: float = 0.1) -> float` | Internal rate of return of dated cash flows (ACT/365). | series |
| `xnpv` | `(rate: float, cashflows: series, days: series) -> float` | Spreadsheet XNPV: irregular cash flows discounted on an ACT/365 basis. | series |

### finance/corporate

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `after_tax_cost_of_debt` | `(pre_tax_cost: float, tax_rate: float) -> float` | After-tax cost of debt: rd (1 - tax rate). | pure |
| `altman_z_double_prime` | `(working_capital: float, retained_earnings: float, ebit: float, book_value_equity: float, total_assets: float, total_liabilities: float, constant: float = 0.0) -> float` | Altman Z''-score for non-manufacturers and emerging markets (no sales term). | pure |
| `altman_z_prime` | `(working_capital: float, retained_earnings: float, ebit: float, book_value_equity: float, sales: float, total_assets: float, total_liabilities: float) -> float` | Altman Z'-score for private manufacturers (book equity). | pure |
| `altman_z_score` | `(working_capital: float, retained_earnings: float, ebit: float, market_value_equity: float, sales: float, total_assets: float, total_liabilities: float) -> float` | Altman (1968) Z-score for public manufacturers. | pure |
| `altman_z_zone` | `(z: float, model: int = 0) -> int` | Altman zone for a score: 0 distress, 1 grey, 2 safe. | pure |
| `asset_turnover` | `(revenue: float, total_assets: float) -> float` | Asset turnover: revenue / total assets. | pure |
| `break_even_revenue` | `(fixed_costs: float, contribution_margin_ratio: float) -> float` | Break-even sales: fixed costs / contribution margin ratio. | pure |
| `break_even_units` | `(fixed_costs: float, price: float, variable_cost: float) -> float` | Break-even quantity: fixed costs / (price - variable cost per unit). | pure |
| `cash_conversion_cycle` | `(days_sales: float, days_inventory: float, days_payables: float) -> float` | Cash conversion cycle: DSO + DIO - DPO (days). | pure |
| `cash_ratio` | `(cash: float, current_liabilities: float) -> float` | Cash ratio: cash and equivalents / current liabilities. | pure |
| `cost_of_equity_capm` | `(rf: float, beta: float, equity_risk_premium: float) -> float` | CAPM cost of equity: rf + beta times the equity risk premium. | pure |
| `cost_of_equity_ddm` | `(next_dividend: float, price: float, growth_rate: float) -> float` | Dividend-growth cost of equity: D1 / P + g. | pure |
| `cost_of_equity_mm` | `(unlevered_cost: float, cost_of_debt: float, debt_to_equity: float, tax_rate: float = 0.0) -> float` | Modigliani-Miller levered cost of equity: r0 + (r0 - rd)(D/E)(1 - tax). | pure |
| `cost_of_preferred` | `(dividend: float, price: float) -> float` | Cost of preferred stock: dividend / price. | pure |
| `current_ratio` | `(current_assets: float, current_liabilities: float) -> float` | Current ratio: current assets / current liabilities. | pure |
| `days_inventory_outstanding` | `(inventory: float, cost_of_goods_sold: float, days: float = 365.0) -> float` | Days inventory outstanding: inventory / COGS times the days in the period. | pure |
| `days_payables_outstanding` | `(payables: float, cost_of_goods_sold: float, days: float = 365.0) -> float` | Days payables outstanding: accounts payable / COGS times the days in the period. | pure |
| `days_sales_outstanding` | `(receivables: float, revenue: float, days: float = 365.0) -> float` | Days sales outstanding: receivables / revenue times the days in the period. | pure |
| `dcf_enterprise_value` | `(cash_flows: series, discount_rate: float, terminal_growth: float) -> float` | Discounted cash flow value: PV of year-end cash flows plus a Gordon terminal value. | series |
| `dcf_value_with_terminal` | `(cash_flows: series, discount_rate: float, terminal_value: float) -> float` | DCF value with an explicit terminal value: PV of year-end cash flows + TV / (1 + r)^n. | series |
| `ddm_h_model` | `(dividend0: float, discount_rate: float, long_term_growth: float, short_term_growth: float, half_life_years: float) -> float` | H-model dividend valuation with growth declining linearly from a high to a stable rate. | pure |
| `ddm_multi_stage` | `(dividend0: float, growth_rates: series, discount_rate: float, terminal_growth: float) -> float` | Multi-stage dividend discount model with a growth rate for each forecast year. | series |
| `ddm_two_stage` | `(dividend0: float, high_growth: float, high_growth_years: int, stable_growth: float, discount_rate: float) -> float` | Two-stage dividend discount model: high growth for N years, then constant growth. | pure |
| `debt_ratio` | `(total_liabilities: float, total_assets: float) -> float` | Debt ratio: total liabilities / total assets. | pure |
| `debt_service_coverage` | `(net_operating_income: float, debt_service: float) -> float` | Debt service coverage ratio: net operating income / total debt service (interest + principal). | pure |
| `debt_to_equity` | `(total_debt: float, equity: float) -> float` | Debt-to-equity ratio: total debt / shareholders' equity. | pure |
| `degree_of_financial_leverage` | `(ebit: float, interest_expense: float) -> float` | Degree of financial leverage: EBIT / (EBIT - interest). | pure |
| `degree_of_operating_leverage` | `(contribution_margin: float, operating_income: float) -> float` | Degree of operating leverage: contribution margin / operating income (EBIT). | pure |
| `diluted_eps_treasury_stock` | `(net_income: float, shares: float, options: float, strike: float, average_price: float) -> float` | Diluted EPS with options under the treasury stock method. | pure |
| `dividend_payout_ratio` | `(dividends: float, net_income: float) -> float` | Dividend payout ratio: dividends / net income. | pure |
| `dupont_3` | `(net_income: float, revenue: float, total_assets: float, equity: float) -> (net_margin: float, asset_turnover: float, equity_multiplier: float, roe: float)` | Three-step DuPont decomposition of ROE: margin x turnover x leverage. | pure |
| `dupont_5` | `(net_income: float, pretax_income: float, ebit: float, revenue: float, total_assets: float, equity: float) -> (tax_burden: float, interest_burden: float, ebit_margin: float, asset_turnover: float, equity_multiplier: float, roe: float)` | Five-step DuPont decomposition of ROE. | pure |
| `earnings_per_share` | `(net_income: float, preferred_dividends: float, weighted_shares: float) -> float` | Basic EPS: (net income - preferred dividends) / weighted average shares. | pure |
| `economic_order_quantity` | `(annual_demand: float, order_cost: float, holding_cost: float) -> float` | Economic order quantity (Wilson): sqrt(2 D S / H). | pure |
| `enterprise_value` | `(market_cap: float, total_debt: float, cash: float, minority_interest: float = 0.0, preferred_equity: float = 0.0) -> float` | Enterprise value: market cap + debt + minority interest + preferred - cash. | pure |
| `equity_multiplier` | `(total_assets: float, equity: float) -> float` | Equity multiplier: total assets / equity (financial leverage). | pure |
| `equity_value_from_ev` | `(ev: float, total_debt: float, cash: float, minority_interest: float = 0.0, preferred_equity: float = 0.0) -> float` | Equity value from enterprise value: EV - debt - minority - preferred + cash. | pure |
| `equity_value_per_share` | `(equity_value: float, shares: float) -> float` | Equity value per share: equity value / shares outstanding. | pure |
| `equivalent_annual_annuity` | `(npv_value: float, rate: float, periods: float) -> float` | Equivalent annual annuity of a project NPV: NPV r / (1 - (1 + r)^-n). | pure |
| `ev_to_ebitda` | `(ev: float, ebitda: float) -> float` | EV / EBITDA multiple. | pure |
| `expected_loss` | `(pd: float, lgd: float, ead: float) -> float` | Expected credit loss: PD x LGD x EAD. | pure |
| `free_cash_flow_to_equity` | `(net_income: float, depreciation: float, capex: float, change_in_nwc: float, net_borrowing: float) -> float` | Free cash flow to equity: net income + depreciation - capex - increase in NWC + net borrowing. | pure |
| `free_cash_flow_to_firm` | `(ebit: float, tax_rate: float, depreciation: float, capex: float, change_in_nwc: float) -> float` | Free cash flow to the firm: EBIT (1 - t) + depreciation - capex - increase in net working capital. | pure |
| `free_cash_flow_yield` <br>*also fcf_yield* | `(free_cash_flow: float, market_cap: float) -> float` | Free cash flow yield: free cash flow / market capitalisation. | pure |
| `gordon_growth_value` <br>*also gordon_growth_model* | `(next_cash_flow: float, discount_rate: float, growth_rate: float) -> float` | Gordon growth value of a perpetually growing cash flow: CF1 / (r - g). | pure |
| `graham_number` | `(eps: float, book_value_per_share: float) -> float` | Graham number: sqrt(22.5 x EPS x book value per share). | pure |
| `gross_margin` | `(revenue: float, cost_of_goods_sold: float) -> float` | Gross margin: (revenue - cost of goods sold) / revenue. | pure |
| `growing_annuity_fv` | `(payment: float, rate: float, growth: float, periods: float) -> float` | Future value at the end of period n of a growing annuity: C [(1 + r)^n - (1 + g)^n] / (r - g). | pure |
| `growing_annuity_pv` | `(payment: float, rate: float, growth: float, periods: float) -> float` | Present value of a growing annuity: C/(r - g) [1 - ((1 + g)/(1 + r))^n]. | pure |
| `growing_perpetuity_pv` | `(payment: float, rate: float, growth: float) -> float` | Present value of a growing perpetuity: C / (r - g), first payment after one period. | pure |
| `implied_growth_rate` | `(price: float, dividend0: float, cost_of_equity: float) -> float` | Growth rate implied by a price in the Gordon model: g = (P r - D0)/(P + D0). | pure |
| `interest_coverage` | `(ebit: float, interest_expense: float) -> float` | Interest coverage (times interest earned): EBIT / interest expense. | pure |
| `internal_growth_rate` | `(roa: float, payout_ratio: float) -> float` | Internal growth rate: ROA b / (1 - ROA b), growth financed by retained earnings only. | pure |
| `inventory_turnover` | `(cost_of_goods_sold: float, inventory: float) -> float` | Inventory turnover: cost of goods sold / inventory. | pure |
| `irb_asset_correlation_corporate` | `(pd: float) -> float` | Basel IRB asset correlation for corporate exposures, between 0.12 (high PD) and 0.24 (low PD). | pure |
| `irb_capital_requirement_corporate` | `(pd: float, lgd: float, maturity: float = 2.5) -> float` | Basel II IRB capital requirement K for corporate exposures, as a fraction of exposure. | pure |
| `levered_beta` | `(unlevered_beta: float, debt_to_equity: float, tax_rate: float = 0.0) -> float` | Hamada relevered equity beta: beta_u (1 + (1 - tax) D/E). | pure |
| `margin_of_safety` | `(actual_sales: float, break_even_sales: float) -> float` | Margin of safety: (actual sales - break-even sales) / actual sales. | pure |
| `merton_asset_value_and_vol` | `(equity_value: float, equity_volatility: float, debt: float, r: float, t: float = 1.0) -> (asset_value: float, asset_volatility: float)` | Implied asset value and volatility from equity value and volatility (Merton / KMV calibration). | pure |
| `merton_credit_spread` | `(asset_value: float, debt: float, r: float, asset_volatility: float, t: float = 1.0) -> float` | Credit spread of Merton risky zero-coupon debt over the risk-free rate (continuous compounding). | pure |
| `merton_default_probability` | `(asset_value: float, debt: float, drift: float, asset_volatility: float, t: float = 1.0) -> float` | Merton probability of default: N(-distance to default). | pure |
| `merton_distance_to_default` | `(asset_value: float, debt: float, drift: float, asset_volatility: float, t: float = 1.0) -> float` | Merton distance to default: [ln(V/D) + (mu - sigma^2/2) t] / (sigma sqrt t). | pure |
| `merton_equity_value` | `(asset_value: float, debt: float, r: float, asset_volatility: float, t: float = 1.0) -> float` | Merton equity value: a European call on the firm's assets struck at the debt face value. | pure |
| `net_debt_to_ebitda` | `(total_debt: float, cash: float, ebitda: float) -> float` | Net debt / EBITDA: (total debt - cash) / EBITDA. | pure |
| `net_margin` | `(net_income: float, revenue: float) -> float` | Net profit margin: net income / revenue. | pure |
| `newsvendor_critical_ratio` | `(price: float, cost: float, salvage: float = 0.0) -> float` | Newsvendor critical ratio: (price - cost) / (price - salvage). | pure |
| `newsvendor_quantity_normal` | `(price: float, cost: float, salvage: float, demand_mean: float, demand_sd: float) -> float` | Optimal newsvendor order quantity for normal demand: mean + sd N^-1(critical ratio). | pure |
| `operating_margin` | `(ebit: float, revenue: float) -> float` | Operating margin: EBIT / revenue. | pure |
| `peg_ratio` | `(price_to_earnings: float, growth_percent: float) -> float` | PEG ratio: P/E divided by the earnings growth rate in percent. | pure |
| `piotroski_f_score` | `(net_income: float, operating_cash_flow: float, roa: float, roa_prior: float, leverage: float, leverage_prior: float, current_ratio_now: float, current_ratio_prior: float, shares: float, shares_prior: float, gross_margin_now: float, gross_margin_prior: float, asset_turnover_now: float, asset_turnover_prior: float) -> int` | Piotroski F-score (0-9): nine binary fundamental-strength signals. | pure |
| `profitability_index` | `(initial_investment: float, cash_flows: series, discount_rate: float) -> float` | Profitability index: PV of future cash flows / initial investment. | series |
| `quick_ratio` | `(current_assets: float, inventory: float, current_liabilities: float) -> float` | Quick (acid-test) ratio: (current assets - inventory) / current liabilities. | pure |
| `receivables_turnover` | `(revenue: float, receivables: float) -> float` | Receivables turnover: revenue / accounts receivable. | pure |
| `reorder_point` | `(daily_demand: float, lead_time_days: float, safety_stock: float = 0.0) -> float` | Reorder point: demand during the lead time plus safety stock. | pure |
| `residual_income_value` | `(book_value: float, residual_incomes: series, cost_of_equity: float, terminal_growth: float) -> float` | Residual income (abnormal earnings) equity value: book value + PV of residual incomes. | series |
| `return_on_assets` | `(net_income: float, total_assets: float) -> float` | Return on assets: net income / total assets. | pure |
| `return_on_equity` | `(net_income: float, equity: float) -> float` | Return on equity: net income / equity. | pure |
| `return_on_invested_capital` | `(ebit: float, tax_rate: float, invested_capital: float) -> float` | Return on invested capital: EBIT (1 - tax) / invested capital. | pure |
| `safety_stock` | `(service_level: float, demand_sd: float, lead_time: float) -> float` | Safety stock for a cycle service level: z sigma sqrt(L). | pure |
| `sustainable_growth_rate` | `(roe: float, payout_ratio: float) -> float` | Sustainable growth rate: ROE b / (1 - ROE b) with retention b = 1 - payout. | pure |
| `terminal_value_exit_multiple` | `(metric: float, multiple: float) -> float` | Terminal value from an exit multiple: final-year metric (for example EBITDA) times the multiple. | pure |
| `terminal_value_gordon` | `(last_cash_flow: float, discount_rate: float, growth_rate: float) -> float` | Terminal value at the end of the forecast: CF_n (1 + g) / (r - g). | pure |
| `unlevered_beta` | `(levered_beta: float, debt_to_equity: float, tax_rate: float = 0.0) -> float` | Asset (unlevered) beta from an equity beta: beta_L / (1 + (1 - tax) D/E). | pure |
| `vasicek_default_rate_quantile` | `(pd: float, asset_correlation: float, confidence: float = 0.999) -> float` | Vasicek one-factor worst-case default rate: N[(N^-1(PD) + sqrt(rho) N^-1(conf)) / sqrt(1 - rho)]. | pure |
| `wacc` | `(equity_value: float, debt_value: float, cost_of_equity: float, cost_of_debt: float, tax_rate: float = 0.0) -> float` | Weighted average cost of capital: E/V re + D/V rd (1 - tax). | pure |

### finance/curves

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bootstrap_discount_factors` | `(par_yields: series, freq: int = 1) -> series` | Discount factors bootstrapped from par yields at maturities k/freq. | series |
| `bootstrap_zero_rates` | `(par_yields: series, freq: int = 1, m: float = 0.0) -> series` | Zero rates bootstrapped from par yields (m = 0 continuous, default). | series |
| `discount_factors_from_zeros` | `(times: series, zeros: series, m: float = 0.0) -> series` | Discount factors from zero rates at the given times. | series |
| `forward_rate_from_df` | `(t1: float, df1: float, t2: float, df2: float, m: float = 0.0) -> float` | Forward rate between t1 and t2 implied by two discount factors. | pure |
| `forward_rate_from_zero` | `(t1: float, r1: float, t2: float, r2: float, m: float = 0.0) -> float` | Forward rate between t1 and t2 from two zero rates. | pure |
| `forward_rates_from_discount_factors` | `(times: series, dfs: series, m: float = 0.0) -> series` | Forward rates between consecutive pillars from discount factors. | series |
| `forward_rates_from_zeros` | `(times: series, zeros: series, m: float = 0.0) -> series` | Forward rates between consecutive pillars from zero rates. | series |
| `fra_rate` | `(t1: float, r1: float, t2: float, r2: float) -> float` | Simple forward (FRA) rate for [t1, t2] from two simple spot rates. | pure |
| `fra_value` | `(notional: float, contract_rate: float, forward_rate: float, tau: float, df_end: float) -> float` | Present value of a FRA to the floating-rate receiver (pays the contract rate). | pure |
| `nelson_siegel_fit` | `(times: series, rates: series, tau: float) -> (beta0: float, beta1: float, beta2: float)` | Least-squares Nelson-Siegel betas for a fixed decay tau. | series |
| `nelson_siegel_forward` | `(t: float, beta0: float, beta1: float, beta2: float, tau: float) -> float` | Nelson-Siegel instantaneous forward rate at maturity t. | pure |
| `nelson_siegel_loadings` | `(t: float, tau: float) -> (level: float, slope: float, curvature: float)` | Nelson-Siegel factor loadings (1, slope, curvature) at maturity t. | pure |
| `nelson_siegel_rate` | `(t: float, beta0: float, beta1: float, beta2: float, tau: float) -> float` | Nelson-Siegel zero rate at maturity t. | pure |
| `svensson_loadings` | `(t: float, tau1: float, tau2: float) -> (level: float, slope: float, curvature1: float, curvature2: float)` | Svensson factor loadings at maturity t. | pure |
| `svensson_rate` | `(t: float, beta0: float, beta1: float, beta2: float, beta3: float, tau1: float, tau2: float) -> float` | Svensson zero rate at maturity t. | pure |
| `zero_rate_from_discount_factor` | `(df: float, t: float, m: float = 0.0) -> float` | Zero rate implied by a discount factor (m = 0 continuous, default). | pure |
| `zero_rate_interp` | `(times: series, rates: series, t: float, method: int = 0) -> float` | Interpolate a zero curve at maturity t (flat outside the pillars). | series |
| `zero_rates_from_discount_factors` | `(times: series, dfs: series, m: float = 0.0) -> series` | Zero rates from discount factors at the given times. | series |

### finance/inflation

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `breakeven_inflation` | `(nominal_rate: float, real_rate: float) -> float` | Breakeven inflation implied by nominal and real (TIPS) yields. | pure |
| `fisher_nominal_rate` | `(real_rate: float, inflation: float) -> float` | Nominal rate from a real rate and inflation (exact Fisher equation). | pure |
| `inflated_value` | `(amount: float, inflation: float, years: float) -> float` | Amount grown by inflation: the future price of something that costs `amount` today. | pure |
| `inflation_adjusted_value` | `(amount: float, inflation: float, years: float) -> float` | Value of a future amount in today's purchasing power. | pure |
| `inflation_rate_from_index` | `(index_start: float, index_end: float, years: float) -> float` | Annualised inflation from two price index levels. | pure |

### finance/loans

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `amortization_schedule` | `(principal: float, rate: float, nper: int) -> matrix` | Amortisation table: period, payment, interest, principal, balance. | series |
| `loan_balance` | `(principal: float, rate: float, nper: float, k: float) -> float` | Outstanding balance of an amortising loan after k payments. | pure |
| `loan_interest_paid` | `(principal: float, rate: float, nper: float, k: float) -> float` | Cumulative interest paid in the first k payments. | pure |
| `loan_payment` | `(principal: float, rate: float, nper: float) -> float` | Level payment of an amortising loan (positive number, rate per period). | pure |
| `loan_payoff_periods` | `(principal: float, rate: float, payment: float) -> float` | Number of periods needed to repay a loan with a fixed payment. | pure |
| `loan_principal_paid` | `(principal: float, rate: float, nper: float, k: float) -> float` | Cumulative principal repaid after k payments. | pure |
| `loan_total_interest` | `(principal: float, rate: float, nper: float) -> float` | Total interest over the life of an amortising loan. | pure |

### finance/moneymarket

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bey_to_mmy` | `(bond_equivalent_yield: float) -> float` | Bond-equivalent yield (365-day) to money-market yield (360-day): y * 360/365. | pure |
| `bill_effective_annual_yield` | `(price: float, face: float, days: float) -> float` | Effective annual yield of a discount instrument: (F/P)^(365/days) - 1. | pure |
| `bond_equivalent_yield` | `(price: float, face: float, days: float) -> float` | Bond-equivalent yield of a bill (365-day year, semi-annual basis beyond 182 days). | pure |
| `discount_yield` | `(price: float, face: float, days: float) -> float` | Bank-discount yield of a bill: (F - P)/F * 360/days. | pure |
| `mmy_to_bey` | `(money_market_yield: float) -> float` | Money-market yield (360-day) to bond-equivalent yield (365-day): y * 365/360. | pure |
| `money_market_yield` | `(price: float, face: float, days: float) -> float` | Money-market (CD-equivalent) yield: (F - P)/P * 360/days. | pure |
| `tbill_price` | `(discount_yield: float, face: float, days: float) -> float` | Bill price from a discount yield: F (1 - d t/360). | pure |

### finance/options

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `asian_geometric_price` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, fixings: int = 0, is_call: bool = true) -> float` | Geometric-average Asian option (closed form): continuous monitoring or n equally spaced fixings. | pure |
| `bachelier_delta` | `(forward: float, strike: float, t: float, sigma: float, r: float = 0.0, is_call: bool = true) -> float` | Bachelier delta with respect to the forward. | pure |
| `bachelier_gamma` | `(forward: float, strike: float, t: float, sigma: float, r: float = 0.0) -> float` | Bachelier gamma with respect to the forward. | pure |
| `bachelier_price` | `(forward: float, strike: float, t: float, sigma: float, r: float = 0.0, is_call: bool = true) -> float` | Bachelier (normal-model) European option price on a forward. | pure |
| `bachelier_vega` | `(forward: float, strike: float, t: float, sigma: float, r: float = 0.0) -> float` | Bachelier vega: price change per unit of normal volatility. | pure |
| `barone_adesi_whaley_price` <br>*also baw_price* | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true) -> float` | Barone-Adesi-Whaley (1987) quadratic approximation to the American option price. | pure |
| `barrier_price` <br>*also knock_out_price* | `(spot: float, strike: float, barrier: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true, is_up: bool = false, is_in: bool = false) -> float` | European barrier option (Reiner-Rubinstein, continuous monitoring, no rebate), all 8 types. | pure |
| `bjerksund_stensland_price` <br>*also bs2002_price* | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true) -> float` | Bjerksund-Stensland two-step flat-boundary approximation to the American option price. | pure |
| `black76_delta` | `(forward: float, strike: float, t: float, r: float, sigma: float, is_call: bool = true) -> float` | Black-76 delta with respect to the forward: e^{-rt} N(d1) for a call. | pure |
| `black76_gamma` | `(forward: float, strike: float, t: float, r: float, sigma: float) -> float` | Black-76 gamma with respect to the forward. | pure |
| `black76_price` <br>*also black_price* | `(forward: float, strike: float, t: float, r: float, sigma: float, is_call: bool = true) -> float` | Black-76 price of a European option on a forward or futures price. | pure |
| `black76_rho` | `(forward: float, strike: float, t: float, r: float, sigma: float, is_call: bool = true) -> float` | Black-76 rho per 1.00 of rate: -t times the price (the forward is held fixed). | pure |
| `black76_theta` | `(forward: float, strike: float, t: float, r: float, sigma: float, is_call: bool = true) -> float` | Black-76 theta per year (calendar time, forward held fixed). | pure |
| `black76_vega` | `(forward: float, strike: float, t: float, r: float, sigma: float) -> float` | Black-76 vega per 1.00 of volatility. | pure |
| `bs_call` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Black-Scholes-Merton price of a European call. | pure |
| `bs_charm` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true) -> float` | Charm: rate of change of delta as calendar time passes, d delta / dt, per year. | pure |
| `bs_color` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Color: rate of change of gamma as calendar time passes, d gamma / dt, per year. | pure |
| `bs_d1` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Black-Scholes d1 = (ln(S/K) + (r - q + sigma^2/2) t) / (sigma sqrt t). | pure |
| `bs_d2` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Black-Scholes d2 = d1 - sigma sqrt t, the argument of the exercise probability. | pure |
| `bs_delta` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true) -> float` | Delta: sensitivity of the option price to the spot, dV/dS. | pure |
| `bs_dividend_rho` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true) -> float` | Dividend rho (epsilon): option price change per 1.00 change of the dividend yield, dV/dq. | pure |
| `bs_dual_delta` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true) -> float` | Dual delta: sensitivity of the price to the strike, dV/dK. | pure |
| `bs_dual_gamma` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Dual gamma: d2V/dK2, the risk-neutral density of the terminal price (discounted). | pure |
| `bs_gamma` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Gamma: second derivative of the option price with respect to spot (same for calls and puts). | pure |
| `bs_greeks` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true) -> (price: float, delta: float, gamma: float, vega: float, theta: float, rho: float)` | Price, delta, gamma, vega, theta and rho in one call. | pure |
| `bs_price` <br>*also black_scholes, black_scholes_price* | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true) -> float` | Black-Scholes-Merton European option price with continuous dividend yield q. | pure |
| `bs_put` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Black-Scholes-Merton price of a European put. | pure |
| `bs_rho` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true) -> float` | Rho: option price change per 1.00 change of the risk-free rate, dV/dr. | pure |
| `bs_speed` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Speed: third derivative of the price in spot, d gamma / dS. | pure |
| `bs_theta` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true) -> float` | Theta per YEAR: dV/dt for calendar time (usually negative). | pure |
| `bs_theta_per_day` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true) -> float` | Theta per calendar day (annual theta / 365). | pure |
| `bs_ultima` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Ultima: third derivative of the price in volatility, d3V/dsigma^3. | pure |
| `bs_vanna` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Vanna: d2V/(dS dsigma) = d delta / d sigma = d vega / dS. | pure |
| `bs_vega` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Vega: option price change per 1.00 change of sigma; identical for calls and puts. | pure |
| `bs_volga` <br>*also bs_vomma* | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Volga (vomma): d2V/dsigma^2, the convexity of the price in volatility. | pure |
| `bs_zomma` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Zomma: d gamma / d sigma, the sensitivity of gamma to volatility. | pure |
| `crr_price` <br>*also binomial_price* | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, steps: int = 200, is_call: bool = true, american: bool = false) -> float` | Cox-Ross-Rubinstein binomial tree price, European or American. | pure |
| `digital_asset_price` <br>*also binary_asset_price* | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true) -> float` | Asset-or-nothing digital option: pays the asset if the option finishes in the money. | pure |
| `digital_cash_price` <br>*also binary_cash_price* | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true, payout: float = 1.0) -> float` | Cash-or-nothing digital option: pays `payout` if the option finishes in the money. | pure |
| `forward_price` <br>*also fx_forward* | `(spot: float, t: float, r: float, q: float = 0.0) -> float` | Cost-of-carry forward price S exp((r - q) t); for FX use the foreign rate as q. | pure |
| `gk_delta` | `(spot: float, strike: float, t: float, r_domestic: float, r_foreign: float, sigma: float, is_call: bool = true) -> float` | Garman-Kohlhagen spot delta (premium in domestic currency, not premium-adjusted). | pure |
| `gk_price` <br>*also garman_kohlhagen* | `(spot: float, strike: float, t: float, r_domestic: float, r_foreign: float, sigma: float, is_call: bool = true) -> float` | Garman-Kohlhagen price of a European FX option (domestic currency per unit of foreign currency). | pure |
| `heston_price` | `(spot: float, strike: float, t: float, r: float, v0: float, kappa: float, theta: float, xi: float, rho: float, q: float = 0.0, is_call: bool = true) -> float` | Heston stochastic-volatility price of a European option (semi-analytic Fourier integral). | pure |
| `implied_forward_from_parity` | `(call: float, put: float, strike: float, t: float, r: float) -> float` | Forward price implied by a call-put pair: K + e^{rt}(C - P). | pure |
| `jarrow_rudd_price` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, steps: int = 200, is_call: bool = true, american: bool = false) -> float` | Jarrow-Rudd (equal probability) binomial tree price, European or American. | pure |
| `kirk_spread_price` <br>*also spread_option_price* | `(forward1: float, forward2: float, strike: float, t: float, r: float, sigma1: float, sigma2: float, rho: float, is_call: bool = true) -> float` | Kirk's approximation for a spread option on two forwards: max(F1 - F2 - K, 0). | pure |
| `leisen_reimer_price` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, steps: int = 201, is_call: bool = true, american: bool = false) -> float` | Leisen-Reimer binomial tree price (smooth convergence), European or American. | pure |
| `log_moneyness` | `(spot: float, strike: float, t: float = 0.0, r: float = 0.0, q: float = 0.0) -> float` | Log forward moneyness ln(F/K) with F = S e^{(r-q) t}. | pure |
| `lookback_floating_price` | `(spot: float, extremum: float, t: float, r: float, sigma: float, q: float = 0.0, is_call: bool = true) -> float` | Floating-strike lookback option (Goldman-Sosin-Gatto): call pays S_T - min, put pays max - S_T. | pure |
| `margrabe_price` <br>*also exchange_option_price* | `(spot1: float, spot2: float, t: float, sigma1: float, sigma2: float, rho: float, q1: float = 0.0, q2: float = 0.0) -> float` | Margrabe exchange option: right to receive asset 1 in exchange for asset 2, max(S1 - S2, 0). | pure |
| `moneyness` | `(spot: float, strike: float) -> float` | Simple moneyness S / K. | pure |
| `option_price_bounds` | `(spot: float, strike: float, t: float, r: float, q: float = 0.0, is_call: bool = true) -> (lower: float, upper: float)` | No-arbitrage bounds of a European option price (lower, upper). | pure |
| `put_call_parity_call` | `(put: float, spot: float, strike: float, t: float, r: float, q: float = 0.0) -> float` | European call price implied by a put through put-call parity: C = P + S e^{-qt} - K e^{-rt}. | pure |
| `put_call_parity_gap` | `(call: float, put: float, spot: float, strike: float, t: float, r: float, q: float = 0.0) -> float` | Parity violation C - P - (S e^{-qt} - K e^{-rt}); zero for consistent European prices. | pure |
| `put_call_parity_put` | `(call: float, spot: float, strike: float, t: float, r: float, q: float = 0.0) -> float` | European put price implied by a call through put-call parity: P = C - S e^{-qt} + K e^{-rt}. | pure |
| `standardized_moneyness` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Standardised moneyness ln(F/K) / (sigma sqrt t): the number of standard deviations to the strike. | pure |
| `trinomial_price` | `(spot: float, strike: float, t: float, r: float, sigma: float, q: float = 0.0, steps: int = 100, is_call: bool = true, american: bool = false) -> float` | Trinomial (Boyle, stretch sqrt 3) tree price, European or American. | pure |

### finance/portfolio

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `active_share` | `(weights: series, benchmark_weights: series) -> float` | Active share (Cremers-Petajisto): half the sum of absolute weight differences from the benchmark. | series |
| `apt_expected_return` | `(rf: float, betas: series, factor_premia: series) -> float` | Arbitrage pricing theory expected return: rf + sum of factor betas times factor premia. | series |
| `black_litterman_covariance` | `(cov: matrix, views_p: matrix, view_variances: series, tau: float = 0.05) -> matrix` | Black-Litterman posterior covariance of returns: S + M with M the posterior uncertainty of the mean. | series |
| `black_litterman_default_view_variances` | `(cov: matrix, views_p: matrix, tau: float = 0.05) -> series` | He-Litterman default view variances: the diagonal of P (tau S) P'. | series |
| `black_litterman_returns` <br>*also bl_expected_returns* | `(cov: matrix, market_weights: series, views_p: matrix, views_q: series, view_variances: series, risk_aversion: float = 2.5, tau: float = 0.05) -> series` | Black-Litterman posterior expected excess returns blending equilibrium returns with views. | series |
| `capm_expected_return` <br>*also security_market_line* | `(rf: float, beta: float, market_return: float) -> float` | CAPM / security market line expected return: rf + beta (market - rf). | pure |
| `certainty_equivalent` | `(mean: float, variance: float, risk_aversion: float) -> float` | Mean-variance certainty equivalent: mean - (A/2) variance. | pure |
| `correlation_to_covariance` <br>*also cor2cov* | `(corr: matrix, volatilities: series) -> matrix` | Covariance matrix from a correlation matrix and volatilities: C_ij sigma_i sigma_j. | series |
| `diversification_ratio` | `(weights: series, cov: matrix) -> float` | Diversification ratio: weighted average volatility divided by portfolio volatility. | series |
| `drift_weights` | `(weights: series, returns: series) -> series` | Weights after a period of unequal returns, with no rebalancing. | series |
| `effective_number_of_assets` | `(weights: series) -> float` | Effective number of assets: (sum w)^2 / sum w^2, the inverse Herfindahl index of the weights. | series |
| `effective_number_of_bets` | `(weights: series, cov: matrix) -> float` | Effective number of bets (Meucci): exp of the entropy of principal-portfolio risk shares. | series |
| `efficient_frontier_curve` | `(mean_returns: series, cov: matrix, min_return: float, max_return: float, points: int = 20) -> matrix` | Points on the efficient frontier: rows of (volatility, return) between two target returns. | series |
| `efficient_frontier_volatility` | `(mean_returns: series, cov: matrix, target_return: float) -> float` | Volatility of the minimum-variance portfolio that achieves a target return. | series |
| `efficient_frontier_weights` | `(mean_returns: series, cov: matrix, target_return: float) -> series` | Minimum-variance weights for a target return (fully invested, shorting allowed). | series |
| `ex_ante_tracking_error` | `(weights: series, benchmark_weights: series, cov: matrix) -> float` | Ex-ante tracking error: volatility of the active weights, sqrt((w-b)' S (w-b)). | series |
| `gmv_stats` | `(mean_returns: series, cov: matrix) -> (expected_return: float, volatility: float)` | Expected return and volatility of the global minimum-variance portfolio. | series |
| `implied_equilibrium_returns` | `(cov: matrix, market_weights: series, risk_aversion: float = 2.5) -> series` | Reverse-optimised equilibrium excess returns: Pi = A S w_mkt. | series |
| `inverse_variance_weights` | `(cov: matrix) -> series` | Inverse-variance weights from the covariance diagonal, summing to 1. | series |
| `inverse_volatility_weights` <br>*also inverse_vol_weights* | `(volatilities: series) -> series` | Inverse-volatility weights: proportional to 1/sigma, summing to 1. | series |
| `kelly_discrete` | `(probabilities: series, returns: series) -> float` | Kelly fraction for a discrete return distribution: maximises E[ln(1 + f r)]. | series |
| `kelly_multi_asset` | `(mean_excess_returns: series, cov: matrix) -> series` | Growth-optimal (Kelly) leverage per asset: S^-1 mu (continuous-time approximation). | series |
| `ledoit_wolf_cc_covariance` | `(data: matrix) -> matrix` | Ledoit-Wolf shrunk covariance towards the constant-correlation target (2004). | series |
| `ledoit_wolf_cc_shrinkage` | `(data: matrix) -> float` | Ledoit-Wolf shrinkage intensity towards the constant-correlation target (2004). | series |
| `marginal_risk_contributions` <br>*also marginal_contribution_to_risk* | `(weights: series, cov: matrix) -> series` | Marginal contribution to volatility of each asset: (S w)_i / sigma_p. | series |
| `market_implied_risk_aversion` | `(market_return: float, rf: float, market_volatility: float) -> float` | Market-implied risk aversion: (market return - rf) / market variance. | pure |
| `max_diversification_weights` | `(cov: matrix) -> series` | Maximum-diversification portfolio (Choueifaty), unconstrained: w proportional to S^-1 sigma. | series |
| `max_sharpe_ratio` | `(mean_returns: series, cov: matrix, rf: float = 0.0) -> float` | Maximum attainable Sharpe ratio: sqrt((mu - rf)' S^-1 (mu - rf)). | series |
| `mean_variance_utility` | `(weights: series, mean_returns: series, cov: matrix, risk_aversion: float) -> float` | Mean-variance utility of a portfolio: w'mu - (A/2) w'S w. | series |
| `mean_variance_weights` | `(mean_excess_returns: series, cov: matrix, risk_aversion: float) -> series` | Unconstrained mean-variance weights S^-1 mu / A (no budget constraint, remainder in cash). | series |
| `optimal_risky_allocation` | `(expected_return: float, rf: float, volatility: float, risk_aversion: float) -> float` | Optimal fraction in the risky asset: (E[r] - rf) / (A sigma^2). | pure |
| `percent_risk_contributions` <br>*also percent_contribution_to_risk* | `(weights: series, cov: matrix) -> series` | Percentage (fraction) contribution of each asset to portfolio variance; sums to 1. | series |
| `portfolio_beta` | `(weights: series, betas: series) -> float` | Portfolio beta: the weighted average of the asset betas. | series |
| `portfolio_return` | `(weights: series, mean_returns: series) -> float` | Expected return of a portfolio: the weighted sum of asset mean returns. | series |
| `portfolio_returns` | `(returns: matrix, weights: series) -> series` | Return series of a fixed-weight portfolio: each row of asset returns times the weights. | series |
| `portfolio_sharpe` | `(weights: series, mean_returns: series, cov: matrix, rf: float = 0.0) -> float` | Ex-ante Sharpe ratio of a portfolio from asset means and covariance. | series |
| `portfolio_turnover` | `(old_weights: series, new_weights: series) -> float` | One-way portfolio turnover: half the sum of absolute weight changes. | series |
| `portfolio_volatility` | `(weights: series, cov: matrix) -> float` | Standard deviation of a portfolio: sqrt(w' S w). | series |
| `rebalance_amounts` | `(holdings: series, target_weights: series) -> series` | Trades (in value) that bring current holdings back to target weights; positive = buy. | series |
| `rebalance_breaches` | `(weights: series, target_weights: series, band: float) -> int` | Number of assets whose weight is further than band from target (absolute difference). | series |
| `risk_budget_weights` | `(cov: matrix, budgets: series, tol: float = 1e-12) -> series` | Long-only weights whose risk contributions are proportional to the given budgets. | series |
| `risk_parity_weights` <br>*also erc_weights, equal_risk_contribution_weights* | `(cov: matrix, tol: float = 1e-12) -> series` | Equal-risk-contribution (risk parity) long-only weights. | series |
| `tangency_weights` <br>*also max_sharpe_weights* | `(mean_returns: series, cov: matrix, rf: float = 0.0) -> series` | Tangency (maximum Sharpe ratio) portfolio weights, unconstrained, summing to 1. | series |
| `threshold_rebalance_weights` | `(weights: series, target_weights: series, band: float) -> series` | Threshold rebalancing: reset only the assets outside the band; the others scale pro rata. | series |
| `tracking_error` | `(returns: series, benchmark_returns: series, periods: float = 252.0) -> float` | Realised tracking error: annualised standard deviation of active returns. | series |

### finance/rates

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `compound_to_simple_rate` | `(rate: float, t: float, m: float) -> float` | Simple (money-market) rate over t years equivalent to a compounded rate. | pure |
| `continuous_to_effective` | `(rate: float) -> float` | Effective annual rate from a continuously compounded rate. | pure |
| `discount_factor` | `(rate: float, t: float, m: float = 1.0) -> float` | Discount factor for t years at a rate compounded m times a year (0 = continuous). | pure |
| `discount_factor_simple` | `(rate: float, t: float) -> float` | Discount factor 1/(1 + rate t) under simple interest. | pure |
| `doubling_time_continuous` | `(rate: float) -> float` | Time to double under continuous compounding: ln 2 / rate. | pure |
| `effective_to_continuous` | `(effective: float) -> float` | Continuously compounded rate from an effective annual rate. | pure |
| `effective_to_nominal` | `(effective: float, m: float) -> float` | Nominal annual rate compounded m times a year from an effective annual rate. | pure |
| `rate_convert` | `(rate: float, from_m: float, to_m: float) -> float` | Convert a rate between compounding frequencies (0 = continuous). | pure |
| `rule_of_72_em` | `(rate_percent: float) -> float` | Eckart-McHale refinement of the rule of 72 (rate in percent). | pure |
| `rule_of_n` | `(rate_percent: float, n: float = 72.0) -> float` | Rule-of-N doubling time n / rate (rate in percent), e.g. rule of 70 or 69.3. | pure |
| `simple_to_compound_rate` | `(simple_rate: float, t: float, m: float) -> float` | Compounded rate that grows like a simple rate over a horizon t. | pure |

### finance/risk

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `abdi_ranaldo_spread` | `(close: series, high: series, low: series) -> float` | Abdi-Ranaldo (2017) close-high-low spread estimator (relative spread). | series |
| `amihud_illiquidity` | `(returns: series, volumes: series) -> float` | Amihud (2002) illiquidity: average absolute return per unit of trading volume. | series |
| `basel_plus_factor` | `(exceptions: int) -> float` | Basel multiplier add-on for the number of VaR exceptions in 250 days at 99 %. | pure |
| `basel_traffic_light` | `(exceptions: int, observations: int = 250, confidence: float = 0.99) -> int` | Basel traffic-light zone of a VaR backtest: 0 green, 1 yellow, 2 red. | pure |
| `christoffersen_conditional_coverage_test` | `(exceedances: series, confidence: float = 0.99) -> (lr: float, p_value: float)` | Christoffersen conditional coverage test: Kupiec frequency test plus independence, chi-square(2). | series |
| `christoffersen_independence_test` | `(exceedances: series) -> (lr: float, p_value: float)` | Christoffersen test that VaR exceptions are independent over time (first-order Markov). | series |
| `component_var` <br>*also var_contribution* | `(exposures: series, cov: matrix, confidence: float = 0.95, horizon: float = 1.0) -> series` | Component VaR: each position's contribution to portfolio VaR (Euler allocation, sums to VaR). | series |
| `corwin_schultz_spread` | `(high: series, low: series, floor_zero: bool = true) -> series` | Corwin-Schultz (2012) two-day high-low relative spread estimates, one per pair of days. | series |
| `cvar_historical` <br>*also expected_shortfall_historical, es_historical* | `(returns: series, confidence: float = 0.95) -> float` | Historical expected shortfall (CVaR): average loss over the worst (1 - confidence) share of returns. | series |
| `es_backtest_z1` | `(returns: series, var_forecasts: series, es_forecasts: series) -> float` | Acerbi-Szekely Z1 expected shortfall backtest: mean(loss / ES) on exception days minus 1. | series |
| `es_delta_normal` | `(exposures: series, cov: matrix, confidence: float = 0.95, horizon: float = 1.0) -> float` | Delta-normal expected shortfall of a portfolio: phi(z)/(1 - confidence) sqrt(x' S x) sqrt(h). | series |
| `es_normal` <br>*also normal_es, parametric_es* | `(mean: float, volatility: float, confidence: float = 0.95, horizon: float = 1.0) -> float` | Parametric normal expected shortfall: -mean*h + volatility*sqrt(h)*phi(z)/(1 - confidence). | pure |
| `es_parametric` | `(returns: series, confidence: float = 0.95, horizon: float = 1.0) -> float` | Normal expected shortfall with mean and standard deviation estimated from a return sample. | series |
| `es_student_t` | `(mean: float, volatility: float, dof: float, confidence: float = 0.95, horizon: float = 1.0) -> float` | Expected shortfall under a Student-t distribution scaled to the given volatility (dof > 2). | pure |
| `evt_es_pwm` | `(losses: series, threshold: float, confidence: float = 0.99) -> float` | Peaks-over-threshold expected shortfall of a loss sample (GPD fitted by PWM). | series |
| `evt_var_pwm` | `(losses: series, threshold: float, confidence: float = 0.99) -> float` | Peaks-over-threshold VaR of a loss sample: GPD fitted by PWM to the excesses over the threshold. | series |
| `gpd_es` | `(threshold: float, shape: float, scale: float, n_total: float, n_exceed: float, confidence: float = 0.99) -> float` | Peaks-over-threshold expected shortfall: (VaR + beta - xi u)/(1 - xi). | pure |
| `gpd_fit_mom` | `(excesses: series) -> (shape: float, scale: float)` | Method-of-moments fit of the generalised Pareto distribution to threshold excesses. | series |
| `gpd_fit_pwm` | `(excesses: series) -> (shape: float, scale: float)` | Probability-weighted-moments fit of the generalised Pareto distribution (Hosking-Wallis). | series |
| `gpd_return_level` | `(threshold: float, shape: float, scale: float, exceedance_rate: float, return_period: float) -> float` | Return level exceeded on average once every return_period observations (POT model). | pure |
| `gpd_var` | `(threshold: float, shape: float, scale: float, n_total: float, n_exceed: float, confidence: float = 0.99) -> float` | Peaks-over-threshold VaR: u + (beta/xi)[(n/N_u (1 - confidence))^-xi - 1]. | pure |
| `hill_estimator` | `(data: series, k: int) -> float` | Hill estimator of the tail index alpha from the k largest observations. | series |
| `hill_var` | `(data: series, k: int, confidence: float = 0.99) -> float` | Tail VaR from the Hill estimator (Weissman): x_(k+1) (k / (n (1 - confidence)))^(1/alpha). | series |
| `incremental_var` | `(exposures: series, trade: series, cov: matrix, confidence: float = 0.95, horizon: float = 1.0) -> float` | Incremental VaR: change in delta-normal portfolio VaR caused by a trade. | series |
| `kupiec_pof_test` | `(exceptions: int, observations: int, confidence: float = 0.99) -> (lr: float, p_value: float)` | Kupiec proportion-of-failures test of a VaR model's exception rate. | pure |
| `kyle_lambda` | `(price_changes: series, signed_volume: series) -> float` | Kyle's lambda: slope of price change on signed order flow (price impact per unit of volume). | series |
| `liquidity_adjusted_var` | `(value_at_risk: float, position_value: float, mean_spread: float, spread_volatility: float, spread_multiplier: float = 3.0) -> float` | Liquidity-adjusted VaR (Bangia et al.): VaR + half the position times (mean + k sd) spread. | pure |
| `marginal_var` | `(exposures: series, cov: matrix, confidence: float = 0.95, horizon: float = 1.0) -> series` | Marginal VaR: the change in portfolio VaR per unit of extra exposure to each position. | series |
| `normalized_herfindahl` | `(shares: series) -> float` | Normalised Herfindahl index: (H - 1/n) / (1 - 1/n), 0 for equal shares and 1 for a single holder. | series |
| `raroc` | `(revenue: float, costs: float, expected_loss: float, economic_capital: float) -> float` | Risk-adjusted return on capital: (revenue - costs - expected loss) / economic capital. | pure |
| `relative_effective_spread` | `(trade_price: float, mid_price: float, side: float) -> float` | Relative effective spread of a trade: 2 side (price - mid) / mid, side +1 buy, -1 sell. | pure |
| `relative_quoted_spread` | `(bid: float, ask: float) -> float` | Relative quoted spread: (ask - bid) divided by the mid price. | pure |
| `roll_spread` | `(prices: series) -> float` | Roll (1984) effective bid-ask spread estimate: 2 sqrt(-cov(dp_t, dp_t-1)). | series |
| `scale_var_sqrt_time` <br>*also var_horizon_scaling* | `(value_at_risk: float, base_horizon: float, target_horizon: float) -> float` | Square-root-of-time scaling of a VaR from one horizon to another. | pure |
| `stress_pnl` | `(exposures: series, shocks: series) -> float` | Stress-test P&L of a linear portfolio: the sum of exposure times shocked return. | series |
| `var_cornish_fisher` <br>*also modified_var* | `(mean: float, volatility: float, skewness: float, excess_kurtosis: float, confidence: float = 0.95, horizon: float = 1.0) -> float` | Cornish-Fisher (modified) VaR adjusting the normal quantile for skewness and excess kurtosis. | pure |
| `var_cornish_fisher_sample` | `(returns: series, confidence: float = 0.95, horizon: float = 1.0) -> float` | Cornish-Fisher VaR with moments estimated from a return sample. | series |
| `var_delta_gamma_cf` | `(dollar_delta: float, dollar_gamma: float, volatility: float, confidence: float = 0.95, horizon: float = 1.0) -> float` | Delta-gamma VaR by a Cornish-Fisher expansion of the exact P&L cumulants. | pure |
| `var_delta_gamma_exact` <br>*also delta_gamma_var* | `(dollar_delta: float, dollar_gamma: float, volatility: float, confidence: float = 0.95, horizon: float = 1.0) -> float` | Delta-gamma VaR of an option position: exact quantile of P&L = Delta x + Gamma x^2 / 2, x normal. | pure |
| `var_delta_normal` | `(exposures: series, cov: matrix, confidence: float = 0.95, horizon: float = 1.0) -> float` | Delta-normal (variance-covariance) VaR of a portfolio of exposures: z sqrt(x' S x) sqrt(h). | series |
| `var_ewma` <br>*also riskmetrics_var* | `(returns: series, confidence: float = 0.95, decay: float = 0.94, horizon: float = 1.0) -> float` | RiskMetrics / EWMA VaR: normal VaR with an exponentially weighted volatility forecast, zero mean. | series |
| `var_historical` <br>*also historical_var* | `(returns: series, confidence: float = 0.95) -> float` | Historical-simulation VaR: the loss at the (1 - confidence) quantile of the returns. | series |
| `var_normal` <br>*also parametric_var, normal_var* | `(mean: float, volatility: float, confidence: float = 0.95, horizon: float = 1.0) -> float` | Parametric normal VaR: -mean*h + z * volatility * sqrt(h). | pure |
| `var_parametric` | `(returns: series, confidence: float = 0.95, horizon: float = 1.0) -> float` | Normal VaR with mean and standard deviation estimated from a return sample. | series |
| `var_student_t` | `(mean: float, volatility: float, dof: float, confidence: float = 0.95, horizon: float = 1.0) -> float` | VaR under a Student-t distribution scaled to the given volatility (dof > 2). | pure |
| `var_violations` | `(returns: series, var_forecasts: series) -> series` | Indicator series of VaR exceptions: 1 where the return is below minus the VaR forecast. | series |

### finance/swaps

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `forward_swap_rate` | `(dfs: series, start: int, tau: float = 1.0) -> float` | Forward par rate of a swap that starts at payment date `start`. | series |
| `swap_annuity` | `(dfs: series, tau: float = 1.0) -> float` | Swap annuity (PV01 base): tau times the sum of payment-date discount factors. | series |
| `swap_par_rate` | `(dfs: series, tau: float = 1.0) -> float` | Par (fair fixed) rate of a spot-starting single-curve swap. | series |
| `swap_value` | `(notional: float, fixed_rate: float, dfs: series, tau: float = 1.0, payer: bool = true) -> float` | Value of a spot-starting fixed-for-floating swap on a single curve. | series |

### finance/volatility

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `atm_dns_strike` | `(forward: float, sigma: float, t: float) -> float` | Delta-neutral at-the-money straddle strike F exp(sigma^2 t / 2) (FX ATM convention). | pure |
| `bachelier_implied_vol` <br>*also normal_implied_vol* | `(price: float, forward: float, strike: float, t: float, r: float = 0.0, is_call: bool = true) -> float` | Normal (Bachelier) implied volatility in price units per sqrt(year). | pure |
| `black76_implied_vol` | `(price: float, forward: float, strike: float, t: float, r: float, is_call: bool = true) -> float` | Black-76 implied volatility of an option on a forward. | pure |
| `bs_implied_vol` <br>*also implied_volatility* | `(price: float, spot: float, strike: float, t: float, r: float, q: float = 0.0, is_call: bool = true) -> float` | Black-Scholes implied volatility from an option price (Brent solver). | pure |
| `bs_implied_vol_series` | `(prices: series, strikes: series, spot: float, t: float, r: float, q: float = 0.0, is_call: bool = true) -> series` | Implied volatility of several option prices at different strikes (a smile slice). | series |
| `butterfly_strangle` | `(call_vol: float, put_vol: float, atm_vol: float) -> float` | Butterfly (smile convexity): average of the wing volatilities minus the ATM volatility. | pure |
| `iv_brenner_subrahmanyam` | `(price: float, spot: float, t: float) -> float` | Brenner-Subrahmanyam ATM implied volatility approximation: sqrt(2 pi / t) price / spot. | pure |
| `iv_corrado_miller` | `(price: float, spot: float, strike: float, t: float, r: float, q: float = 0.0, is_call: bool = true) -> float` | Corrado-Miller closed-form approximation of the implied volatility. | pure |
| `risk_reversal` | `(call_vol: float, put_vol: float) -> float` | Risk reversal: call volatility minus put volatility at the same delta (e.g. 25-delta). | pure |
| `sabr_alpha_from_atm_vol` | `(atm_vol: float, forward: float, t: float, beta: float, rho: float, nu: float) -> float` | SABR alpha that reproduces a given ATM Black volatility (smallest positive root). | pure |
| `sabr_vol` | `(forward: float, strike: float, t: float, alpha: float, beta: float, rho: float, nu: float) -> float` | SABR implied Black (lognormal) volatility from Hagan et al.'s (2002) asymptotic formula. | pure |
| `strike_from_delta` | `(target_delta: float, spot: float, t: float, r: float, sigma: float, q: float = 0.0) -> float` | Strike with a given Black-Scholes spot delta (positive delta = call, negative = put). | pure |
| `strike_from_forward_delta` | `(target_delta: float, forward: float, t: float, sigma: float) -> float` | Strike with a given forward delta (undiscounted; positive = call, negative = put). | pure |
| `variance_swap_fair_strike` | `(strikes: series, otm_prices: series, forward: float, t: float, r: float) -> float` | Fair volatility strike of a variance swap (square root of the fair variance). | series |
| `variance_swap_fair_variance` | `(strikes: series, otm_prices: series, forward: float, t: float, r: float) -> float` | Fair variance (annualised sigma^2) of a variance swap from a strip of OTM options. | series |
| `vols_from_rr_bf` | `(atm_vol: float, risk_reversal: float, butterfly: float) -> (call_vol: float, put_vol: float)` | Call and put wing volatilities from ATM volatility, risk reversal and butterfly. | pure |

## geometry

### geometry/geo

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `destination_point` | `(lat: float, lon: float, bearing_deg: float, distance: float, radius: float = 6371008.8) -> (lat: float, lon: float)` | Point reached from (lat, lon) after travelling a distance on a great circle with an initial bearing. | pure |
| `geo_midpoint` | `(lat1: float, lon1: float, lat2: float, lon2: float) -> (lat: float, lon: float)` | Midpoint of the great-circle arc between two latitude / longitude points (degrees). | pure |
| `haversine_distance` | `(lat1: float, lon1: float, lat2: float, lon2: float, radius: float = 6371008.8) -> float` | Great-circle distance between two latitude / longitude points (degrees), in metres by default. | pure |
| `initial_bearing` | `(lat1: float, lon1: float, lat2: float, lon2: float) -> float` | Initial great-circle bearing in degrees clockwise from north (0 to 360) from point 1 to point 2. | pure |

### geometry/polygon

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bounding_box` | `(xs: series, ys: series) -> (xmin: float, ymin: float, xmax: float, ymax: float)` | Axis-aligned bounding box (xmin, ymin, xmax, ymax) of a point set. | series |
| `convex_hull` | `(xs: series, ys: series) -> (hull_x: series, hull_y: series)` | Convex hull of a point set: counter-clockwise vertices from the lowest-leftmost point. | series |
| `is_convex_polygon` | `(xs: series, ys: series) -> bool` | True when a simple polygon is convex (all turns go the same way; collinear vertices allowed). | series |
| `point_in_polygon` | `(px: float, py: float, xs: series, ys: series) -> bool` | True when the point lies inside or on the boundary of the simple polygon (either orientation). | series |
| `polygon_area` | `(xs: series, ys: series) -> float` | Area of a simple polygon given by its vertex coordinates (shoelace formula). | series |
| `polygon_centroid` | `(xs: series, ys: series) -> (x: float, y: float)` | Area centroid (x, y) of a simple polygon of either orientation. | series |
| `polygon_perimeter` | `(xs: series, ys: series) -> float` | Length of the closed boundary of a polygon (the last vertex joins the first). | series |
| `polygon_signed_area` | `(xs: series, ys: series) -> float` | Shoelace area of a polygon: positive for counter-clockwise, negative for clockwise vertex order. | series |
| `polyline_length` | `(xs: series, ys: series) -> float` | Length of the open polyline through the points (no closing segment). | series |
| `triangle_area` | `(x1: float, y1: float, x2: float, y2: float, x3: float, y3: float) -> float` | Area of the triangle with the three vertices. | pure |

### geometry/quaternion

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `quat_from_axis_angle` | `(axis: series, angle_deg: float) -> series` | Unit quaternion [w, x, y, z] for a rotation of angle_deg about an axis. | series |
| `quat_multiply` | `(a: series, b: series) -> series` | Hamilton product a * b of two quaternions: the rotation b followed by the rotation a. | series |
| `quat_rotate` | `(q: series, v: series) -> series` | Rotate the 3-vector v by the quaternion q. | series |
| `quat_slerp` | `(a: series, b: series, t: float) -> series` | Spherical linear interpolation between rotations a (t = 0) and b (t = 1) along the shortest arc. | series |
| `quat_to_matrix` | `(q: series) -> matrix` | 3 x 3 rotation matrix of a quaternion (normalised first). | series |

### geometry/rotation

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `rotate_point` | `(x: float, y: float, angle_deg: float, cx: float = 0.0, cy: float = 0.0) -> (x: float, y: float)` | Rotate a point counter-clockwise by an angle in degrees around (cx, cy). | pure |
| `rotation_matrix_2d` | `(angle_deg: float) -> matrix` | 2 x 2 counter-clockwise rotation matrix for an angle in degrees. | pure |
| `rotation_matrix_axis` | `(axis: series, angle_deg: float) -> matrix` | 3 x 3 rotation matrix for a rotation of angle_deg about an axis (right-hand rule). | series |

### geometry/segment

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `point_segment_distance` | `(px: float, py: float, x1: float, y1: float, x2: float, y2: float) -> float` | Shortest distance from a point to a segment (endpoints included). | pure |
| `segment_intersection` | `(ax1: float, ay1: float, ax2: float, ay2: float, bx1: float, by1: float, bx2: float, by2: float) -> (x: float, y: float)` | Intersection point (x, y) of segment A and segment B, endpoints included. | pure |

### geometry/vector

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `angle_between_vectors` | `(a: series, b: series) -> float` | Angle in degrees (0 to 180) between two vectors of any equal length. | series |

## interpolation

### interpolation/bspline

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bspline_basis` | `(knots: series, degree: int, index: int, xq: series) -> series` | Value of the B-spline basis function B_{i,k} at the query points. | series |
| `bspline_clamped_knots` | `(ncoeffs: int, degree: int, lo: float, hi: float) -> series` | Clamped uniform knot vector for a B-spline with ncoeffs control values. | series |
| `bspline_eval` | `(knots: series, coeffs: series, degree: int, xq: series, extrap: int = 0) -> series` | Evaluate a B-spline curve with de Boor's algorithm. | series |

### interpolation/fill

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `fill_nan_interp` | `(x: series, y: series, edge: int = 0) -> series` | Fill NaN gaps in y by linear interpolation against positions x. | series |
| `fill_nan_linear` | `(y: series, edge: int = 0) -> series` | Fill NaN gaps by linear interpolation using the row index as position. | series |

### interpolation/grid

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bicubic` | `(z: matrix, xs: series, ys: series, xq: series, yq: series, extrap: int = 0) -> series` | Smooth Catmull-Rom style bicubic interpolation on a rectilinear grid. | series |
| `bilinear` <br>*also interp2d_linear* | `(z: matrix, xs: series, ys: series, xq: series, yq: series, extrap: int = 0) -> series` | Bilinear interpolation on a rectilinear grid at paired (x, y) queries. | series |
| `nearest_2d` | `(z: matrix, xs: series, ys: series, xq: series, yq: series, extrap: int = 0) -> series` | Nearest-node lookup on a rectilinear grid. | series |

### interpolation/piecewise

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `interp_linear` <br>*also interp1d_linear* | `(x: series, y: series, xq: series, extrap: int = 0) -> series` | Piecewise linear interpolation of (x, y) at query points. | series |
| `interp_linear_at` | `(x: series, y: series, q: float, extrap: int = 0) -> float` | Linear interpolation of (x, y) at one query value. | series |
| `interp_nearest` | `(x: series, y: series, xq: series, extrap: int = 0) -> series` | Nearest-neighbour interpolation: the y of the closest knot. | series |
| `interp_next` | `(x: series, y: series, xq: series, extrap: int = 0) -> series` | Step interpolation taking the next known value (look-ahead hold). | series |
| `interp_previous` | `(x: series, y: series, xq: series, extrap: int = 0) -> series` | Step interpolation holding the last known value (zero-order hold). | series |

### interpolation/piecewise_poly

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `piecewise_poly_derivative` | `(breaks: series, coeffs: matrix) -> matrix` | Coefficients of the derivative of a piecewise polynomial. | series |
| `piecewise_poly_eval` | `(breaks: series, coeffs: matrix, xq: series, extrap: int = 0) -> series` | Evaluate a piecewise polynomial given breakpoints and local coefficients. | series |
| `piecewise_poly_integral` | `(breaks: series, coeffs: matrix, lo: float, hi: float) -> float` | Exact definite integral of a piecewise polynomial between lo and hi. | series |

### interpolation/polynomial

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `barycentric_interp` | `(x: series, y: series, w: series, xq: series, extrap: int = 0) -> series` | Barycentric polynomial interpolation with precomputed weights. | series |
| `barycentric_weights` | `(x: series) -> series` | Barycentric weights of a node set (up to a common scale). | series |
| `chebyshev_interp` | `(y: series, lo: float, hi: float, xq: series, kind: int = 1, extrap: int = 0) -> series` | Interpolate values given at Chebyshev nodes (barycentric, O(n) per query). | series |
| `chebyshev_nodes` | `(n: int, lo: float, hi: float, kind: int = 1) -> series` | Chebyshev nodes on [lo, hi], ascending (roots or extrema). | series |
| `lagrange_interp` <br>*also polynomial_interp* | `(x: series, y: series, xq: series, extrap: int = 0) -> series` | Unique polynomial through all points (Lagrange form), evaluated at queries. | series |
| `neville_interp` | `(x: series, y: series, xq: series, extrap: int = 0) -> series` | Polynomial interpolation by Neville's recursive algorithm. | series |
| `newton_divided_differences` | `(x: series, y: series) -> series` | Newton divided-difference coefficients of the interpolating polynomial. | series |
| `newton_interp` | `(x: series, coeffs: series, xq: series, extrap: int = 0) -> series` | Evaluate a Newton-form polynomial (nodes + divided differences) at queries. | series |

### interpolation/resample

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `interp_monotone_check` | `(y: series) -> int` | Classify a series as strictly/weakly increasing or decreasing (or neither). | series |
| `inverse_interp` | `(x: series, y: series, yq: series, method: int = 0) -> series` | Find x where the interpolant of a monotone (x, y) curve equals yq. | series |
| `resample_step` | `(x: series, y: series, dx: float) -> series` | Resample (x, y) at x_first, x_first + dx, ... up to x_last by linear interpolation. | series |
| `resample_uniform` | `(x: series, y: series, n: int) -> series` | Resample (x, y) onto n evenly spaced points by linear interpolation. | series |

### interpolation/scalar

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bilinear_scalar` | `(q00: float, q10: float, q01: float, q11: float, tx: float, ty: float) -> float` | Bilinear blend of four corner values with fractions tx and ty. | pure |
| `catmull_rom_scalar` | `(y0: float, y1: float, y2: float, y3: float, t: float) -> float` | Catmull-Rom cubic through y1 and y2 using neighbours y0 and y3. | pure |
| `cosine_interp` | `(a: float, b: float, t: float) -> float` | Cosine easing between a and b (zero slope at both ends). | pure |
| `hermite_scalar` | `(p0: float, m0: float, p1: float, m1: float, t: float) -> float` | Cubic Hermite on [0, 1] from end values p0, p1 and end slopes m0, m1. | pure |

### interpolation/shape_preserving

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `akima` | `(x: series, y: series, xq: series, extrap: int = 0) -> series` | Akima cubic interpolation: local, low overshoot, robust to outliers. | series |
| `akima_slopes` | `(x: series, y: series, modified: bool = false) -> series` | Akima (or makima) slope at each knot, for use with cubic_hermite. | series |
| `cubic_hermite` | `(x: series, y: series, dydx: series, xq: series, extrap: int = 0) -> series` | Piecewise cubic Hermite interpolation from values and slopes at the knots. | series |
| `makima` | `(x: series, y: series, xq: series, extrap: int = 0) -> series` | Modified Akima (makima) interpolation with less overshoot at flat spots. | series |
| `pchip` | `(x: series, y: series, xq: series, extrap: int = 0) -> series` | Monotone shape-preserving cubic (PCHIP) interpolation, no overshoot. | series |
| `pchip_at` | `(x: series, y: series, q: float, extrap: int = 0) -> float` | PCHIP value at one query point. | series |
| `pchip_derivative` | `(x: series, y: series, xq: series, extrap: int = 0) -> series` | Slope of the PCHIP interpolant at the query points. | series |
| `pchip_slopes` | `(x: series, y: series) -> series` | The PCHIP slope at each knot (feed to cubic_hermite). | series |

### interpolation/smoothing

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `rbf_interp_1d` <br>*also rbf_interpolate* | `(x: series, y: series, xq: series, kernel: int = 3, epsilon: float = 1.0, extrap: int = 0) -> series` | Radial basis function interpolation in one dimension. | series |
| `smoothing_spline` | `(x: series, y: series, lam: float, xq: series, extrap: int = 0) -> series` | Reinsch cubic smoothing spline: trade fit against curvature with lam. | series |
| `smoothing_spline_fit` | `(x: series, y: series, lam: float) -> series` | Smoothed values at the data points for a Reinsch smoothing spline. | series |

### interpolation/spline

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `spline_at` | `(x: series, y: series, q: float, bc: int = 1, extrap: int = 0) -> float` | Cubic spline value at one query (bc: 0 natural, 1 not-a-knot, 2 periodic). | series |
| `spline_clamped` | `(x: series, y: series, slope_left: float, slope_right: float, xq: series, extrap: int = 0) -> series` | Cubic spline with prescribed first derivatives at both ends. | series |
| `spline_coefficients` | `(x: series, y: series, bc: int = 1) -> matrix` | Polynomial coefficients of each cubic spline piece as an (n-1) x 4 matrix. | series |
| `spline_cumulative_integral` | `(x: series, y: series, bc: int = 1) -> series` | Running integral of the cubic spline, evaluated at each knot. | series |
| `spline_derivative` | `(x: series, y: series, xq: series, order: int = 1, bc: int = 1, extrap: int = 0) -> series` | First, second or third derivative of the cubic spline through the points. | series |
| `spline_integral` | `(x: series, y: series, lo: float, hi: float, bc: int = 1) -> float` | Exact integral of the cubic spline through the points between lo and hi. | series |
| `spline_natural` | `(x: series, y: series, xq: series, extrap: int = 0) -> series` | Natural cubic spline (zero curvature at the ends) through the points. | series |
| `spline_not_a_knot` <br>*also cubic_spline* | `(x: series, y: series, xq: series, extrap: int = 0) -> series` | Cubic spline with not-a-knot ends (scipy CubicSpline default). | series |
| `spline_periodic` | `(x: series, y: series, xq: series) -> series` | Periodic cubic spline; queries wrap around the period. | series |

## levels

### levels/fibonacci

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `fibonacci_extension` <br>*also fib_extension* | `(start: float, end: float, retrace: float, ratio: float) -> float` | Fibonacci extension target: retrace + ratio * (end - start). | pure |
| `fibonacci_retracement` <br>*also fib_retracement* | `(high: float, low: float, ratio: float) -> float` | Fibonacci retracement level of a swing: high - ratio * (high - low). | pure |

### levels/pivots

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `camarilla_pivots` | `(high: float, low: float, close: float) -> (pivot: float, r1: float, r2: float, r3: float, r4: float, s1: float, s2: float, s3: float, s4: float)` | Camarilla pivots: close +/- 1.1 * range / 12, / 6, / 4 and / 2. | pure |
| `central_pivot_range` <br>*also cpr* | `(high: float, low: float, close: float) -> (bc: float, pivot: float, tc: float)` | Central pivot range (CPR): bottom central, pivot and top central. | pure |
| `classic_pivots` <br>*also pivot_points, floor_pivots* | `(high: float, low: float, close: float) -> (pivot: float, r1: float, r2: float, r3: float, s1: float, s2: float, s3: float)` | Classic floor-trader pivot point with three resistance and three support levels. | pure |
| `demark_pivots` <br>*also demark_pivot_points* | `(open: float, high: float, low: float, close: float) -> (pivot: float, r1: float, s1: float)` | Tom DeMark pivot with one resistance and one support level. | pure |
| `fibonacci_pivots` | `(high: float, low: float, close: float) -> (pivot: float, r1: float, r2: float, r3: float, s1: float, s2: float, s3: float)` | Fibonacci pivot levels: P +/- 0.382, 0.618 and 1.0 of the previous range. | pure |
| `woodie_pivots` | `(high: float, low: float, close: float) -> (pivot: float, r1: float, r2: float, s1: float, s2: float)` | Woodie pivots: pivot (H + L + 2 C) / 4 with two resistance and two support levels. | pure |

## linear_algebra

### linear_algebra/arithmetic

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `cross3` <br>*also cross_product* | `(a: series, b: series) -> series` | Cross product of two 3-D vectors. | series |
| `mat_abs` | `(m: matrix) -> matrix` | Absolute value of every entry. | series |
| `mat_add` <br>*also mat_plus* | `(a: matrix, b: matrix) -> matrix` | Element-wise sum of two matrices. | series |
| `mat_add_scalar` | `(m: matrix, s: float) -> matrix` | Add a scalar to every entry. | series |
| `mat_apply_vec` <br>*also matvec* | `(m: matrix, v: series) -> series` | Matrix-vector product M v. | series |
| `mat_bilinear_form` | `(x: series, m: matrix, y: series) -> float` | Bilinear form x^T M y. | series |
| `mat_commutator` | `(a: matrix, b: matrix) -> matrix` | Commutator AB - BA of two square matrices. | series |
| `mat_dot` <br>*also dot, dot_product, inner_product* | `(a: series, b: series) -> float` | Dot (inner) product of two vectors. | series |
| `mat_hadamard` <br>*also hadamard* | `(a: matrix, b: matrix) -> matrix` | Element-wise (Hadamard) product of two matrices. | series |
| `mat_hdiv` <br>*also mat_elementwise_div* | `(a: matrix, b: matrix) -> matrix` | Element-wise quotient of two matrices. | series |
| `mat_kron` <br>*also kron, kronecker* | `(a: matrix, b: matrix) -> matrix` | Kronecker product of two matrices. | series |
| `mat_lincomb` <br>*also mat_axpby* | `(a: matrix, alpha: float, b: matrix, beta: float) -> matrix` | Linear combination alpha A + beta B. | series |
| `mat_mul` <br>*also matmul, matrix_product* | `(a: matrix, b: matrix) -> matrix` | Matrix product A B. | series |
| `mat_outer` <br>*also outer_product* | `(a: series, b: series) -> matrix` | Outer product of two vectors as a matrix. | series |
| `mat_power` <br>*also matrix_power* | `(m: matrix, n: int) -> matrix` | Integer power of a square matrix (negative n uses the inverse). | series |
| `mat_quadratic_form` | `(x: series, m: matrix) -> float` | Quadratic form x^T M x. | series |
| `mat_scale` | `(m: matrix, s: float) -> matrix` | Multiply every entry by a scalar. | series |
| `mat_sub` <br>*also mat_minus* | `(a: matrix, b: matrix) -> matrix` | Element-wise difference of two matrices. | series |
| `triple_product` | `(a: series, b: series, c: series) -> float` | Scalar triple product a . (b x c). | series |
| `vec_apply_mat` | `(v: series, m: matrix) -> series` | Row vector times matrix v^T M. | series |

### linear_algebra/construction

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `mat_col` | `(m: matrix, j: int) -> series` | Column j of a matrix as a list. | series |
| `mat_cols` | `(m: matrix) -> int` | Number of columns of a matrix. | series |
| `mat_diag` <br>*also diagonal_matrix* | `(v: series, k: int = 0) -> matrix` | Square matrix with the list v on its k-th diagonal. | series |
| `mat_diagonal` | `(m: matrix, k: int = 0) -> series` | The k-th diagonal of a matrix (0 main, k > 0 above, k < 0 below). | series |
| `mat_drop_col` <br>*also mat_remove_col* | `(m: matrix, j: int) -> matrix` | Remove column j. | series |
| `mat_drop_row` <br>*also mat_remove_row* | `(m: matrix, i: int) -> matrix` | Remove row i. | series |
| `mat_flip_lr` | `(m: matrix) -> matrix` | Reverse the order of the columns. | series |
| `mat_flip_ud` | `(m: matrix) -> matrix` | Reverse the order of the rows. | series |
| `mat_from_cols` | `(values: series, rows: int) -> matrix` | Build a matrix from a column-major list of values. | series |
| `mat_from_rows` <br>*also matrix_from_rows* | `(values: series, cols: int) -> matrix` | Build a matrix from a row-major list of values. | series |
| `mat_full` | `(rows: int, cols: int, value: float) -> matrix` | A matrix with every entry equal to value. | series |
| `mat_get` <br>*also mat_at* | `(m: matrix, i: int, j: int) -> float` | Entry at row i, column j (0-based). | series |
| `mat_hstack` <br>*also mat_cbind* | `(a: matrix, b: matrix) -> matrix` | Place two matrices side by side (same number of rows). | series |
| `mat_identity` <br>*also identity_matrix* | `(n: int) -> matrix` | The n x n identity matrix. | series |
| `mat_ones` | `(rows: int, cols: int) -> matrix` | A matrix of ones. | series |
| `mat_reshape` | `(m: matrix, rows: int, cols: int) -> matrix` | Reshape a matrix keeping row-major order (one dimension may be -1). | series |
| `mat_row` | `(m: matrix, i: int) -> series` | Row i of a matrix as a list. | series |
| `mat_rows` | `(m: matrix) -> int` | Number of rows of a matrix. | series |
| `mat_set` | `(m: matrix, i: int, j: int, value: float) -> matrix` | Copy of a matrix with one entry replaced. | series |
| `mat_submatrix` <br>*also mat_slice* | `(m: matrix, r0: int, r1: int, c0: int, c1: int) -> matrix` | Rows r0..r1-1 and columns c0..c1-1 (half open, like slicing). | series |
| `mat_swap_cols` | `(m: matrix, i: int, j: int) -> matrix` | Exchange two columns. | series |
| `mat_swap_rows` | `(m: matrix, i: int, j: int) -> matrix` | Exchange two rows. | series |
| `mat_to_list` <br>*also mat_flatten* | `(m: matrix) -> series` | Flatten a matrix to a list in row-major order. | series |
| `mat_transpose` <br>*also transpose* | `(m: matrix) -> matrix` | Transpose of a matrix. | series |
| `mat_tril` | `(m: matrix, k: int = 0) -> matrix` | Lower triangular part (entries above the k-th diagonal set to zero). | series |
| `mat_triu` | `(m: matrix, k: int = 0) -> matrix` | Upper triangular part (entries below the k-th diagonal set to zero). | series |
| `mat_vectorize` | `(m: matrix) -> series` | Stack the columns of a matrix into one list (the vec operator). | series |
| `mat_vstack` <br>*also mat_rbind* | `(a: matrix, b: matrix) -> matrix` | Stack one matrix below another (same number of columns). | series |
| `mat_zeros` | `(rows: int, cols: int) -> matrix` | A matrix of zeros. | series |

### linear_algebra/decompositions

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `cholesky` <br>*also chol* | `(m: matrix) -> matrix` | Lower Cholesky factor L of a symmetric positive definite matrix, A = L L^T. | series |
| `column_space` <br>*also range_space, orth* | `(m: matrix, tol: float = 0.0) -> matrix` | Orthonormal basis of the column space (range) of a matrix. | series |
| `lu` | `(m: matrix) -> (l: matrix, u: matrix, p: matrix)` | LU decomposition with partial pivoting, A = P L U. | series |
| `mat_orthonormalize` <br>*also gram_schmidt* | `(m: matrix, tol: float = 1e-12) -> matrix` | Orthonormal basis of the column space by Gram-Schmidt (dependent columns dropped). | series |
| `null_space` <br>*also nullspace, kernel* | `(m: matrix, tol: float = 0.0) -> matrix` | Orthonormal basis of the null space {x : A x = 0} as columns. | series |
| `polar` | `(m: matrix) -> (u: matrix, p: matrix)` | Right polar decomposition A = U P. | series |
| `qr` | `(m: matrix) -> (q: matrix, r: matrix)` | Reduced QR decomposition by Householder reflections, A = Q R. | series |
| `qr_full` | `(m: matrix) -> (q: matrix, r: matrix)` | Complete QR decomposition: Q is square orthogonal. | series |
| `row_space` | `(m: matrix, tol: float = 0.0) -> matrix` | Orthonormal basis of the row space of a matrix. | series |
| `singular_values` <br>*also svdvals* | `(m: matrix) -> series` | Singular values in descending order. | series |
| `svd` | `(m: matrix) -> (u: matrix, s: series, vt: matrix)` | Thin singular value decomposition A = U diag(s) V^T. | series |
| `svd_full` | `(m: matrix) -> (u: matrix, s: series, vt: matrix)` | Full SVD with square orthogonal U and V^T. | series |

### linear_algebra/eigen

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `eig_sym` <br>*also eigh* | `(m: matrix) -> (values: series, vectors: matrix)` | Eigenvalues (ascending) and orthonormal eigenvectors of a symmetric matrix. | series |
| `eigen` <br>*also eig, eigvals* | `(m: matrix) -> (real: series, imag: series)` | All eigenvalues of a general square matrix as real and imaginary parts. | series |
| `eigenvalues_real` | `(m: matrix) -> series` | Real parts of all eigenvalues of a square matrix (sorted). | series |
| `eigenvalues_sym` <br>*also eigvalsh* | `(m: matrix) -> series` | Eigenvalues of a symmetric matrix in ascending order. | series |
| `hessenberg` | `(m: matrix) -> matrix` | Upper Hessenberg form of a square matrix (zeros below the first sub-diagonal). | series |
| `spectral_radius` | `(m: matrix) -> float` | Largest eigenvalue modulus max \|lambda\|. | series |

### linear_algebra/functions

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `mat_expm` <br>*also expm* | `(m: matrix) -> matrix` | Matrix exponential e^A. | series |
| `mat_logm` <br>*also logm* | `(m: matrix) -> matrix` | Principal matrix logarithm. | series |
| `mat_sqrtm` <br>*also sqrtm* | `(m: matrix) -> matrix` | Principal square root of a matrix. | series |
| `matrix_sign` <br>*also signm* | `(m: matrix) -> matrix` | Matrix sign function by scaled Newton iteration. | series |

### linear_algebra/properties

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `mat_col_means` | `(m: matrix) -> series` | Mean of each column (NaN skipped). | series |
| `mat_col_sums` | `(m: matrix) -> series` | Sum of each column (NaN skipped). | series |
| `mat_cond` <br>*also cond, condition_number* | `(m: matrix) -> float` | 2-norm condition number s_max / s_min. | series |
| `mat_cond_1` | `(m: matrix) -> float` | 1-norm condition number \|A\|_1 \|A^-1\|_1 of a square matrix. | series |
| `mat_det` <br>*also det, determinant* | `(m: matrix) -> float` | Determinant of a square matrix. | series |
| `mat_has_nan` | `(m: matrix) -> bool` | True if any entry is NaN. | series |
| `mat_is_diagonal` | `(m: matrix, tol: float = 0.0) -> bool` | True if all off-diagonal entries are within tol of zero. | series |
| `mat_is_orthogonal` | `(m: matrix, tol: float = 1e-10) -> bool` | True if M^T M equals the identity within tol (square matrices). | series |
| `mat_is_positive_definite` | `(m: matrix, tol: float = 1e-10) -> bool` | True if the matrix is symmetric (within tol) and positive definite. | series |
| `mat_is_square` | `(m: matrix) -> bool` | True for a non-empty matrix with as many rows as columns. | series |
| `mat_is_symmetric` | `(m: matrix, tol: float = 1e-12) -> bool` | True if the matrix equals its transpose within a tolerance. | series |
| `mat_is_triangular` | `(m: matrix, upper: bool = true, tol: float = 0.0) -> bool` | True if the matrix is upper (or lower) triangular within tol. | series |
| `mat_max` | `(m: matrix) -> float` | Largest entry (NaN skipped). | series |
| `mat_mean` | `(m: matrix) -> float` | Mean of all entries (NaN skipped). | series |
| `mat_min` | `(m: matrix) -> float` | Smallest entry (NaN skipped). | series |
| `mat_norm` <br>*also matrix_norm* | `(m: matrix, kind: text = "fro") -> float` | Matrix norm selected by name: fro, 1, inf, 2, max or nuc. | series |
| `mat_norm_1` | `(m: matrix) -> float` | Matrix 1-norm: the largest absolute column sum. | series |
| `mat_norm_fro` | `(m: matrix) -> float` | Frobenius norm. | series |
| `mat_norm_inf` | `(m: matrix) -> float` | Matrix infinity-norm: the largest absolute row sum. | series |
| `mat_norm_max` | `(m: matrix) -> float` | Largest absolute entry. | series |
| `mat_nullity` | `(m: matrix) -> int` | Dimension of the null space: columns minus rank. | series |
| `mat_rank` <br>*also matrix_rank* | `(m: matrix) -> int` | Numerical rank: singular values above max(m, n) eps s_max. | series |
| `mat_rank_tol` | `(m: matrix, tol: float) -> int` | Rank counting singular values greater than an absolute tolerance. | series |
| `mat_row_means` | `(m: matrix) -> series` | Mean of each row (NaN skipped). | series |
| `mat_row_sums` | `(m: matrix) -> series` | Sum of each row (NaN skipped). | series |
| `mat_slogdet` <br>*also slogdet* | `(m: matrix) -> (sign: float, logabsdet: float)` | Sign and natural log of the absolute determinant. | series |
| `mat_sum` | `(m: matrix) -> float` | Sum of all entries (NaN skipped). | series |
| `mat_trace` <br>*also trace* | `(m: matrix) -> float` | Sum of the diagonal entries. | series |

### linear_algebra/solvers

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `cholesky_solve` | `(a: matrix, b: series) -> series` | Solve A x = b for symmetric positive definite A via Cholesky. | series |
| `conjugate_gradient` <br>*also cg_solve* | `(a: matrix, b: series, tol: float = 1e-10, max_iter: int = 0) -> series` | Solve A x = b for symmetric positive definite A by conjugate gradients. | series |
| `gauss_seidel` | `(a: matrix, b: series, tol: float = 1e-12, max_iter: int = 10000) -> series` | Solve A x = b by Gauss-Seidel sweeps (diagonally dominant systems). | series |
| `lstsq` <br>*also least_squares* | `(a: matrix, b: series) -> series` | Least squares solution of A x = b (minimum norm if rank deficient). | series |
| `lstsq_matrix` | `(a: matrix, b: matrix) -> matrix` | Least squares solution of A X = B for several right-hand sides. | series |
| `lstsq_weighted` | `(a: matrix, b: series, w: series) -> series` | Weighted least squares: minimise sum w_i (a_i x - b_i)^2. | series |
| `mat_inverse` <br>*also inv, inverse* | `(m: matrix) -> matrix` | Inverse of a square matrix. | series |
| `mat_pinv` <br>*also pinv, pseudo_inverse* | `(m: matrix) -> matrix` | Moore-Penrose pseudo-inverse. | series |
| `mat_rref` <br>*also rref* | `(m: matrix, tol: float = 1e-12) -> matrix` | Reduced row echelon form by Gauss-Jordan elimination. | series |
| `mat_solve` <br>*also solve* | `(a: matrix, b: matrix) -> matrix` | Solve A X = B for square A (B may have several columns). | series |
| `mat_solve_triangular` <br>*also solve_triangular* | `(a: matrix, b: matrix, lower: bool = true) -> matrix` | Solve a triangular system by substitution. | series |
| `solve_vec` <br>*also solve_linear* | `(a: matrix, b: series) -> series` | Solve A x = b for a vector b. | series |
| `tridiagonal_solve` | `(lower: series, diag: series, upper: series, rhs: series) -> series` | Solve a tridiagonal system with the Thomas algorithm. | series |

### linear_algebra/special

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `mat_circulant` | `(c: series) -> matrix` | Circulant matrix whose first column is c. | series |
| `mat_companion` | `(p: series) -> matrix` | Companion matrix of a polynomial (coefficients highest degree first). | series |
| `mat_hankel` | `(c: series, r: series) -> matrix` | Hankel matrix with first column c and last row r. | series |
| `mat_hilbert` | `(n: int) -> matrix` | The n x n Hilbert matrix, a classic ill-conditioned test matrix. | series |
| `mat_pascal` | `(n: int) -> matrix` | Symmetric Pascal matrix of binomial coefficients. | series |
| `mat_rotation` | `(theta: float) -> matrix` | 2 x 2 counter-clockwise rotation matrix for an angle in radians. | series |
| `mat_toeplitz` | `(c: series, r: series) -> matrix` | Toeplitz matrix with first column c and first row r. | series |
| `mat_tridiagonal` | `(lower: series, diag: series, upper: series) -> matrix` | Tridiagonal matrix from its three diagonals. | series |
| `mat_vandermonde` | `(x: series, n: int, increasing: bool = false) -> matrix` | Vandermonde matrix with columns x^(n-1), ..., x, 1 (or ascending). | series |

### linear_algebra/statistics

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `covariance_shrunk` | `(cov: matrix, alpha: float) -> matrix` | Linear shrinkage of a covariance matrix towards a scaled identity. | series |
| `gram_matrix` | `(m: matrix) -> matrix` | Gram matrix M^T M of the columns. | series |
| `hat_matrix` <br>*also projection_matrix* | `(a: matrix) -> matrix` | Projection (hat) matrix onto the column space: X (X^T X)^+ X^T. | series |
| `leverage` <br>*also hat_values* | `(a: matrix) -> series` | Leverage of each observation: the diagonal of the hat matrix. | series |
| `mahalanobis` | `(x: series, mean: series, cov: matrix) -> float` | Mahalanobis distance of a point from a distribution. | series |
| `mahalanobis_sq` | `(x: series, mean: series, cov: matrix) -> float` | Squared Mahalanobis distance (chi-square distributed for normal data). | series |
| `mat_center` <br>*also demean* | `(m: matrix) -> matrix` | Subtract each column's mean. | series |
| `mat_standardize` <br>*also zscore_columns* | `(m: matrix, ddof: int = 1) -> matrix` | Z-score every column: (x - mean) / sd. | series |
| `min_variance_weights` | `(cov: matrix) -> series` | Global minimum variance portfolio weights (summing to 1, shorting allowed). | series |
| `pca` | `(m: matrix, k: int) -> (scores: matrix, components: matrix, explained: series)` | Principal component analysis of the column-centred data. | series |
| `portfolio_variance` | `(w: series, cov: matrix) -> float` | Variance of a portfolio with weights w and covariance matrix cov. | series |
| `ridge_solve` <br>*also ridge_regression, tikhonov* | `(a: matrix, b: series, penalty: float) -> series` | Ridge (Tikhonov) regression coefficients. | series |
| `risk_contributions` | `(w: series, cov: matrix) -> series` | Each asset's contribution to portfolio volatility. | series |
| `whitening_matrix` | `(cov: matrix) -> matrix` | Symmetric whitening transform cov^(-1/2). | series |

### linear_algebra/vectors

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `vec_angle` | `(a: series, b: series) -> float` | Angle between two vectors in radians (0 to pi). | series |
| `vec_cosine_similarity` | `(a: series, b: series) -> float` | Cosine of the angle between two vectors. | series |
| `vec_distance` <br>*also euclidean_distance* | `(a: series, b: series, p: float = 2.0) -> float` | p-norm distance between two vectors. | series |
| `vec_norm` <br>*also norm, vector_norm* | `(v: series, p: float = 2.0) -> float` | p-norm of a vector (Euclidean by default). | series |
| `vec_normalize` <br>*also unit_vector* | `(v: series, p: float = 2.0) -> series` | Scale a vector to unit p-norm. | series |
| `vec_project` | `(a: series, onto: series) -> series` | Orthogonal projection of a onto the direction of another vector. | series |

## ml

### ml/distance

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bhattacharyya_distance` | `(p: series, q: series) -> float` | Bhattacharyya distance -ln sum sqrt(p q). | series |
| `braycurtis_distance` | `(a: series, b: series) -> float` | Bray-Curtis dissimilarity sum \|a - b\| / sum \|a + b\|. | series |
| `canberra_distance` | `(a: series, b: series) -> float` | Canberra distance sum \|a - b\| / (\|a\| + \|b\|). | series |
| `cdist` | `(a: matrix, b: matrix, metric: text = "euclidean", p: float = 2.0) -> matrix` | Distance matrix between the rows of a and the rows of b (scipy cdist). | series |
| `chebyshev_distance` | `(a: series, b: series) -> float` | Chebyshev (L-infinity) distance max \|a - b\|. | series |
| `chi_square_distance` | `(p: series, q: series) -> float` | Chi-square distance 0.5 sum (p - q)^2 / (p + q) between histograms. | series |
| `correlation_distance` | `(a: series, b: series) -> float` | Correlation distance 1 - Pearson r, clipped to [0, 2]. | series |
| `cosine_distance` | `(a: series, b: series) -> float` | Cosine distance 1 - cos(angle), clipped to [0, 2]. | series |
| `dice_distance` | `(a: series, b: series) -> float` | Dice distance of the nonzero patterns: (TF + FT) / (2 TT + TF + FT). | series |
| `discrete_frechet` | `(a: series, b: series) -> float` | Discrete Frechet ("dog leash") distance between two 1-D curves. | series |
| `dtw_distance` | `(a: series, b: series, window: int = -1) -> float` | Dynamic time warping distance with \|a_i - b_j\| local cost (sum along the optimal path). | series |
| `dtw_path` | `(a: series, b: series, window: int = -1) -> (path_a: ints, path_b: ints)` | Optimal DTW warping path as index pairs (path_a[k], path_b[k]) from (0, 0) to the last samples. | series |
| `edr_distance` | `(a: series, b: series, eps: float) -> int` | Edit distance on real sequences: indels cost 1, substitution 0 when \|a_i - b_j\| <= eps else 1. | series |
| `energy_distance` | `(u: series, v: series) -> float` | Energy distance between two 1-D samples (scipy energy_distance). | series |
| `hamming_fraction` | `(a: series, b: series) -> float` | Fraction of positions where a and b differ (vector Hamming distance). | series |
| `hellinger_distance` | `(p: series, q: series) -> float` | Hellinger distance sqrt(0.5 sum (sqrt p - sqrt q)^2), in [0, 1]. | series |
| `jaccard_distance` | `(a: series, b: series) -> float` | Jaccard distance of the nonzero patterns: (TF + FT) / (TT + TF + FT). | series |
| `kde_pdf` | `(data: series, grid: series, bandwidth: float, kernel: text = "gaussian") -> series` | Kernel density estimate of a 1-D sample evaluated at the grid points. | series |
| `kernel_matrix` | `(m: matrix, kernel: text, gamma: float = 0.0, degree: float = 3.0, coef0: float = 1.0) -> matrix` | Gram matrix of the rows of m for a named kernel (sklearn pairwise kernels). | series |
| `knn_classify` | `(query: series, data: matrix, labels: ints, k: int, metric: text = "euclidean") -> int` | Majority label among the k nearest rows of data (ties: smaller label). | series |
| `knn_indices` | `(query: series, data: matrix, k: int, metric: text = "euclidean") -> ints` | Indices of the k nearest rows of data, nearest first. | series |
| `knn_regress` | `(query: series, data: matrix, y: series, k: int, metric: text = "euclidean") -> float` | Mean of y over the k nearest rows of data (k-NN regression). | series |
| `laplacian_kernel` | `(a: series, b: series, gamma: float) -> float` | Laplacian kernel exp(-gamma \|a - b\|_1). | series |
| `lcss_length` | `(a: series, b: series, eps: float) -> int` | Longest common subsequence length where values match when \|a_i - b_j\| <= eps. | series |
| `manhattan_distance` | `(a: series, b: series) -> float` | Manhattan (city-block, L1) distance sum \|a - b\|. | series |
| `minkowski_distance` | `(a: series, b: series, p: float) -> float` | Minkowski distance (sum \|a - b\|^p)^(1/p) of order p. | series |
| `nearest_neighbor` | `(query: series, data: matrix, metric: text = "euclidean") -> int` | Row index of the nearest row of data to the query point. | series |
| `pdist` | `(m: matrix, metric: text = "euclidean", p: float = 2.0) -> series` | Condensed pairwise distances between the rows of a matrix (scipy pdist order). | series |
| `polynomial_kernel` | `(a: series, b: series, degree: float, gamma: float, coef0: float) -> float` | Polynomial kernel (gamma a.b + coef0)^degree. | series |
| `rbf_kernel` | `(a: series, b: series, gamma: float) -> float` | Gaussian RBF kernel exp(-gamma \|a - b\|^2). | series |
| `seuclidean_distance` | `(a: series, b: series, var: series) -> float` | Standardised Euclidean distance sqrt(sum (a - b)^2 / var). | series |
| `sigmoid_kernel` | `(a: series, b: series, gamma: float, coef0: float) -> float` | Sigmoid (tanh) kernel tanh(gamma a.b + coef0). | series |
| `sq_euclidean` | `(a: series, b: series) -> float` | Squared Euclidean distance sum (a - b)^2. | series |
| `squareform` | `(d: series) -> matrix` | Condensed distance vector to a full symmetric matrix with a zero diagonal (scipy squareform). | series |
| `total_variation_distance` | `(p: series, q: series) -> float` | Total variation distance 0.5 sum \|p - q\|, in [0, 1]. | series |
| `wasserstein_1d` | `(u: series, v: series) -> float` | First Wasserstein (earth mover) distance between two 1-D samples (scipy wasserstein_distance). | series |

## momentum

### momentum/macd

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `apo` | `(x: float, fast: int = 12, slow: int = 26) -> float` | Absolute price oscillator: EMA(fast) - EMA(slow). | stream |
| `macd` | `(x: float, fast: int = 12, slow: int = 26, signal: int = 9) -> (macd: float, signal: float, hist: float)` | MACD: EMA(fast) - EMA(slow), its EMA signal line and the histogram. | stream |
| `macd_hist` <br>*also macd_histogram* | `(x: float, fast: int = 12, slow: int = 26, signal: int = 9) -> float` | MACD histogram: MACD line minus its signal line. | stream |
| `macd_line` <br>*also macd_value* | `(x: float, fast: int = 12, slow: int = 26) -> float` | MACD line: EMA(fast) - EMA(slow). | stream |
| `macd_signal` | `(x: float, fast: int = 12, slow: int = 26, signal: int = 9) -> float` | MACD signal line: EMA(signal) of the MACD line. | stream |
| `ppo` | `(x: float, fast: int = 12, slow: int = 26) -> float` | Percentage price oscillator: 100 * (EMA(fast) - EMA(slow)) / EMA(slow). | stream |
| `ppo_full` | `(x: float, fast: int = 12, slow: int = 26, signal: int = 9) -> (ppo: float, signal: float, hist: float)` | PPO with its EMA signal line and histogram. | stream |

### momentum/oscillator

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `accelerator_oscillator` <br>*also ac* | `(high: float, low: float, fast: int = 5, slow: int = 34, smooth: int = 5) -> float` | Accelerator oscillator: AO - SMA(AO, smooth). | stream |
| `awesome_oscillator` <br>*also ao* | `(high: float, low: float, fast: int = 5, slow: int = 34) -> float` | Awesome oscillator: SMA(median price, fast) - SMA(median price, slow). | stream |
| `bear_power` | `(high: float, low: float, close: float, n: int = 13) -> float` | Elder bear power: low - EMA(close, n). | stream |
| `bop` | `(open: float, high: float, low: float, close: float) -> float` | Balance of power of one bar: (close - open) / (high - low). | pure |
| `bop_smooth` | `(open: float, high: float, low: float, close: float, n: int = 14) -> float` | Balance of power smoothed with an SMA over n rows. | stream |
| `bull_power` | `(high: float, low: float, close: float, n: int = 13) -> float` | Elder bull power: high - EMA(close, n). | stream |
| `cci` | `(high: float, low: float, close: float, n: int = 20) -> float` | Commodity channel index: (TP - SMA(TP)) / (0.015 * mean absolute deviation). | stream |
| `cmo` | `(x: float, n: int = 14) -> float` | Chande momentum oscillator: 100 (sum up - sum down) / (sum up + sum down). | stream |
| `connors_rsi` <br>*also crsi* | `(x: float, rsi_n: int = 3, streak_n: int = 2, rank_n: int = 100) -> float` | Connors RSI: mean of RSI(x), RSI of the up/down streak and the percent rank of the 1-row ROC. | stream |
| `coppock` | `(x: float, long_n: int = 14, short_n: int = 11, wma_n: int = 10) -> float` | Coppock curve: WMA(wma_n) of ROC(long_n) + ROC(short_n) in percent. | stream |
| `dpo` | `(x: float, n: int = 20) -> float` | Detrended price oscillator: price from n/2 + 1 rows ago minus SMA(n). | stream |
| `ehlers_fisher` <br>*also fisher_oscillator* | `(high: float, low: float, n: int = 10) -> (fisher: float, trigger: float)` | Ehlers Fisher transform of the median price: (fisher, trigger = previous fisher). | stream |
| `elder_ray` | `(high: float, low: float, close: float, n: int = 13) -> (bull: float, bear: float)` | Elder ray: (bull power = high - EMA(close), bear power = low - EMA(close)). | stream |
| `ibs` <br>*also internal_bar_strength* | `(high: float, low: float, close: float) -> float` | Internal bar strength: (close - low) / (high - low), 0 to 1. | pure |
| `kst` | `(x: float, r1: int = 10, r2: int = 15, r3: int = 20, r4: int = 30, s1: int = 10, s2: int = 10, s3: int = 10, s4: int = 15, signal: int = 9) -> (kst: float, signal: float)` | Pring's know sure thing: weighted sum of four smoothed rates of change, and its signal. | stream |
| `mass_index` | `(high: float, low: float, ema_n: int = 9, sum_n: int = 25) -> float` | Mass index (Dorsey): sum of EMA(range) / EMA(EMA(range)) over sum_n rows. | stream |
| `momentum` <br>*also mom* | `(x: float, n: int = 10) -> float` | Momentum: x - x[n rows ago] (price units). | stream |
| `qstick` | `(open: float, close: float, n: int = 8) -> float` | Qstick: SMA of close - open over n rows. | stream |
| `roc_percent_rank` | `(x: float, n: int = 100) -> float` | Percent rank of the 1-row percent change among the previous n changes. | stream |
| `rsi` | `(x: float, n: int = 14) -> float` | Relative strength index with Wilder smoothing (0 to 100). | stream |
| `rvgi` | `(open: float, high: float, low: float, close: float, n: int = 10) -> (rvgi: float, signal: float)` | Relative vigor index (Ehlers): SMA ratio of smoothed close-open to smoothed range, and signal. | stream |
| `rvi` | `(x: float, n: int = 10, smooth: int = 14) -> float` | Relative volatility index (Dorsey): RSI-style ratio of upward and downward volatility. | stream |
| `stoch_rsi` <br>*also stochrsi* | `(x: float, rsi_n: int = 14, stoch_n: int = 14, k: int = 3, d: int = 3) -> (k: float, d: float)` | Stochastic RSI with SMA smoothing: (%K, %D) on a 0 to 100 scale. | stream |
| `stoch_rsi_raw` | `(x: float, rsi_n: int = 14, stoch_n: int = 14) -> float` | Stochastic of the RSI: 100 (RSI - lowest RSI) / (highest RSI - lowest RSI). | stream |
| `streak_rsi` | `(x: float, n: int = 2) -> float` | RSI of the up/down streak length (the streak component of Connors RSI). | stream |
| `trix` | `(x: float, n: int = 15) -> float` | TRIX: 1-row percent change of the triple EMA(n) of the price. | stream |
| `tsi` | `(x: float, long_n: int = 25, short_n: int = 13, signal: int = 13) -> (tsi: float, signal: float)` | True strength index: double-smoothed momentum ratio (-100 to 100) and its signal. | stream |
| `ultimate_oscillator` <br>*also uo* | `(high: float, low: float, close: float, p1: int = 7, p2: int = 14, p3: int = 28) -> float` | Williams ultimate oscillator: weighted blend of three buying-pressure ratios. | stream |
| `up_down_streak` <br>*also price_streak* | `(x: float) -> float` | Signed run length of consecutive up (+1, +2, ...) or down (-1, -2, ...) closes. | stream |
| `vortex` | `(high: float, low: float, close: float, n: int = 14) -> (plus: float, minus: float)` | Vortex indicator (VI+, VI-): up and down movement over the true range. | stream |
| `vortex_minus` | `(high: float, low: float, close: float, n: int = 14) -> float` | Vortex VI-: downward movement over the true range. | stream |
| `vortex_plus` | `(high: float, low: float, close: float, n: int = 14) -> float` | Vortex VI+: upward movement over the true range. | stream |
| `williams_r` <br>*also willr, williams_percent_r* | `(high: float, low: float, close: float, n: int = 14) -> float` | Williams %R: -100 (highest high - close) / (highest high - lowest low), -100 to 0. | stream |

### momentum/stochastic

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `stoch_fast` <br>*also stochf* | `(high: float, low: float, close: float, k: int = 14, d: int = 3) -> (k: float, d: float)` | Fast stochastic: (%K over k rows, %D = SMA(%K, d)). | stream |
| `stoch_k` | `(high: float, low: float, close: float, n: int = 14) -> float` | Raw stochastic %K: position of the close in the n-row high-low range (0 to 100). | stream |
| `stoch_slow_d` | `(high: float, low: float, close: float, k: int = 14, smooth: int = 3, d: int = 3) -> float` | Slow stochastic %D (signal line) as a single value. | stream |
| `stoch_slow_k` | `(high: float, low: float, close: float, k: int = 14, smooth: int = 3, d: int = 3) -> float` | Slow stochastic %K as a single value. | stream |
| `stochastic` <br>*also stoch, slow_stochastic* | `(high: float, low: float, close: float, k: int = 14, smooth: int = 3, d: int = 3) -> (k: float, d: float)` | Slow stochastic: (%K = SMA(raw %K, smooth), %D = SMA(%K, d)). | stream |

### momentum/trend_age

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `aroon` | `(high: float, low: float, n: int = 25) -> (up: float, down: float)` | Aroon up/down: how recently the n-row high and low occurred (0 to 100). | stream |
| `aroon_down` | `(low: float, n: int = 25) -> float` | Aroon down: 100 (n - rows since the n-row low) / n. | stream |
| `aroon_oscillator` | `(high: float, low: float, n: int = 25) -> float` | Aroon oscillator: aroon up - aroon down (-100 to 100). | stream |
| `aroon_up` | `(high: float, n: int = 25) -> float` | Aroon up: 100 (n - rows since the n-row high) / n. | stream |

### momentum/trend_strength

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `choppiness_index` <br>*also chop* | `(high: float, low: float, close: float, n: int = 14) -> float` | Choppiness index (0 to 100): high means a sideways market, low a trend. | stream |

## numbertheory

### numbertheory/approximation

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `continued_fraction` | `(x: float, terms: int = 10) -> ints` | Continued fraction expansion [a0; a1, a2, ...] of x. | series |
| `rational_approx` | `(x: float, max_den: int) -> (num: int, den: int)` | Best fraction p/q for x with q at most max_den. | pure |

### numbertheory/digits

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `collatz_peak` | `(n: int) -> int` | Highest value reached by the 3n+1 sequence starting at n. | pure |
| `collatz_steps` | `(n: int) -> int` | Steps for the 3n+1 (Collatz) sequence starting at n to reach 1. | pure |
| `digit_count` | `(n: int, base: int = 10) -> int` | Number of digits of n in the given base (sign ignored). | pure |
| `digit_sum` | `(n: int, base: int = 10) -> int` | Sum of the digits of n in the given base (sign ignored). | pure |
| `digital_root` | `(n: int) -> int` | Repeatedly adding the digits of n until one digit remains. | pure |
| `from_base` <br>*also base_to_int* | `(text: text, base: int) -> int` | Reads digits in a base (2 to 36, letters not case-sensitive) into a number. | pure |
| `from_roman` | `(text: text) -> int` | Value of a Roman numeral (upper case, canonical form). | pure |
| `is_happy` | `(n: int) -> bool` | True if repeatedly summing the squares of the digits reaches 1. | pure |
| `is_harshad` <br>*also is_niven* | `(n: int) -> bool` | True if n is divisible by the sum of its digits (Niven number). | pure |
| `is_narcissistic` <br>*also is_armstrong* | `(n: int) -> bool` | True if n equals the sum of its digits each raised to the number of digits. | pure |
| `is_palindrome` | `(n: int, base: int = 10) -> bool` | True if the digits of n read the same forwards and backwards. | pure |
| `reverse_digits` | `(n: int) -> int` | Writes the decimal digits of n backwards, keeping the sign. | pure |
| `to_base` <br>*also int_to_base* | `(n: int, base: int) -> text` | Writes n in another base (2 to 36) using digits 0-9 and a-z. | pure |
| `to_roman` | `(n: int) -> text` | Roman numeral for 1 to 3999. | pure |

### numbertheory/divisors

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `aliquot_sum` | `(n: int) -> int` | Sum of the proper divisors of n (divisors less than n). | pure |
| `carmichael_lambda` | `(n: int) -> int` | Carmichael function: smallest m with a^m = 1 (mod n) for every a coprime to n. | pure |
| `divisor_count` <br>*also tau* | `(n: int) -> int` | Number of positive divisors of n, tau(n). | pure |
| `divisor_sigma` | `(n: int, k: int) -> int` | Sum of the k-th powers of the divisors of n, sigma_k(n). | pure |
| `divisor_sum` <br>*also sigma* | `(n: int) -> int` | Sum of the positive divisors of n, sigma(n). | pure |
| `divisors` <br>*also factors* | `(n: int) -> ints` | All positive divisors of n, ascending. | series |
| `euler_phi` <br>*also totient* | `(n: int) -> int` | Euler's totient: how many of 1..n are coprime to n. | pure |
| `is_abundant` | `(n: int) -> bool` | True if the proper divisors of n sum to more than n. | pure |
| `is_amicable` | `(n: int) -> bool` | True if n is part of an amicable pair (like 220 and 284). | pure |
| `is_deficient` | `(n: int) -> bool` | True if the proper divisors of n sum to less than n. | pure |
| `is_perfect` | `(n: int) -> bool` | True if n equals the sum of its proper divisors. | pure |
| `mobius` <br>*also moebius* | `(n: int) -> int` | Moebius function: 0 if n has a square factor, else (-1)^(number of primes). | pure |

### numbertheory/figurate

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `heptagonal` | `(n: int) -> int` | Heptagonal number n(5n-3)/2: 1, 7, 18, 34, ... | pure |
| `hexagonal` | `(n: int) -> int` | Hexagonal number n(2n-1): 1, 6, 15, 28, ... | pure |
| `is_hexagonal` | `(x: int) -> bool` | True if x is a hexagonal number. | pure |
| `is_pentagonal` | `(x: int) -> bool` | True if x is a (positive-index) pentagonal number. | pure |
| `is_polygonal` | `(x: int, sides: int) -> bool` | True if x is an s-gonal number for some n >= 1. | pure |
| `is_pronic` | `(x: int) -> bool` | True if x = n(n+1) for some n >= 0. | pure |
| `is_triangular` | `(x: int) -> bool` | True if x is a triangular number. | pure |
| `octagonal` | `(n: int) -> int` | Octagonal number n(3n-2): 1, 8, 21, 40, ... | pure |
| `pentagonal` | `(n: int) -> int` | Pentagonal number n(3n-1)/2: 1, 5, 12, 22, ... | pure |
| `polygonal_number` | `(n: int, sides: int) -> int` | The n-th s-gonal number: ((s-2) n^2 - (s-4) n) / 2. | pure |
| `pronic` <br>*also oblong* | `(n: int) -> int` | Pronic (oblong) number n(n+1): 2, 6, 12, 20, ... | pure |
| `square_pyramidal` | `(n: int) -> int` | Square pyramidal number n(n+1)(2n+1)/6: 1, 5, 14, 30, ... | pure |
| `tetrahedral` | `(n: int) -> int` | Tetrahedral number n(n+1)(n+2)/6: 1, 4, 10, 20, ... | pure |
| `triangular` <br>*also triangle_number* | `(n: int) -> int` | Triangular number n(n+1)/2: 1, 3, 6, 10, 15, ... | pure |

### numbertheory/gcd

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `extended_gcd` | `(a: int, b: int) -> (g: int, x: int, y: int)` | Bezout coefficients: g = gcd(a, b) with a*x + b*y = g. | pure |
| `gcd` <br>*also hcf, gcf* | `(a: int, b: int) -> int` | Greatest common divisor of two whole numbers. | pure |
| `gcd_list` | `(xs: ints) -> int` | Greatest common divisor of a whole list of numbers. | series |
| `is_coprime` | `(a: int, b: int) -> bool` | True if a and b share no factor other than 1. | pure |
| `is_even` | `(n: int) -> bool` | True if n is even. | pure |
| `is_odd` | `(n: int) -> bool` | True if n is odd. | pure |
| `lcm` | `(a: int, b: int) -> int` | Least common multiple of two whole numbers. | pure |
| `lcm_list` | `(xs: ints) -> int` | Least common multiple of a whole list of numbers. | series |
| `lcm_range` | `(n: int) -> int` | Least common multiple of 1, 2, ..., n. | pure |

### numbertheory/modular

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `chinese_remainder` | `(r1: int, m1: int, r2: int, m2: int) -> int` | Smallest x >= 0 with x = r1 (mod m1) and x = r2 (mod m2). | pure |
| `crt` | `(residues: ints, moduli: ints) -> int` | Chinese remainder theorem for a whole system of congruences. | series |
| `is_quadratic_residue` | `(a: int, n: int) -> bool` | True if x^2 = a (mod n) has a solution. | pure |
| `jacobi` | `(a: int, n: int) -> int` | Jacobi symbol (a/n) for odd positive n: -1, 0 or 1. | pure |
| `legendre` | `(a: int, p: int) -> int` | Legendre symbol (a/p) for an odd prime p: 1 if a is a square mod p, -1 if not, 0 if p divides a. | pure |
| `mod_inverse` | `(a: int, m: int) -> int` | Multiplicative inverse of a modulo m. | pure |
| `mod_pow` <br>*also powmod* | `(base: int, exp: int, mod: int) -> int` | base^exp mod m, computed by repeated squaring. | pure |
| `mod_sqrt` | `(a: int, p: int) -> int` | A square root of a modulo the prime p (Tonelli-Shanks), the smaller one. | pure |
| `multiplicative_order` | `(a: int, n: int) -> int` | Smallest k >= 1 with a^k = 1 (mod n). | pure |
| `primitive_root` | `(n: int) -> int` | Smallest primitive root modulo n, if one exists. | pure |

### numbertheory/powers

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `icbrt` | `(n: int) -> int` | Integer cube root, rounded toward zero. | pure |
| `is_cube` | `(n: int) -> bool` | True if n is a perfect cube (negatives allowed). | pure |
| `is_perfect_power` | `(n: int) -> bool` | True if n = a^k for integers a >= 2 and k >= 2. | pure |
| `is_power_of` | `(n: int, base: int) -> bool` | True if n is a power of base (including base^0 = 1). | pure |
| `is_square` | `(n: int) -> bool` | True if n is a perfect square. | pure |
| `is_sum_of_three_squares` | `(n: int) -> bool` | True if n is a sum of three squares (Legendre's three-square theorem). | pure |
| `is_sum_of_two_squares` | `(n: int) -> bool` | True if n = a^2 + b^2 for some integers a, b (Fermat). | pure |
| `isqrt` | `(n: int) -> int` | Integer square root: the largest r with r*r <= n. | pure |
| `perfect_power_decompose` | `(n: int) -> (base: int, exponent: int)` | Writes n as base^exponent with the largest possible exponent. | pure |
| `sum_of_two_squares` | `(n: int) -> (a: int, b: int)` | Finds a <= b with a^2 + b^2 = n. | pure |

### numbertheory/primes

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `carmichael_number_test` <br>*also is_carmichael_number* | `(n: int) -> bool` | True if n is a Carmichael number (Korselt's criterion). | pure |
| `distinct_prime_factor_count` | `(n: int) -> int` | Number of different primes dividing n (small omega). | pure |
| `distinct_prime_factors` | `(n: int) -> ints` | The different primes dividing n, sorted, without repeats. | series |
| `is_prime` <br>*also is_prime_number* | `(n: int) -> bool` | True if n is a prime number. | pure |
| `is_prime_power` | `(n: int) -> bool` | True if n = p^k for a prime p and k >= 1. | pure |
| `is_safe_prime` | `(p: int) -> bool` | True if p and (p - 1) / 2 are both prime. | pure |
| `is_semiprime` | `(n: int) -> bool` | True if n is a product of exactly two primes (equal allowed). | pure |
| `is_smooth` | `(n: int, bound: int) -> bool` | True if every prime factor of n is at most bound. | pure |
| `is_sophie_germain` | `(p: int) -> bool` | True if p and 2p + 1 are both prime. | pure |
| `is_squarefree` | `(n: int) -> bool` | True if no square greater than 1 divides n. | pure |
| `is_twin_prime` | `(n: int) -> bool` | True if n is prime and n - 2 or n + 2 is also prime. | pure |
| `largest_prime_factor` <br>*also greatest_prime_factor* | `(n: int) -> int` | Largest prime dividing n. | pure |
| `next_prime` | `(n: int) -> int` | Smallest prime strictly greater than n. | pure |
| `nth_prime` | `(n: int) -> int` | The n-th prime number (1-based): nth_prime(1) is 2. | pure |
| `prev_prime` | `(n: int) -> int` | Largest prime strictly less than n. | pure |
| `prime_factor_count` | `(n: int) -> int` | Number of prime factors of n counted with multiplicity (big omega). | pure |
| `prime_factors` <br>*also factorize* | `(n: int) -> ints` | Prime factorisation as a sorted list, repeats included. | series |
| `prime_pi` <br>*also prime_count* | `(n: int) -> int` | Number of primes less than or equal to n, pi(n). | pure |
| `primes_between` | `(lo: int, hi: int) -> ints` | All primes p with lo <= p <= hi. | series |
| `primes_up_to` | `(n: int) -> ints` | All primes up to and including n, as a list. | series |
| `primorial` | `(n: int) -> int` | Product of all primes up to n. | pure |
| `radical` | `(n: int) -> int` | Product of the distinct primes dividing n. | pure |
| `smallest_prime_factor` <br>*also least_prime_factor* | `(n: int) -> int` | Smallest prime dividing n. | pure |

### numbertheory/sequences

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bernoulli_number` | `(n: int) -> float` | Bernoulli number B(n) (with B(1) = -1/2). | pure |
| `fibonacci` <br>*also fib* | `(n: int) -> int` | The n-th Fibonacci number, F(0) = 0, F(1) = 1. | pure |
| `fibonacci_f` | `(n: int) -> float` | The n-th Fibonacci number as a float, valid up to F(1476). | pure |
| `jacobsthal` | `(n: int) -> int` | Jacobsthal number: J(n) = J(n-1) + 2 J(n-2), i.e. (2^n - (-1)^n) / 3. | pure |
| `lucas` | `(n: int) -> int` | The n-th Lucas number, L(0) = 2, L(1) = 1. | pure |
| `padovan` | `(n: int) -> int` | Padovan number: P(n) = P(n-2) + P(n-3), starting 1, 1, 1. | pure |
| `partition_count` | `(n: int) -> int` | Number of ways to write n as a sum of positive integers, ignoring order, p(n). | pure |
| `partitions_distinct` | `(n: int) -> int` | Number of partitions of n into distinct parts. | pure |
| `pell` | `(n: int) -> int` | Pell number: P(0) = 0, P(1) = 1, P(n) = 2 P(n-1) + P(n-2). | pure |
| `tribonacci` | `(n: int) -> int` | Tribonacci number: each term is the sum of the previous three (0, 0, 1, 1, 2, 4, 7, 13, ...). | pure |

## numerical

### numerical/acceleration

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `aitken_delta2` | `(seq: series) -> series` | Aitken's delta-squared acceleration of a convergent sequence. | series |
| `aitken_limit` | `(seq: series) -> float` | Estimate the limit of a sequence by repeated Aitken acceleration. | series |
| `alternating_series_estimate` | `(terms: series) -> (value: float, error: float)` | Sum of an alternating series with a rigorous error bound. | series |
| `convergence_order_estimate` | `(seq: series) -> float` | Observed order of convergence of an iteration from its last four iterates. | series |
| `convergence_ratio` | `(seq: series) -> float` | Ratio of the last two step sizes of an iteration (error constant of linear convergence). | series |
| `euler_transform_sum` | `(terms: series) -> float` | Sum of the alternating series a0 - a1 + a2 - ... with the Euler transform. | series |
| `levin_u_sum` | `(terms: series, beta: float) -> float` | Sum of a series by the Levin u-transform (signed terms). | series |
| `limit_estimate` | `(seq: series) -> (limit: float, error: float)` | Estimated limit of a sequence and an error estimate, by the epsilon algorithm. | series |
| `richardson_limit` | `(estimates: series, ratio: float, order: float) -> float` | Richardson table over estimates computed with steps h, h/ratio, h/ratio^2, ... | series |
| `richardson_step` | `(coarse: float, fine: float, order: float, ratio: float) -> float` | One Richardson extrapolation step from two estimates computed with steps h and h / ratio. | pure |
| `shanks_transformation` | `(seq: series, order: int) -> series` | Shanks transformation e_k of a sequence (Wynn epsilon algorithm), k = order. | series |
| `wynn_epsilon` | `(seq: series) -> float` | Limit of a sequence by Wynn's epsilon algorithm. | series |

### numerical/continued_fraction

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `cf_convergents` | `(a: series) -> (num: series, den: series)` | Numerators and denominators of the convergents of a simple continued fraction. | series |
| `cf_expansion` | `(x: float, n: int) -> series` | First n coefficients of the simple continued fraction of x. | series |
| `continued_fraction_eval` | `(a: series, b: series) -> float` | Value of the generalized continued fraction b0 + a1/(b1 + a2/(b2 + ...)). | series |
| `continued_fraction_simple` | `(a: series) -> float` | Value of the simple continued fraction [a0; a1, a2, ...] = a0 + 1/(a1 + 1/(a2 + ...)). | series |
| `rational_approximation` <br>*also limit_denominator, to_fraction* | `(x: float, max_den: int) -> (num: int, den: int)` | Best rational approximation num/den of x with denominator at most max_den. | pure |

### numerical/differentiation

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `diff_backward` | `(y: series, dx: float) -> series` | Backward-difference derivative of samples spaced dx apart. | series |
| `diff_central` | `(y: series, dx: float) -> series` | Central-difference derivative of samples spaced dx apart. | series |
| `diff_five_point` | `(y: series, dx: float) -> series` | Five-point stencil derivative, fourth order accurate. | series |
| `diff_forward` | `(y: series, dx: float) -> series` | Forward-difference derivative of samples spaced dx apart. | series |
| `fd_weights` | `(order: int, x0: float, points: series) -> series` | Finite-difference weights for a derivative of given order at x0 from any points (Fornberg). | series |
| `finite_difference` | `(y: series, order: int) -> series` | Repeated forward differences of a series: the order-th difference (numpy.diff). | series |
| `fourth_derivative` | `(y: series, dx: float) -> series` | Fourth derivative of evenly spaced samples (five-point stencil). | series |
| `gradient` | `(y: series, dx: float, edge_order: int = 1) -> series` | Derivative of evenly spaced samples, like numpy.gradient. | series |
| `gradient_xy` | `(x: series, y: series, edge_order: int = 1) -> series` | Derivative of y with respect to x for unevenly spaced samples, like numpy.gradient(y, x). | series |
| `second_derivative` | `(y: series, dx: float) -> series` | Second derivative of evenly spaced samples. | series |
| `third_derivative` | `(y: series, dx: float) -> series` | Third derivative of evenly spaced samples (five-point stencil). | series |

### numerical/dynamic_programming

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `argmax_unimodal` | `(y: series) -> int` | Index of the maximum of a unimodal sample (rises then falls) by ternary search in O(log n). | series |
| `argmin_unimodal` | `(y: series) -> int` | Index of the minimum of a unimodal sample (falls then rises) by ternary search in O(log n). | series |
| `assignment_hungarian` <br>*also linear_sum_assignment* | `(cost: matrix, maximize: bool) -> (assignment: ints, total: float)` | Optimal one-to-one assignment of rows to columns (Hungarian algorithm). | series |
| `bin_packing_first_fit` | `(sizes: series, capacity: float) -> int` | Number of bins used when items are placed first-fit in the given order. | series |
| `bin_packing_first_fit_decreasing` | `(sizes: series, capacity: float) -> int` | Number of bins used when items are sorted largest first and placed first-fit. | series |
| `bisect_sampled_monotone` | `(y: series, target: float) -> float` | Fractional index at which a monotone sample crosses target (linear interpolation). | series |
| `coin_change_min` | `(coins: ints, amount: int) -> int` | Fewest coins that add up to an amount, or -1 when impossible. | series |
| `coin_change_ways` | `(coins: ints, amount: int) -> int` | Number of different combinations of coins (order ignored) that add up to an amount. | series |
| `fractional_knapsack` | `(values: series, weights: series, capacity: float) -> float` | Fractional knapsack: best value when items may be split (greedy by value per weight). | series |
| `knapsack_01` | `(values: series, weights: ints, capacity: int) -> (best: float, items: ints)` | 0/1 knapsack: most valuable subset of items that fits in the capacity. | series |
| `longest_increasing_subsequence_length` <br>*also lis_length* | `(xs: series) -> int` | Length of the longest strictly increasing subsequence (patience sorting, O(n log n)). | series |
| `matrix_chain_order` | `(dims: series) -> float` | Fewest scalar multiplications to multiply a chain of matrices with dimensions dims[i] x dims[i+1]. | series |
| `max_subarray` <br>*also kadane* | `(xs: series) -> (best: float, first: int, last: int)` | Contiguous block with the largest sum (Kadane's algorithm): sum and first and last index. | series |
| `min_path_sum_grid` | `(grid: matrix) -> float` | Cheapest path from top-left to bottom-right of a grid, moving only right or down. | series |
| `parabola_vertex` | `(x1: float, y1: float, x2: float, y2: float, x3: float, y3: float) -> (x: float, y: float)` | Vertex (turning point) of the parabola through three points. | pure |
| `parabolic_minimum` | `(x: series, y: series) -> (x: float, y: float)` | Minimum of sampled data, refined by a parabola through the lowest sample and its neighbours. | series |
| `partition_equal_subsets` | `(values: ints) -> bool` | True when the values can be split into two groups with equal sums. | series |
| `rod_cutting` | `(prices: series, n: int) -> float` | Best revenue from cutting a rod of length n when prices[i] is the price of a piece of length i + 1. | series |
| `subset_sum` | `(values: ints, target: int) -> bool` | True when some subset of the values adds up to the target. | series |
| `unbounded_knapsack` | `(values: series, weights: ints, capacity: int) -> float` | Unbounded knapsack: best value when every item may be used any number of times. | series |

### numerical/error

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `absolute_error` <br>*also abs_error* | `(approx: float, exact: float) -> float` | Absolute error \|approx - exact\|. | pure |
| `fixed_point_error_bound` | `(lipschitz: float, first_step: float, n: int) -> float` | A priori error bound of a fixed-point iteration after n steps. | pure |
| `fixed_point_iterations_needed` | `(lipschitz: float, first_step: float, tol: float) -> int` | Fewest fixed-point iterations that guarantee error <= tol. | pure |
| `relative_error` <br>*also rel_error* | `(approx: float, exact: float) -> float` | Relative error \|approx - exact\| / \|exact\|. | pure |
| `significant_digits_agree` | `(a: float, b: float) -> float` | Number of leading decimal digits on which a and b agree. | pure |
| `ulp_distance` <br>*also ulps_between* | `(a: float, b: float) -> int` | Number of representable doubles between a and b. | pure |
| `ulp_spacing` | `(x: float) -> float` | Gap between \|x\| and the next larger double (the size of one ulp). | pure |

### numerical/graph

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `dijkstra_dense` | `(w: matrix, source: int) -> series` | Shortest distances from one node to all others (Dijkstra, non-negative weights). | series |
| `floyd_warshall` | `(w: matrix) -> matrix` | All-pairs shortest path lengths in a weighted directed graph (Floyd-Warshall). | series |
| `max_flow_dense` | `(capacity: matrix, source: int, sink: int) -> float` | Maximum flow from source to sink through a network of capacities (Edmonds-Karp). | series |
| `minimum_spanning_tree_weight` | `(w: matrix) -> float` | Total weight of a minimum spanning tree of an undirected weighted graph (Prim). | series |
| `tsp_held_karp` | `(dist: matrix) -> (tour: ints, length: float)` | Exactly optimal travelling salesman tour (Held-Karp dynamic programming, up to 16 cities). | series |
| `tsp_nearest_neighbor` | `(dist: matrix, start: int) -> (tour: ints, length: float)` | Travelling salesman tour by the nearest-neighbour heuristic. | series |
| `tsp_two_opt` | `(dist: matrix, start: int) -> (tour: ints, length: float)` | Travelling salesman tour improved by 2-opt local search from the nearest-neighbour tour. | series |

### numerical/integration

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `arc_length` | `(x: series, y: series) -> float` | Length of the polyline through the points (x[i], y[i]). | series |
| `area_between_curves` | `(x: series, y1: series, y2: series) -> float` | Area enclosed between two piecewise-linear curves sampled at the same x. | series |
| `average_value_xy` | `(x: series, y: series) -> float` | Mean value of y over the x range: trapezoid integral divided by the width. | series |
| `cumulative_simpson` | `(y: series, dx: float) -> series` | Running integral with quadratic (Simpson) pieces, starting at 0, like scipy cumulative_simpson. | series |
| `cumulative_trapezoid` <br>*also cumtrapz* | `(y: series, dx: float) -> series` | Running integral of evenly spaced samples (trapezoid rule), starting at 0. | series |
| `cumulative_trapezoid_xy` <br>*also cumtrapz_xy* | `(x: series, y: series) -> series` | Running integral over unevenly spaced points (trapezoid rule), starting at 0. | series |
| `integrate_boole` <br>*also boole* | `(y: series, dx: float) -> float` | Area by the composite Boole rule (needs 4k + 1 samples). | series |
| `integrate_left_riemann` <br>*also left_riemann* | `(y: series, dx: float) -> float` | Left Riemann sum: dx times the sum of all samples except the last. | series |
| `integrate_midpoint_cells` <br>*also midpoint_rule_cells* | `(y: series, dx: float) -> float` | Midpoint rule: dx times the sum of values taken at the centres of cells of width dx. | series |
| `integrate_right_riemann` <br>*also right_riemann* | `(y: series, dx: float) -> float` | Right Riemann sum: dx times the sum of all samples except the first. | series |
| `integrate_romberg` <br>*also romb* | `(y: series, dx: float) -> float` | Romberg integration of 2^k + 1 evenly spaced samples, like scipy.integrate.romb. | series |
| `integrate_simpson` <br>*also simpson* | `(y: series, dx: float) -> float` | Area under evenly spaced samples by Simpson's rule, like scipy.integrate.simpson. | series |
| `integrate_simpson_38` <br>*also simpson_38* | `(y: series, dx: float) -> float` | Area by the composite Simpson 3/8 rule (needs 3k + 1 samples). | series |
| `integrate_simpson_xy` <br>*also simpson_xy* | `(x: series, y: series) -> float` | Area under unevenly spaced points by Simpson's rule, like scipy.integrate.simpson(y, x=x). | series |
| `integrate_trapezoid` <br>*also trapezoid, trapz* | `(y: series, dx: float) -> float` | Area under evenly spaced samples by the trapezoid rule. | series |
| `integrate_trapezoid_xy` <br>*also trapezoid_xy, trapz_xy* | `(x: series, y: series) -> float` | Area under a curve given by unevenly spaced points, trapezoid rule. | series |
| `midpoint_error_bound` | `(max_d2: float, a: float, b: float, n: int) -> float` | Error bound of the composite midpoint rule: (b - a)^3 max\|f''\| / (24 n^2). | pure |
| `simpson_error_bound` | `(max_d4: float, a: float, b: float, n: int) -> float` | Error bound of the composite Simpson rule: (b - a)^5 max\|f''''\| / (180 n^4). | pure |
| `trapezoid_error_bound` | `(max_d2: float, a: float, b: float, n: int) -> float` | Error bound of the composite trapezoid rule: (b - a)^3 max\|f''\| / (12 n^2). | pure |

### numerical/line_search

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `armijo_condition` | `(f0: float, f_new: float, slope: float, step: float, c1: float) -> bool` | Armijo (sufficient decrease) condition: f_new <= f0 + c1 * step * slope. | pure |
| `backtracking_line_search` | `(name: text, x: series, d: series, alpha0: float, c1: float, rho: float) -> float` | Armijo backtracking step length along direction d for a benchmark function. | series |
| `curvature_condition` | `(slope0: float, slope_new: float, c2: float) -> bool` | Curvature condition: slope_new >= c2 * slope0. | pure |
| `goldstein_condition` | `(f0: float, f_new: float, slope: float, step: float, c: float) -> bool` | Goldstein conditions: f0 + (1 - c) step slope <= f_new <= f0 + c step slope. | pure |
| `strong_wolfe_conditions` | `(f0: float, f_new: float, slope0: float, slope_new: float, step: float, c1: float, c2: float) -> bool` | Strong Wolfe conditions: Armijo decrease and \|slope_new\| <= c2 * \|slope0\|. | pure |

### numerical/linear_programming

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `linprog_simplex` | `(c: series, a: matrix, b: series, maximize: bool) -> (x: series, objective: float, status: int)` | Linear program: optimize c.x subject to A x <= b and x >= 0 (dense two-phase simplex). | series |
| `linprog_standard_form` | `(c: series, a_eq: matrix, b_eq: series, maximize: bool) -> (x: series, objective: float, status: int)` | Linear program in standard form: optimize c.x subject to A x = b and x >= 0. | series |

### numerical/minimize

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `minimize_adam` | `(name: text, x0: series, learning_rate: float, max_iter: int) -> (x: series, fx: float, iterations: int)` | Minimize a benchmark function with the Adam optimizer. | series |
| `minimize_anneal` | `(name: text, lo: series, hi: series, seed: int, max_iter: int) -> (x: series, fx: float, iterations: int)` | Minimize a benchmark function by simulated annealing inside a box. | series |
| `minimize_bfgs` | `(name: text, x0: series, tol: float, max_iter: int) -> (x: series, fx: float, iterations: int)` | Minimize a benchmark function with the BFGS quasi-Newton method. | series |
| `minimize_cg` | `(name: text, x0: series, tol: float, max_iter: int) -> (x: series, fx: float, iterations: int)` | Minimize a benchmark function with nonlinear conjugate gradients (Polak-Ribiere+). | series |
| `minimize_de` | `(name: text, lo: series, hi: series, seed: int, max_iter: int) -> (x: series, fx: float, iterations: int)` | Minimize a benchmark function by differential evolution inside a box. | series |
| `minimize_gradient_descent` | `(name: text, x0: series, tol: float, max_iter: int) -> (x: series, fx: float, iterations: int)` | Minimize a benchmark function by gradient descent with a line search. | series |
| `minimize_grid` | `(name: text, lo: series, hi: series, points: int) -> (x: series, fx: float, iterations: int)` | Minimize a benchmark function by exhaustive grid search inside a box. | series |
| `minimize_lbfgs` | `(name: text, x0: series, tol: float, max_iter: int) -> (x: series, fx: float, iterations: int)` | Minimize a benchmark function with limited-memory BFGS (10 stored pairs). | series |
| `minimize_nelder_mead` | `(name: text, x0: series, tol: float, max_iter: int) -> (x: series, fx: float, iterations: int)` | Minimize a benchmark function with the Nelder-Mead simplex method (no gradient). | series |
| `minimize_newton` | `(name: text, x0: series, tol: float, max_iter: int) -> (x: series, fx: float, iterations: int)` | Minimize a benchmark function with Newton's method (finite-difference Hessian). | series |
| `minimize_powell` | `(name: text, x0: series, tol: float, max_iter: int) -> (x: series, fx: float, iterations: int)` | Minimize a benchmark function with Powell's conjugate direction method (no gradient). | series |
| `minimize_pso` | `(name: text, lo: series, hi: series, seed: int, max_iter: int) -> (x: series, fx: float, iterations: int)` | Minimize a benchmark function by particle swarm optimization inside a box. | series |

### numerical/ode_closed_form

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `damped_oscillator_value` | `(x0: float, v0: float, omega: float, zeta: float, t: float) -> float` | Position of a damped harmonic oscillator x'' + 2 zeta omega x' + omega^2 x = 0 at time t. | pure |
| `decay_rate_from_half_life` | `(half_life: float) -> float` | Decay rate ln(2) / half_life. | pure |
| `exp_decay_value` | `(n0: float, rate: float, t: float) -> float` | Exponential decay n0 * exp(-rate * t). | pure |
| `exp_growth_curve` | `(n0: float, rate: float, t_end: float, steps: int) -> series` | Exponential growth sampled at steps + 1 equally spaced times from 0 to t_end. | series |
| `exp_growth_value` | `(n0: float, rate: float, t: float) -> float` | Exponential growth n0 * exp(rate * t). | pure |
| `half_life_from_decay_rate` | `(rate: float) -> float` | Half-life ln(2) / rate. | pure |
| `logistic_growth_curve` | `(n0: float, rate: float, capacity: float, t_end: float, steps: int) -> series` | Logistic growth sampled at steps + 1 equally spaced times from 0 to t_end. | series |
| `logistic_growth_value` | `(n0: float, rate: float, capacity: float, t: float) -> float` | Logistic growth: capacity / (1 + (capacity - n0) / n0 * exp(-rate * t)). | pure |
| `newton_cooling_curve` | `(temp0: float, ambient: float, k: float, t_end: float, steps: int) -> series` | Newton cooling sampled at steps + 1 equally spaced times from 0 to t_end. | series |
| `newton_cooling_value` | `(temp0: float, ambient: float, k: float, t: float) -> float` | Newton's law of cooling: ambient + (temp0 - ambient) * exp(-k * t). | pure |
| `pendulum_period` | `(length: float, g: float, theta0: float) -> float` | Exact period of a pendulum with amplitude theta0 (radians), via the arithmetic-geometric mean. | pure |

### numerical/ode_linear

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `ode_linear_euler` | `(a: matrix, y0: series, t_end: float, steps: int) -> matrix` | Solve y' = A y by the explicit Euler method on a fixed grid. | series |
| `ode_linear_exact` | `(a: matrix, y0: series, t_end: float, steps: int) -> matrix` | Solve y' = A y exactly on a grid with the matrix exponential: y(t) = exp(A t) y0. | series |
| `ode_linear_heun` | `(a: matrix, y0: series, t_end: float, steps: int) -> matrix` | Solve y' = A y by Heun's method (explicit trapezoid, order 2) on a fixed grid. | series |
| `ode_linear_rk4` | `(a: matrix, y0: series, t_end: float, steps: int) -> matrix` | Solve y' = A y by the classical Runge-Kutta method (order 4) on a fixed grid. | series |
| `ode_linear_solution` | `(a: matrix, y0: series, t: float) -> series` | State y(t) = exp(A t) y0 of the linear system y' = A y at one time. | series |

### numerical/ode_response

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `first_order_response` | `(y0: float, k: float, u: series, dt: float) -> series` | Exact response of y' = -k y + u(t) to an input held constant over each interval of length dt. | series |
| `second_order_response` | `(x0: float, v0: float, omega: float, zeta: float, u: series, dt: float) -> series` | Exact response of a second order system (omega, zeta) to a piecewise-constant input u. | series |
| `verlet_positions` | `(x0: float, v0: float, accel: series, dt: float) -> series` | Positions from sampled accelerations by velocity-Verlet integration. | series |
| `verlet_velocities` | `(x0: float, v0: float, accel: series, dt: float) -> series` | Velocities from sampled accelerations by velocity-Verlet integration. | series |

### numerical/ode_stability

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `ode_linear_local_error` | `(a: matrix, y: series, h: float, method: text) -> float` | Size of one step of a Runge-Kutta method for y' = A y compared with the exact step. | series |
| `ode_max_stable_step` | `(lam: float, method: text) -> float` | Largest step h for which a one-step method is stable on y' = lam y with real lam < 0. | pure |
| `ode_stability_modulus` | `(re: float, im: float, method: text) -> float` | Size \|R(z)\| of the stability function of a one-step ODE method at z = re + i im. | pure |
| `stiffness_ratio` | `(a: matrix) -> float` | Stiffness ratio max\|Re(lambda)\| / min\|Re(lambda)\| of the eigenvalues of A. | series |

### numerical/ode_systems

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `brusselator_system` | `(x0: float, y0: float, a: float, b: float, t_end: float, steps: int) -> matrix` | Brusselator chemical oscillator: x' = a + x^2 y - (b + 1) x, y' = b x - x^2 y. | series |
| `driven_oscillator` | `(x0: float, v0: float, omega: float, zeta: float, amplitude: float, drive_freq: float, t_end: float, steps: int) -> matrix` | Damped oscillator with a cosine driving force: x'' + 2 zeta omega x' + omega^2 x = A cos(w t). | series |
| `duffing_oscillator` | `(x0: float, v0: float, delta: float, alpha: float, beta: float, amplitude: float, drive_freq: float, t_end: float, steps: int) -> matrix` | Driven Duffing oscillator x'' = -delta x' - alpha x - beta x^3 + A cos(w t). | series |
| `harmonic_oscillator` | `(x0: float, v0: float, omega: float, zeta: float, t_end: float, steps: int) -> matrix` | Damped harmonic oscillator x'' + 2 zeta omega x' + omega^2 x = 0, as a table of (t, x, v). | series |
| `kepler_orbit` | `(eccentricity: float, t_end: float, steps: int) -> matrix` | Normalized two-body orbit (GM = 1, semi-major axis 1) starting at the nearest point (periapsis). | series |
| `lorenz_system` | `(x0: float, y0: float, z0: float, sigma: float, rho: float, beta: float, t_end: float, steps: int) -> matrix` | Lorenz chaotic system: x' = sigma (y - x), y' = x (rho - z) - y, z' = x y - beta z. | series |
| `lotka_volterra` | `(prey0: float, predator0: float, alpha: float, beta: float, delta: float, gamma: float, t_end: float, steps: int) -> matrix` | Lotka-Volterra predator-prey model: prey' = alpha x - beta x y, predator' = delta x y - gamma y. | series |
| `michaelis_menten_kinetics` | `(s0: float, p0: float, vmax: float, km: float, t_end: float, steps: int) -> matrix` | Michaelis-Menten enzyme kinetics: substrate S falls, product P rises at vmax S / (km + S). | series |
| `nonlinear_pendulum` | `(theta0: float, omega0: float, g_over_l: float, damping: float, t_end: float, steps: int) -> matrix` | Pendulum theta'' = -(g/L) sin(theta) - damping theta', as a table of (t, theta, angular velocity). | series |
| `projectile_with_drag` | `(speed: float, angle: float, drag: float, gravity: float, t_end: float, steps: int) -> matrix` | Projectile launched from the origin with quadratic air drag: a = -drag \|v\| v - (0, g). | series |
| `rlc_series_circuit` | `(q0: float, i0: float, resistance: float, inductance: float, capacitance: float, voltage: float, t_end: float, steps: int) -> matrix` | Series RLC circuit with a constant source: L q'' + R q' + q / C = V. | series |
| `rossler_system` | `(x0: float, y0: float, z0: float, a: float, b: float, c: float, t_end: float, steps: int) -> matrix` | Rossler chaotic system: x' = -y - z, y' = x + a y, z' = b + z (x - c). | series |
| `seir_model` | `(s0: float, e0: float, i0: float, r0: float, beta: float, sigma: float, gamma: float, t_end: float, steps: int) -> matrix` | SEIR epidemic model: adds an exposed (latent) compartment with incubation rate sigma. | series |
| `sir_model` | `(s0: float, i0: float, r0: float, beta: float, gamma: float, t_end: float, steps: int) -> matrix` | SIR epidemic model: susceptible, infected, recovered (rates beta and gamma). | series |
| `van_der_pol_oscillator` | `(x0: float, v0: float, mu: float, t_end: float, steps: int) -> matrix` | Van der Pol oscillator x'' = mu (1 - x^2) x' - x with a self-sustained limit cycle. | series |

### numerical/polynomial

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `cramer_2x2` | `(a11: float, a12: float, a21: float, a22: float, b1: float, b2: float) -> series` | Solve a 2 x 2 linear system by Cramer's rule; returns [x1, x2]. | series |
| `cramer_3x3` | `(a11: float, a12: float, a13: float, a21: float, a22: float, a23: float, a31: float, a32: float, a33: float, b1: float, b2: float, b3: float) -> series` | Solve a 3 x 3 linear system by Cramer's rule; returns [x1, x2, x3]. | series |
| `cubic_discriminant` | `(a: float, b: float, c: float, d: float) -> float` | Discriminant of a x^3 + b x^2 + c x + d. | pure |
| `cubic_roots` | `(a: float, b: float, c: float, d: float) -> (re: series, im: series)` | All three roots of a x^3 + b x^2 + c x + d, as real and imaginary parts. | series |
| `quadratic_roots_complex` <br>*also quadratic_complex_roots* | `(a: float, b: float, c: float) -> (re: series, im: series)` | Both roots (real or complex) of a x^2 + b x + c, as real and imaginary parts. | series |
| `quartic_discriminant` | `(a: float, b: float, c: float, d: float, e: float) -> float` | Discriminant of a x^4 + b x^3 + c x^2 + d x + e. | pure |
| `quartic_roots` | `(a: float, b: float, c: float, d: float, e: float) -> (re: series, im: series)` | All four roots of a x^4 + b x^3 + c x^2 + d x + e, as real and imaginary parts. | series |

### numerical/quadratic

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `gradient_descent_quadratic` | `(a: matrix, b: series, x0: series, steps: int) -> series` | Steepest descent with exact line search on 0.5 x'Ax - b'x, run for a fixed number of steps. | series |
| `minimize_quadratic` | `(a: matrix, b: series) -> series` | Minimizer of the quadratic 0.5 x'Ax - b'x: the solution of A x = b (A symmetric positive definite). | series |
| `minimize_quadratic_cg` | `(a: matrix, b: series, tol: float, max_iter: int) -> (x: series, residual: float, iterations: int)` | Conjugate gradient solution of A x = b for symmetric positive definite A. | series |
| `newton_direction` | `(grad: series, hessian: matrix) -> series` | Newton step direction p = -H^-1 g. | series |
| `steepest_descent_step_quadratic` | `(a: matrix, b: series, x: series) -> (x: series, step: float)` | One exact steepest-descent step on 0.5 x'Ax - b'x; returns the new point and the step length. | series |

### numerical/quadrature

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `clenshaw_curtis_nodes` | `(n: int) -> series` | The n + 1 Chebyshev extreme points cos(k pi / n) on [-1, 1], ascending. | series |
| `clenshaw_curtis_weights` | `(n: int) -> series` | Weights of the (n + 1)-point Clenshaw-Curtis rule on [-1, 1]. | series |
| `gauss_hermite_nodes` | `(n: int) -> series` | Nodes of the n-point Gauss-Hermite rule, ascending. | series |
| `gauss_hermite_weights` | `(n: int) -> series` | Weights of the n-point Gauss-Hermite rule (they sum to sqrt(pi)). | series |
| `gauss_laguerre_nodes` | `(n: int) -> series` | Nodes of the n-point Gauss-Laguerre rule on [0, inf), ascending. | series |
| `gauss_laguerre_weights` | `(n: int) -> series` | Weights of the n-point Gauss-Laguerre rule (they sum to 1). | series |
| `gauss_legendre_nodes` | `(n: int) -> series` | Nodes of the n-point Gauss-Legendre rule on [-1, 1], ascending. | series |
| `gauss_legendre_weights` | `(n: int) -> series` | Weights of the n-point Gauss-Legendre rule on [-1, 1]. | series |
| `gauss_lobatto_nodes` | `(n: int) -> series` | Nodes of the n-point Gauss-Lobatto rule on [-1, 1], ascending (endpoints included). | series |
| `gauss_lobatto_weights` | `(n: int) -> series` | Weights of the n-point Gauss-Lobatto rule on [-1, 1]. | series |
| `newton_cotes_weights` | `(n: int) -> series` | Closed Newton-Cotes weights for n equal panels (n + 1 points), normalized to sum to n. | series |

### numerical/quasi_newton

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bfgs_update` | `(h: matrix, s: series, y: series) -> matrix` | BFGS update of an inverse Hessian approximation H from a step s and gradient change y. | series |
| `dfp_update` | `(h: matrix, s: series, y: series) -> matrix` | Davidon-Fletcher-Powell update of an inverse Hessian approximation. | series |
| `sr1_update` | `(h: matrix, s: series, y: series) -> matrix` | Symmetric rank-one update of an inverse Hessian approximation. | series |

### numerical/roots

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `kepler_solve` | `(mean_anomaly: float, ecc: float) -> float` | Eccentric anomaly E from the mean anomaly M by solving Kepler's equation E - e sin E = M. | pure |

### numerical/steps

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bisection_step_count` | `(a: float, b: float, tol: float) -> int` | Number of bisection halvings needed to shrink [a, b] to a width of at most tol. | pure |
| `halley_step` | `(x: float, fx: float, dfx: float, d2fx: float) -> float` | One Halley step (cubic convergence): x - 2 f f' / (2 f'^2 - f f''). | pure |
| `inverse_quadratic_step` | `(x0: float, x1: float, x2: float, f0: float, f1: float, f2: float) -> float` | Root estimate by inverse quadratic interpolation through three points. | pure |
| `newton_sqrt` | `(a: float, iterations: int) -> float` | Square root of a by a fixed number of Newton (Heron/Babylonian) iterations. | pure |
| `newton_step` | `(x: float, fx: float, dfx: float) -> float` | One Newton-Raphson step: x - f(x) / f'(x). | pure |
| `ridder_step` | `(a: float, b: float, fa: float, fb: float, fm: float) -> float` | One step of Ridders' method from a bracket [a, b] and the midpoint value fm. | pure |
| `secant_step` | `(x0: float, x1: float, f0: float, f1: float) -> float` | One secant step: the root of the line through (x0, f0) and (x1, f1). | pure |

### numerical/summation

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `cumsum_kahan` <br>*also cumsum_compensated* | `(xs: series) -> series` | Running sum with Neumaier compensation. | series |
| `dot_compensated` | `(a: series, b: series) -> float` | Dot product accurate as if computed in doubled precision (Dot2). | series |
| `mean_compensated` | `(xs: series) -> float` | Arithmetic mean computed with Neumaier-compensated summation. | series |
| `sum_exact` <br>*also fsum, exact_sum* | `(xs: series) -> float` | Exactly rounded sum (Shewchuk), like Python math.fsum. | series |
| `sum_kahan` <br>*also kahan_sum* | `(xs: series) -> float` | Sum with classic Kahan compensation. | series |
| `sum_klein` <br>*also klein_sum* | `(xs: series) -> float` | Sum with Klein's second-order compensation (iterated Kahan-Babuska). | series |
| `sum_neumaier` <br>*also sum_kahan_babuska, neumaier_sum* | `(xs: series) -> float` | Sum with Kahan-Babuska (Neumaier) compensation: rounding error independent of length. | series |
| `sum_pairwise` <br>*also pairwise_sum* | `(xs: series) -> float` | Sum by recursive halving: error grows only like log n. | series |

### numerical/test_functions

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `test_function_gradient` <br>*also benchmark_gradient* | `(name: text, x: series) -> series` | Gradient of a standard optimization benchmark function at x. | series |
| `test_function_optimum` <br>*also benchmark_optimum* | `(name: text, n: int) -> series` | Known global minimizer of a benchmark function in n dimensions. | series |
| `test_function_value` <br>*also benchmark_value* | `(name: text, x: series) -> float` | Value of a standard optimization benchmark function at the point x. | series |

### numerical/zero_crossing

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `first_zero_crossing` | `(x: series, y: series) -> float` | X position of the first zero crossing of the curve through (x, y), or NaN. | series |
| `sign_change_count` <br>*also count_sign_changes* | `(y: series) -> int` | Number of sign changes along the non-zero, non-NaN entries of a series. | series |
| `zero_crossing_positions` | `(y: series) -> series` | Fractional row positions (0, 1, 2, ...) where the series crosses zero. | series |
| `zero_crossings` <br>*also find_zero_crossings* | `(x: series, y: series) -> series` | X positions where the piecewise-linear curve through (x, y) crosses zero. | series |

## patterns

### patterns/candles

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `dark_cloud_cover` | `(open: float, high: float, low: float, close: float) -> float` | Dark cloud cover (-1): down bar opens above the prior high, closes below the prior body midpoint. | stream |
| `doji` | `(open: float, high: float, low: float, close: float, body_pct: float = 0.1) -> float` | Doji: body no larger than body_pct (default 10%) of the bar range. Returns 1 or 0. | pure |
| `engulfing` | `(open: float, high: float, low: float, close: float) -> float` | Engulfing pattern: the body covers the previous opposite-colour body. +1 bullish, -1 bearish. | stream |
| `evening_star` | `(open: float, high: float, low: float, close: float) -> float` | Evening star (-1): long up bar, small gapped-up body, then a down bar below the first midpoint. | stream |
| `hammer` | `(open: float, high: float, low: float, close: float) -> float` | Hammer shape: long lower shadow, almost no upper shadow. Returns +1 or 0. | pure |
| `hanging_man` | `(open: float, high: float, low: float, close: float) -> float` | Hanging man: the hammer shape read as a bearish signal. Returns -1 or 0. | pure |
| `harami` | `(open: float, high: float, low: float, close: float) -> float` | Harami: the body lies strictly inside the previous opposite-colour body. +1 bullish, -1 bearish. | stream |
| `inside_bar` | `(high: float, low: float) -> float` | Inside bar: high below the previous high and low above the previous low. Returns 1 or 0. | stream |
| `inverted_hammer` | `(open: float, high: float, low: float, close: float) -> float` | Inverted hammer shape: long upper shadow, almost no lower shadow. Returns +1 or 0. | pure |
| `lower_shadow` <br>*also lower_wick* | `(open: float, low: float, close: float) -> float` | Lower shadow (wick): min(open, close) - low. | pure |
| `marubozu` | `(open: float, high: float, low: float, close: float) -> float` | Marubozu: both shadows at most 5% of the range. +1 up bar, -1 down bar, 0 otherwise. | pure |
| `morning_star` | `(open: float, high: float, low: float, close: float) -> float` | Morning star (+1): long down bar, small gapped-down body, then an up bar above the first midpoint. | stream |
| `outside_bar` | `(high: float, low: float) -> float` | Outside bar: high above the previous high and low below the previous low. Returns 1 or 0. | stream |
| `piercing_line` | `(open: float, high: float, low: float, close: float) -> float` | Piercing line (+1): up bar opens below the prior low, closes above the prior body midpoint. | stream |
| `pin_bar` | `(open: float, high: float, low: float, close: float, tail_pct: float = 0.66) -> float` | Pin bar: a shadow of at least tail_pct (default 66%) of the range. +1 lower tail, -1 upper tail. | pure |
| `real_body` | `(open: float, close: float) -> float` | Size of the real body: \|close - open\|. | pure |
| `shooting_star` | `(open: float, high: float, low: float, close: float) -> float` | Shooting star: the inverted-hammer shape read as a bearish signal. Returns -1 or 0. | pure |
| `spinning_top` | `(open: float, high: float, low: float, close: float) -> float` | Spinning top: small body (<= 30% of range) with both shadows at least as long as the body. | pure |
| `three_black_crows` | `(open: float, high: float, low: float, close: float) -> float` | Three black crows (-1): three strong down bars, each opening inside and closing below the last. | stream |
| `three_white_soldiers` | `(open: float, high: float, low: float, close: float) -> float` | Three white soldiers (+1): three strong up bars, each opening inside and closing above the last. | stream |
| `upper_shadow` <br>*also upper_wick* | `(open: float, high: float, close: float) -> float` | Upper shadow (wick): high - max(open, close). | pure |

## performance

### performance/drawdown

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `average_drawdown` | `(equity: series) -> float` | Mean depth of the drawdown episodes (negative fraction). | series |
| `average_underwater_depth` | `(equity: series) -> float` | Mean drawdown over all bars that are below the peak (negative fraction). | series |
| `burke_ratio` | `(returns: series, rf: float = 0.0, periods: float = 252.0) -> float` | Burke ratio: excess annualized return over the root-sum-square of drawdown episode depths. | series |
| `calmar_ratio` <br>*also return_over_max_drawdown, mar_ratio* | `(returns: series, periods: float = 252.0) -> float` | Calmar ratio: annualized return divided by the absolute maximum drawdown. | series |
| `calmar_ratio_last` | `(returns: series, window: int, periods: float = 252.0) -> float` | Calmar ratio over only the last `window` valid returns. | series |
| `conditional_drawdown_at_risk` | `(equity: series, confidence: float = 0.95) -> float` | Conditional Drawdown at Risk (CDaR): mean of the worst (1 - confidence) share of drawdowns. | series |
| `drawdown_absolute` | `(equity: series) -> series` | Drawdown in currency units: equity minus running peak. | series |
| `drawdown_at_risk` | `(equity: series, confidence: float = 0.95) -> float` | Drawdown at Risk: the drawdown level exceeded only (1 - confidence) of the time. | series |
| `drawdown_count` <br>*also number_of_drawdowns* | `(equity: series) -> int` | Number of distinct drawdown episodes. | series |
| `drawdown_duration_series` | `(equity: series) -> series` | Bars since the last equity high at each position. | series |
| `drawdown_from_returns` | `(returns: series) -> series` | Underwater curve computed directly from a return series (equity starts at 1). | series |
| `drawdown_series` <br>*also underwater_curve* | `(equity: series) -> series` | Underwater curve: fractional distance of equity below its running peak. | series |
| `drawdown_summary` | `(equity: series) -> (max_dd: float, avg_dd: float, ulcer: float, under_water: float, longest: int)` | Five headline drawdown statistics in one call. | series |
| `expected_max_drawdown_zero_drift` | `(sigma: float, t: float) -> float` | Expected maximum drawdown of a driftless Brownian equity curve. | pure |
| `high_water_mark` | `(equity: series) -> series` | Running maximum of an equity curve. | series |
| `martin_ratio` <br>*also ulcer_performance_index* | `(returns: series, rf: float = 0.0, periods: float = 252.0) -> float` | Martin ratio (Ulcer Performance Index): excess annualized return divided by the Ulcer Index. | series |
| `max_drawdown` <br>*also mdd* | `(equity: series) -> float` | Maximum drawdown of an equity curve as a fraction (negative number). | series |
| `max_drawdown_duration` | `(equity: series) -> int` | Longest stretch (in bars) between an equity high and the next equal-or-higher value. | series |
| `max_drawdown_peak_index` | `(equity: series) -> int` | Position of the equity peak preceding the maximum drawdown (-1 if none). | series |
| `max_drawdown_pnl` | `(pnl: series, start_equity: float = 0.0) -> float` | Maximum drawdown in currency of a P&L stream (negative number). | series |
| `max_drawdown_recovery_index` | `(equity: series) -> int` | Position where equity regained the peak after the maximum drawdown (-1 if it never did). | series |
| `max_drawdown_returns` | `(returns: series) -> float` | Maximum drawdown computed from a return series (negative fraction). | series |
| `max_drawdown_trough_index` | `(equity: series) -> int` | Position of the lowest point of the maximum drawdown (-1 if none). | series |
| `max_drawdown_value` | `(equity: series) -> float` | Maximum drawdown in currency units (negative number). | series |
| `pain_index` | `(equity: series) -> float` | Pain Index: mean absolute drawdown over all bars (positive fraction). | series |
| `pain_index_returns` | `(returns: series) -> float` | Pain Index computed from a return series. | series |
| `pain_ratio` | `(returns: series, rf: float = 0.0, periods: float = 252.0) -> float` | Pain ratio: excess annualized return divided by the Pain Index. | series |
| `recovery_factor` | `(pnl: series) -> float` | Recovery factor: net profit divided by the maximum drawdown (both in currency). | series |
| `recovery_factor_returns` | `(returns: series) -> float` | Recovery factor from returns: total return over absolute maximum drawdown. | series |
| `recovery_gain_required` | `(drawdown: float) -> float` | Gain needed to get back to the peak after a given drawdown. | pure |
| `sterling_ratio` | `(returns: series, rf: float = 0.0, periods: float = 252.0, n: int = 3, add_on: float = 0.1) -> float` | Sterling ratio: excess return over the mean of the n worst drawdowns plus an add-on. | series |
| `time_under_water` | `(equity: series) -> float` | Fraction of bars spent below the previous equity peak. | series |
| `top_drawdowns` | `(equity: series, n: int = 5) -> matrix` | The n deepest drawdown episodes with their peak, trough and recovery positions. | series |
| `ulcer_index` | `(equity: series) -> float` | Ulcer Index: root-mean-square drawdown (Martin, 1987). | series |
| `ulcer_index_returns` | `(returns: series) -> float` | Ulcer Index computed from a return series. | series |

### performance/ratios

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `adjusted_sharpe_ratio` | `(returns: series, rf: float = 0.0, periods: float = 252.0) -> float` | Pezier-White adjusted Sharpe ratio: Sharpe corrected for skewness and excess kurtosis. | series |
| `appraisal_ratio` <br>*also treynor_black_ratio* | `(returns: series, benchmark: series, rf: float = 0.0, periods: float = 252.0) -> float` | Appraisal (Treynor-Black) ratio: annualized alpha over annualized residual volatility. | series |
| `common_sense_ratio` | `(returns: series) -> float` | Common sense ratio: profit factor multiplied by the 95/5 tail ratio. | series |
| `deflated_sharpe_ratio` | `(returns: series, n_trials: float, sharpe_variance: float) -> float` | Deflated Sharpe Ratio of a return series after n_trials strategy trials. | series |
| `deflated_sharpe_ratio_stats` | `(sharpe: float, n: float, skew: float, kurt: float, n_trials: float, sharpe_variance: float) -> float` | Deflated Sharpe Ratio from summary statistics: PSR against the best-of-N selection hurdle. | pure |
| `expectancy` <br>*also average_trade, expected_value_per_trade* | `(pnl: series) -> float` | Expectancy: average profit per trade (or per bar) in currency. | series |
| `expectancy_from_rates` | `(win_rate: float, avg_win_amount: float, avg_loss_amount: float) -> float` | Expectancy from a win rate and average win and loss sizes. | pure |
| `expectancy_ratio` | `(pnl: series) -> float` | Expectancy expressed in units of the average loss (an R-multiple expectancy). | series |
| `expected_max_sharpe` | `(n_trials: float, sharpe_variance: float) -> float` | Expected maximum per-period Sharpe among N independent unskilled trials. | pure |
| `fractional_kelly` | `(kelly: float, fraction: float = 0.5) -> float` | Scale a Kelly size down to a fraction (half Kelly by default). | pure |
| `gain_to_pain_ratio` | `(returns: series) -> float` | Gain-to-pain ratio (Schwager): total return divided by the sum of absolute losses. | series |
| `information_ratio` | `(returns: series, benchmark: series, periods: float = 252.0) -> float` | Information ratio: annualized active return divided by tracking error. | series |
| `jensen_alpha` | `(returns: series, benchmark: series, rf: float = 0.0, periods: float = 252.0) -> float` | Jensen's alpha: annualized return not explained by market beta. | series |
| `jobson_korkie_zscore` | `(returns_a: series, returns_b: series) -> float` | Jobson-Korkie / Memmel z-score for the difference between two Sharpe ratios. | series |
| `k_ratio` | `(returns: series, version: int = 2003) -> float` | Kestner's K-ratio: consistency of the equity curve growth. | series |
| `kappa_ratio` | `(returns: series, order: float = 3.0, threshold: float = 0.0) -> float` | Kappa ratio of order n (Kaplan-Knowles): excess return over the n-th lower partial moment. | series |
| `kelly_fraction` | `(win_rate: float, payoff: float) -> float` | Kelly criterion fraction of capital to risk for a win/lose bet. | pure |
| `kelly_fraction_from_pnl` | `(pnl: series) -> float` | Kelly fraction estimated from a list of trade results. | series |
| `kelly_from_returns` | `(returns: series, rf_per_period_rate: float = 0.0) -> float` | Gaussian Kelly leverage estimated from a return series. | series |
| `kelly_gaussian` | `(mean: float, variance: float) -> float` | Kelly leverage for normally distributed returns: mean over variance. | pure |
| `kelly_growth_rate` | `(win_rate: float, payoff: float, fraction: float) -> float` | Expected log growth per bet when risking a fraction of capital. | pure |
| `kelly_optimal_leverage` | `(returns: series) -> float` | Growth-optimal leverage: the multiple f that maximises mean(ln(1 + f r)) on the observed returns. | series |
| `lo_annualized_sharpe` | `(returns: series, rf: float = 0.0, periods: float = 252.0) -> float` | Sharpe ratio annualized with Lo's (2002) autocorrelation correction instead of sqrt(periods). | series |
| `m2_ratio` <br>*also modigliani_ratio* | `(returns: series, benchmark: series, rf: float = 0.0, periods: float = 252.0) -> float` | Modigliani M2: the annual return the strategy would have at the benchmark's volatility. | series |
| `min_track_record_length` | `(sharpe: float, benchmark_sharpe: float, skew: float, kurt: float, confidence: float = 0.95) -> float` | Minimum number of observations for the Sharpe ratio to beat a benchmark at a given confidence. | pure |
| `min_track_record_length_returns` | `(returns: series, benchmark_sharpe: float = 0.0, confidence: float = 0.95) -> float` | Minimum track record length computed from a return series. | series |
| `omega_ratio` | `(returns: series, threshold: float = 0.0) -> float` | Omega ratio: probability-weighted gains over losses relative to a threshold. | series |
| `optimal_f` | `(pnl: series) -> float` | Vince's optimal f: fraction of the largest loss to risk per trade for maximum growth. | series |
| `payoff_ratio` <br>*also win_loss_ratio, average_win_loss_ratio* | `(pnl: series) -> float` | Payoff ratio: average winning trade divided by average losing trade (absolute). | series |
| `probabilistic_sharpe_ratio` | `(returns: series, benchmark_sharpe: float = 0.0) -> float` | Probabilistic Sharpe Ratio of a return series against a per-period benchmark Sharpe. | series |
| `probabilistic_sharpe_ratio_stats` | `(sharpe: float, n: float, skew: float, kurt: float, benchmark_sharpe: float = 0.0) -> float` | Probabilistic Sharpe Ratio from summary statistics. | pure |
| `profit_factor` | `(pnl: series) -> float` | Profit factor: gross profit divided by gross loss. | series |
| `rachev_ratio` | `(returns: series, alpha: float = 0.05, beta: float = 0.05) -> float` | Rachev ratio: expected gain in the best beta tail over expected loss in the worst alpha tail. | series |
| `return_tstat` | `(returns: series) -> float` | t-statistic of the mean return. | series |
| `risk_of_ruin` | `(win_rate: float, payoff: float, units: float) -> float` | Risk of ruin for wins of `payoff` units and losses of 1 unit, with `units` of starting capital. | pure |
| `risk_of_ruin_brownian` | `(mean: float, sd: float, loss_limit: float) -> float` | Probability that a drifting random walk ever falls `loss_limit` below its start (continuous-time). | pure |
| `risk_of_ruin_classic` | `(win_rate: float, units: float) -> float` | Classic gambler's ruin probability for even-money bets. | pure |
| `risk_of_ruin_fixed_fraction` | `(win_rate: float, payoff: float, risk_fraction: float, ruin_level: float = 0.5) -> float` | Risk of ruin when risking a fixed fraction of equity per trade. | pure |
| `risk_of_ruin_returns` | `(returns: series, ruin_level: float = 0.5) -> float` | Risk of ruin estimated from a return series: chance of ever losing `ruin_level` of equity. | series |
| `runs_test_pvalue` | `(pnl: series) -> float` | Two-sided p-value of the runs test (normal approximation). | series |
| `runs_test_zscore` | `(pnl: series) -> float` | Wald-Wolfowitz runs test z-score for streaks of wins and losses. | series |
| `serenity_ratio` | `(returns: series, rf: float = 0.0, periods: float = 252.0, confidence: float = 0.95) -> float` | Serenity ratio (Pezier): excess return over Ulcer Index times a tail pitfall factor. | series |
| `sharpe_confidence_interval` | `(sharpe: float, n: float, skew: float = 0.0, kurt: float = 3.0, confidence: float = 0.95) -> (lower: float, upper: float)` | Confidence interval for a per-period Sharpe ratio. | pure |
| `sharpe_from_stats` | `(mean: float, sd: float, rf: float = 0.0, periods: float = 252.0) -> float` | Annualized Sharpe ratio from a mean and standard deviation of period returns. | pure |
| `sharpe_ratio` <br>*also sharpe* | `(returns: series, rf: float = 0.0, periods: float = 252.0) -> float` | Annualized Sharpe ratio of a return series. | series |
| `sharpe_ratio_raw` | `(returns: series, rf_per_period_rate: float = 0.0) -> float` | Per-period (not annualized) Sharpe ratio. | series |
| `sharpe_standard_error` | `(sharpe: float, n: float, skew: float = 0.0, kurt: float = 3.0) -> float` | Standard error of an estimated per-period Sharpe ratio (Mertens / Bailey-Lopez de Prado). | pure |
| `sortino_ratio` | `(returns: series, mar: float = 0.0, periods: float = 252.0) -> float` | Annualized Sortino ratio: excess return over downside deviation. | series |
| `sqn` | `(pnl: series) -> float` | System Quality Number (Van Tharp): sqrt(N) * mean / stdev of trade results. | series |
| `sqn_capped` | `(pnl: series, cap: float = 100.0) -> float` | SQN with the trade count capped (Tharp recommends 100). | series |
| `starr_ratio` <br>*also return_over_cvar, conditional_sharpe_ratio* | `(returns: series, rf: float = 0.0, periods: float = 252.0, confidence: float = 0.95) -> float` | STARR ratio: mean excess return per period divided by the CVaR of returns. | series |
| `tail_ratio` | `(returns: series, confidence: float = 0.95) -> float` | Tail ratio: size of the right tail over the left tail. | series |
| `terminal_wealth_relative` | `(pnl: series, f: float) -> float` | Terminal wealth relative: growth multiple of trading the pnl list at fraction f of the worst loss. | series |
| `treynor_ratio` | `(returns: series, benchmark: series, rf: float = 0.0, periods: float = 252.0) -> float` | Treynor ratio: annualized excess return per unit of market beta. | series |
| `upside_potential_ratio` | `(returns: series, threshold: float = 0.0) -> float` | Upside potential ratio: expected excess gain over a threshold per unit of downside deviation. | series |

### performance/returns

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `active_return` | `(returns: series, benchmark: series, periods: float = 252.0) -> float` | Annualized return of the strategy minus annualized return of the benchmark. | series |
| `active_returns` | `(returns: series, benchmark: series) -> series` | Per-period return minus benchmark return. | series |
| `aggregate_returns` | `(returns: series, k: int) -> series` | Compound consecutive blocks of k returns into lower-frequency returns. | series |
| `annualize_return` | `(period_return: float, periods: float) -> float` | Compound a per-period return to an annual return. | pure |
| `annualize_sharpe` | `(sharpe_per_period: float, periods: float) -> float` | Annualize a per-period Sharpe ratio. | pure |
| `annualize_total_return` | `(total_return: float, years: float) -> float` | Annualize a total return realised over a number of years. | pure |
| `annualize_volatility` | `(period_vol: float, periods: float) -> float` | Scale a per-period volatility to annual with the square-root-of-time rule. | pure |
| `annualized_return` <br>*also cagr_from_returns, annual_return* | `(returns: series, periods: float = 252.0) -> float` | Geometric annualized return of a series of period returns. | series |
| `annualized_return_arithmetic` | `(returns: series, periods: float = 252.0) -> float` | Arithmetic annualized return: mean period return times periods per year. | series |
| `bars_per_year` | `(bar_minutes: float, minutes_per_day: float, days_per_year: float = 252.0) -> float` | Number of bars of a given length in a trading year. | pure |
| `cagr` | `(start_value: float, end_value: float, years: float) -> float` | Compound annual growth rate between two values. | pure |
| `cagr_equity` | `(equity: series, periods: float = 252.0) -> float` | CAGR of an equity curve sampled `periods` times per year. | series |
| `compound_rf_per_period` | `(annual_rf: float, periods: float) -> float` | Per-period risk-free rate from an annual rate by compounding. | pure |
| `convert_return_period` | `(r: float, from_periods: float, to_periods: float) -> float` | Convert a return between two sampling frequencies by compounding. | pure |
| `cum_log_returns` | `(log_returns: series) -> series` | Running sum of log returns. | series |
| `cum_returns` <br>*also cumulative_returns* | `(returns: series) -> series` | Cumulative compounded return after each period. | series |
| `deannualize_volatility` | `(annual_vol: float, periods: float) -> float` | Per-period volatility from an annual volatility. | pure |
| `doubling_time` | `(rate: float) -> float` | Number of periods for an account growing at `rate` per period to double. | pure |
| `equity_from_log_returns` | `(log_returns: series, start: float = 1.0) -> series` | Equity curve from log returns. | series |
| `equity_from_pnl` | `(pnl: series, start: float = 0.0) -> series` | Equity curve built by cumulating per-period or per-trade profit and loss. | series |
| `equity_from_returns` <br>*also growth_of_one, wealth_index* | `(returns: series, start: float = 1.0) -> series` | Equity curve produced by compounding a return series from a starting value. | series |
| `excess_returns` | `(returns: series, rf: float = 0.0, periods: float = 252.0) -> series` | Returns minus the per-period risk-free rate. | series |
| `geometric_mean_estimate` | `(arithmetic_mean: float, volatility: float) -> float` | Approximate geometric mean return from the arithmetic mean and volatility. | pure |
| `geometric_mean_return` | `(returns: series) -> float` | Geometric mean of period returns (constant per-period return with the same total growth). | series |
| `holding_period_return` | `(prices: series) -> float` | Return from the first to the last valid price. | series |
| `leveraged_returns` | `(returns: series, leverage: float, financing_rate: float = 0.0, periods: float = 252.0) -> series` | Returns of a position held at a fixed leverage, net of financing on the borrowed part. | series |
| `log_return_to_simple` | `(x: float) -> float` | Convert a log return to a simple return. | pure |
| `log_returns` <br>*also continuous_returns* | `(prices: series) -> series` | Continuously compounded (log) returns of a price series. | series |
| `mean_log_growth` | `(returns: series) -> float` | Average log growth rate per period: mean of ln(1 + r). | series |
| `modified_dietz_return` | `(start_value: float, end_value: float, flows: series, weights: series) -> float` | Modified Dietz return: approximate money-weighted return with time-weighted flows. | series |
| `money_weighted_return` | `(start_value: float, cashflows: series, end_value: float) -> float` | Money-weighted return (internal rate of return per period) of an account with external flows. | series |
| `percent_positive_periods` <br>*also up_period_rate* | `(returns: series) -> float` | Fraction of periods with a positive return. | series |
| `periods_per_year` | `(frequency: text) -> float` | Annualization factor for a named sampling frequency. | pure |
| `pnl_from_equity` | `(equity: series) -> series` | Per-period profit and loss in currency: first difference of an equity curve. | series |
| `real_return` | `(nominal: float, inflation: float) -> float` | Inflation-adjusted return (Fisher equation). | pure |
| `rebase_series` | `(values: series, base: float = 100.0) -> series` | Rescale a series so its first valid value equals `base` (default 100). | series |
| `rescale_volatility` | `(vol: float, from_periods: float, to_periods: float) -> float` | Re-express a volatility between two sampling frequencies. | pure |
| `returns_from_pnl` | `(pnl: series, start_equity: float) -> series` | Convert per-period P&L in currency to percentage returns on the running account value. | series |
| `rf_per_period` | `(annual_rf: float, periods: float) -> float` | Per-period risk-free rate from an annual rate (simple division). | pure |
| `simple_return_to_log` | `(x: float) -> float` | Convert a simple return to a log return. | pure |
| `simple_returns` <br>*also price_returns, returns_from_equity, pct_returns* | `(prices: series) -> series` | Period-over-period simple (arithmetic) returns of a price or equity series. | series |
| `time_weighted_return` | `(values: series, cashflows: series) -> float` | Time-weighted return of an account with deposits and withdrawals. | series |
| `time_weighted_return_series` | `(values: series, cashflows: series) -> series` | Sub-period returns that remove the effect of external deposits and withdrawals. | series |
| `total_return` <br>*also compound_return, cumulative_return* | `(returns: series) -> float` | Total compounded return over a series of period returns. | series |
| `volatility_drag` | `(volatility: float) -> float` | Variance drain: how much volatility lowers the compound growth rate. | pure |

### performance/running

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `cum_return` <br>*also running_return* | `(r: float) -> float` | Compounded return since the first row: prod(1 + r) - 1. | stream |
| `drawdown_duration` <br>*also bars_in_drawdown, bars_underwater* | `(x: float) -> float` | Rows since the running peak was last matched or exceeded. | stream |
| `equity_curve` <br>*also wealth_curve* | `(r: float, start: float = 1.0) -> float` | Equity curve: start * prod(1 + r), the account value after compounding returns. | stream |
| `run_up` <br>*also runup, rise_from_low* | `(x: float) -> float` | Fractional rise above the running low: x / lowest so far - 1 (zero or positive). | stream |
| `running_drawdown` <br>*also drawdown_from_peak, underwater* | `(x: float) -> float` | Fractional drawdown from the running peak: x / peak - 1 (zero or negative). | stream |
| `running_drawdown_abs` <br>*also drawdown_from_peak_abs* | `(x: float) -> float` | Drawdown from the running peak in the units of x: x - peak. | stream |
| `running_max_drawdown` <br>*also max_drawdown_so_far* | `(x: float) -> float` | Worst fractional drawdown so far (the most negative running_drawdown). | stream |

### performance/trades

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `annualized_turnover` | `(position: series, periods: float = 252.0) -> float` | Position turnover scaled to a year: turnover per bar * periods. | series |
| `average_exposure` | `(position: series) -> float` | Mean absolute position size. | series |
| `average_holding_period` | `(entry: series, exit: series) -> float` | Mean trade duration. | series |
| `average_holding_period_losses` | `(pnl: series, entry: series, exit: series) -> float` | Mean duration of losing trades. | series |
| `average_holding_period_wins` | `(pnl: series, entry: series, exit: series) -> float` | Mean duration of winning trades. | series |
| `average_loss` | `(pnl: series) -> float` | Mean pnl of the losing trades (a negative number). | series |
| `average_loss_streak` | `(pnl: series) -> float` | Mean length of the losing streaks. | series |
| `average_win` | `(pnl: series) -> float` | Mean pnl of the winning trades. | series |
| `average_win_streak` | `(pnl: series) -> float` | Mean length of the winning streaks. | series |
| `bar_pnl` | `(position: series, prices: series, point_value: float = 1.0) -> series` | Mark-to-market pnl per bar from a position series. | series |
| `breakeven_trades` | `(pnl: series) -> int` | Number of trades with pnl exactly 0. | series |
| `commission_total` | `(quantity: series, commission_per_unit: float) -> float` | Total commissions: sum(\|quantity\|) * commission_per_unit. | series |
| `cost_drag_ratio` | `(gross_pnl: series, net_pnl: series) -> float` | Share of gross profit consumed by trading costs: 1 - net/gross. | series |
| `current_streak` | `(pnl: series) -> int` | Streak at the end of the list: positive for wins, negative for losses, 0 after a breakeven. | series |
| `edge_ratio` | `(mfe: series, mae: series, atr_at_entry: series) -> float` | E-ratio (Sweeney / Kestner): ATR-normalised average MFE over average MAE. | series |
| `entry_efficiency` | `(mfe: series, mae: series) -> series` | Entry efficiency: MFE / (MFE + MAE) per trade. | series |
| `exit_efficiency` | `(pnl: series, mfe: series) -> series` | Exit efficiency: realised pnl over peak open profit (MFE) per trade. | series |
| `expected_longest_streak` | `(rate: float, trades: int) -> float` | Expected length of the longest run of events with probability `rate` within N independent trades. | pure |
| `exposure_time` | `(position: series) -> float` | Fraction of bars with a non-zero position. | series |
| `giveback` | `(pnl: series, mfe: series) -> series` | Profit given back from the peak open profit: MFE - pnl. | series |
| `gross_loss` | `(pnl: series) -> float` | Sum of all losing trades (a negative number). | series |
| `gross_profit` | `(pnl: series) -> float` | Sum of all winning trades. | series |
| `holding_periods` | `(entry: series, exit: series) -> series` | Trade durations: exit minus entry. | series |
| `largest_loss` | `(pnl: series) -> float` | Worst single trade (most negative pnl). | series |
| `largest_win` | `(pnl: series) -> float` | Best single trade (largest positive pnl). | series |
| `losing_streak_probability` | `(loss_rate_value: float, streak_length: int, trades: int) -> float` | Probability of at least one losing streak of a given length within N trades. | pure |
| `losing_trades` | `(pnl: series) -> int` | Number of trades with pnl < 0. | series |
| `loss_rate` | `(pnl: series) -> float` | Fraction of trades that were losers (pnl < 0). | series |
| `max_adverse_excursion` | `(path: series, entry: float, side: int) -> float` | MAE: worst open loss reached during a trade, in price units (positive). | series |
| `max_consecutive_loss_amount` | `(pnl: series) -> float` | Worst cumulative pnl over a run of consecutive losing trades (negative). | series |
| `max_consecutive_losses` | `(pnl: series) -> int` | Longest run of consecutive losing trades. | series |
| `max_consecutive_win_amount` | `(pnl: series) -> float` | Best cumulative pnl over a run of consecutive winning trades. | series |
| `max_consecutive_wins` | `(pnl: series) -> int` | Longest run of consecutive winning trades. | series |
| `max_favorable_excursion` | `(path: series, entry: float, side: int) -> float` | MFE: best open profit reached during a trade, in price units. | series |
| `net_pnl_after_costs` | `(gross_pnl: series, quantity: series, cost_per_unit: float) -> series` | Deduct round-trip costs from gross pnl: pnl - \|quantity\| * cost_per_unit. | series |
| `net_profit` | `(pnl: series) -> float` | Total profit: sum of all trade pnl. | series |
| `net_profit_excluding_top` | `(pnl: series, n: int = 5) -> float` | Net profit after removing the n best trades. | series |
| `position_changes` | `(position: series) -> int` | Number of bars on which the position changed. | series |
| `position_turnover` | `(position: series) -> float` | Average absolute change in position per bar (starting from flat). | series |
| `r_multiples` | `(pnl: series, risk: series) -> series` | Trade results in R: pnl divided by the initial risk of each trade. | series |
| `r_multiples_fixed` | `(pnl: series, risk: float) -> series` | R multiples when every trade risked the same amount. | series |
| `round_trip_count` | `(position: series) -> int` | Number of trades entered: flat-to-position moves and sign flips. | series |
| `running_expectancy` | `(pnl: series) -> series` | Cumulative average trade (expectancy) after each trade. | series |
| `running_profit_factor` | `(pnl: series) -> series` | Cumulative profit factor after each trade. | series |
| `running_win_rate` | `(pnl: series) -> series` | Cumulative win rate after each trade. | series |
| `slippage_cost` | `(slippage_ticks: float, tick_value: float, quantity: float) -> float` | Currency cost of slippage: ticks * tick value * contracts. | pure |
| `strategy_returns` | `(position: series, asset_returns: series) -> series` | Strategy return per bar: previous position times the asset return. | series |
| `streak_series` | `(pnl: series) -> series` | Running streak counter: +k after k consecutive wins, -k after k consecutive losses. | series |
| `top_trades_profit_share` | `(pnl: series, n: int = 5) -> float` | Share of gross profit made by the n best trades. | series |
| `trade_count` <br>*also number_of_trades* | `(pnl: series) -> int` | Number of trades in a pnl list. | series |
| `trade_efficiency` | `(pnl: series, mfe: series, mae: series) -> series` | Total efficiency per trade: pnl divided by the full excursion range (MFE + MAE). | series |
| `trade_excursions` | `(path: series, entry: float, side: int) -> (mae: float, mfe: float)` | Both excursions of a trade in one call: (MAE, MFE). | series |
| `trade_log_from_positions` | `(position: series, prices: series, point_value: float = 1.0) -> matrix` | Trade log matrix extracted from a position series and prices. | series |
| `trade_outcomes` | `(pnl: series) -> series` | Sign of each trade: +1 win, -1 loss, 0 breakeven. | series |
| `trade_pnl_from_positions` | `(position: series, prices: series, point_value: float = 1.0, include_open: bool = false) -> series` | Per-trade pnl list extracted from a position series and prices. | series |
| `wilson_interval` | `(successes: int, trials: int, confidence: float = 0.95) -> (lower: float, upper: float)` | Wilson score confidence interval for a win rate. | pure |
| `win_rate` <br>*also hit_rate* | `(pnl: series) -> float` | Fraction of trades that were winners (pnl > 0). | series |
| `win_rate_zscore` | `(win_rate_value: float, n: float, p0: float = 0.5) -> float` | z-score of an observed win rate against a null win rate p0 (default coin flip). | pure |
| `winning_trades` | `(pnl: series) -> int` | Number of trades with pnl > 0. | series |

## polynomial

### polynomial/approximation

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `lagrange_basis_polys` | `(nodes: series) -> matrix` | Coefficients of the Lagrange basis polynomials for the given nodes, one per row. | series |
| `newton_form_to_poly` | `(nodes: series, c: series) -> series` | Expand a Newton-form polynomial (divided-difference coefficients) to monomial coefficients. | series |
| `pade_approximant` | `(taylor: series, m: int, n: int) -> (num: series, den: series)` | Pade [m/n] rational approximation from Taylor coefficients. | series |
| `taylor_series_coeffs` | `(kind: text, n: int) -> series` | First n Maclaurin coefficients (constant term first) of a named function. | series |

### polynomial/arithmetic

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `poly_is_monic` | `(p: series, tol: float) -> bool` | True if the leading (non-zero) coefficient equals 1 within tol. | series |
| `polyadd` | `(a: series, b: series) -> series` | Add two polynomials. | series |
| `polycompose` | `(p: series, q: series) -> series` | Composition p(q(x)) of two polynomials. | series |
| `polydegree` | `(p: series) -> int` | Degree of a polynomial after ignoring leading zeros. | series |
| `polydiv` | `(a: series, b: series) -> (quotient: series, remainder: series)` | Polynomial long division giving quotient and remainder. | series |
| `polymonic` | `(p: series) -> series` | Scale a polynomial so its leading coefficient is 1. | series |
| `polymul` | `(a: series, b: series) -> series` | Multiply two polynomials (convolution of coefficients). | series |
| `polypow` | `(p: series, n: int) -> series` | Raise a polynomial to a non-negative integer power. | series |
| `polyquot` | `(a: series, b: series) -> series` | Quotient of polynomial long division. | series |
| `polyrem` | `(a: series, b: series) -> series` | Remainder of polynomial long division (a mod b). | series |
| `polyreverse` | `(p: series) -> series` | Reverse the coefficient order (reciprocal polynomial / ascending order). | series |
| `polyscale` | `(p: series, a: float) -> series` | Coefficients of p(a*x), scaling the variable. | series |
| `polyshift` | `(p: series, c: float) -> series` | Taylor shift: coefficients of p(x + c). | series |
| `polysub` | `(a: series, b: series) -> series` | Subtract the second polynomial from the first. | series |
| `polytrim` | `(p: series, tol: float) -> series` | Drop leading coefficients whose magnitude is at most tol. | series |

### polynomial/bezier

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bernstein_basis` | `(n: int, i: int, t: float) -> float` | Bernstein basis polynomial b_{i,n}(t). | pure |
| `bernstein_to_poly` | `(control: series) -> series` | Power-basis polynomial (highest first) of a Bezier/Bernstein form on t in [0, 1]. | series |
| `bezier_eval` | `(control: series, t: float) -> float` | Value of a Bezier curve with given control values at t (de Casteljau). | series |
| `poly_to_bernstein` | `(p: series) -> series` | Bernstein (Bezier control) values on [0, 1] of a monomial polynomial. | series |

### polynomial/calculus

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `poly_critical_points` | `(p: series, tol: float = 0.000000001) -> series` | Real stationary points of a polynomial (real roots of its derivative), ascending. | series |
| `polyder` | `(p: series, order: int = 1) -> series` | Derivative of a polynomial (optionally higher order). | series |
| `polyint` | `(p: series, constant: float = 0) -> series` | Antiderivative of a polynomial with a chosen integration constant. | series |
| `polyint_definite` | `(p: series, lo: float, hi: float) -> float` | Exact definite integral of a polynomial over [lo, hi]. | series |
| `polyint_repeated` | `(p: series, order: int) -> series` | Integrate a polynomial several times with zero constants. | series |

### polynomial/chebyshev

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `chebyshev_coefficients` | `(values: series) -> series` | Chebyshev coefficients of the interpolant through values at the N Chebyshev nodes. | series |
| `chebyshev_derivative` | `(c: series) -> series` | Derivative of a Chebyshev series in coefficient space. | series |
| `chebyshev_eval_domain` | `(c: series, x: float, lo: float, hi: float) -> float` | Evaluate a Chebyshev series defined on the interval [lo, hi]. | series |
| `chebyshev_integrate` | `(c: series, lower: float = 0, constant: float = 0) -> series` | Antiderivative of a Chebyshev series with a given value at a given point. | series |
| `chebyshev_series_eval` | `(c: series, x: float) -> float` | Evaluate a Chebyshev series sum c_k T_k(x) (coefficients lowest order first) by Clenshaw. | series |
| `chebyshev_to_poly` | `(c: series) -> series` | Convert Chebyshev series coefficients (lowest first) to a monomial polynomial (highest first). | series |
| `poly_to_chebyshev` | `(p: series) -> series` | Convert a monomial polynomial (highest first) to Chebyshev series coefficients (lowest first). | series |

### polynomial/evaluation

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `horner_steps` | `(p: series, x: float) -> series` | Synthetic division table: quotient of p by (x - r) followed by the remainder p(r). | series |
| `polyval` <br>*also horner* | `(p: series, x: float) -> float` | Evaluate a polynomial (coefficients highest degree first) at x with Horner's rule. | series |
| `polyval_complex` | `(p: series, re: float, im: float) -> (re: float, im: float)` | Evaluate a real polynomial at a complex point re + i*im. | series |
| `polyval_derivs` | `(p: series, x: float, k: int) -> series` | Value and first k derivatives of a polynomial at x. | series |
| `polyval_many` | `(p: series, xs: series) -> series` | Evaluate one polynomial at every x in a series. | series |
| `polyvalm` | `(p: series, a: matrix) -> matrix` | Evaluate a polynomial at a square matrix, p(A). | series |

### polynomial/fitting

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `polyfit` | `(x: series, y: series, degree: int) -> series` | Least-squares polynomial fit; returns coefficients highest degree first. | series |
| `polyfit_best_degree` | `(x: series, y: series, max_degree: int) -> (degree: int, coeffs: series, aicc: float)` | Pick the polynomial degree 0..max_degree with the lowest corrected AIC. | series |
| `polyfit_chebyshev` | `(x: series, y: series, degree: int) -> series` | Least-squares fit in the Chebyshev basis; returns Chebyshev series coefficients (lowest first). | series |
| `polyfit_exact` | `(x: series, y: series) -> series` | Interpolating polynomial of degree n-1 through n points, in monomial form. | series |
| `polyfit_ridge` | `(x: series, y: series, degree: int, penalty: float) -> series` | Ridge (L2-regularised) polynomial fit that shrinks the non-constant coefficients. | series |
| `polyfit_weighted` | `(x: series, y: series, w: series, degree: int) -> series` | Weighted least-squares polynomial fit (weights multiply the residuals). | series |
| `polyfit_with_stats` | `(x: series, y: series, degree: int) -> (coeffs: series, r2: float, rmse: float)` | Polynomial fit returning coefficients, R-squared and root-mean-square error. | series |

### polynomial/orthogonal

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `chebyshev_t` | `(n: int, x: float) -> float` | Chebyshev polynomial of the first kind T_n(x). | pure |
| `chebyshev_t_coeffs` | `(n: int) -> series` | Monomial coefficients (highest first) of the Chebyshev polynomial T_n. | series |
| `chebyshev_u` | `(n: int, x: float) -> float` | Chebyshev polynomial of the second kind U_n(x). | pure |
| `chebyshev_u_coeffs` | `(n: int) -> series` | Monomial coefficients (highest first) of the Chebyshev polynomial U_n. | series |
| `gegenbauer_poly` | `(n: int, alpha: float, x: float) -> float` | Gegenbauer (ultraspherical) polynomial C_n^(alpha)(x). | pure |
| `hermite_phys` | `(n: int, x: float) -> float` | Physicists' Hermite polynomial H_n(x). | pure |
| `hermite_phys_coeffs` | `(n: int) -> series` | Monomial coefficients (highest first) of the physicists' Hermite polynomial H_n. | series |
| `hermite_prob` | `(n: int, x: float) -> float` | Probabilists' Hermite polynomial He_n(x). | pure |
| `hermite_prob_coeffs` | `(n: int) -> series` | Monomial coefficients (highest first) of the probabilists' Hermite polynomial He_n. | series |
| `hermite_prob_series_eval` | `(c: series, x: float) -> float` | Evaluate a probabilists' Hermite series sum c_k He_k(x) (coefficients lowest order first). | series |
| `hermite_prob_to_poly` | `(c: series) -> series` | Convert probabilists' Hermite series coefficients (lowest first) to a monomial polynomial. | series |
| `hermite_series_eval` | `(c: series, x: float) -> float` | Evaluate a physicists' Hermite series sum c_k H_k(x) (coefficients lowest order first). | series |
| `hermite_to_poly` | `(c: series) -> series` | Convert physicists' Hermite series coefficients (lowest first) to a monomial polynomial. | series |
| `jacobi_poly` | `(n: int, alpha: float, beta: float, x: float) -> float` | Jacobi polynomial P_n^(alpha,beta)(x). | pure |
| `laguerre_coeffs` | `(n: int) -> series` | Monomial coefficients (highest first) of the Laguerre polynomial L_n. | series |
| `laguerre_poly` | `(n: int, x: float) -> float` | Laguerre polynomial L_n(x). | pure |
| `laguerre_series_eval` | `(c: series, x: float) -> float` | Evaluate a Laguerre series sum c_k L_k(x) (coefficients lowest order first). | series |
| `laguerre_to_poly` | `(c: series) -> series` | Convert Laguerre series coefficients (lowest first) to a monomial polynomial. | series |
| `legendre_coeffs` | `(n: int) -> series` | Monomial coefficients (highest first) of the Legendre polynomial P_n. | series |
| `legendre_poly` | `(n: int, x: float) -> float` | Legendre polynomial P_n(x). | pure |
| `legendre_series_eval` | `(c: series, x: float) -> float` | Evaluate a Legendre series sum c_k P_k(x) (coefficients lowest order first). | series |
| `legendre_to_poly` | `(c: series) -> series` | Convert Legendre series coefficients (lowest first) to a monomial polynomial (highest first). | series |
| `poly_to_hermite` | `(p: series) -> series` | Convert a monomial polynomial (highest first) to physicists Hermite series coefficients. | series |
| `poly_to_hermite_prob` | `(p: series) -> series` | Convert a monomial polynomial (highest first) to probabilists' Hermite series coefficients. | series |
| `poly_to_laguerre` | `(p: series) -> series` | Convert a monomial polynomial (highest first) to Laguerre series coefficients (lowest first). | series |
| `poly_to_legendre` | `(p: series) -> series` | Convert a monomial polynomial (highest first) to Legendre series coefficients (lowest first). | series |

### polynomial/regression

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `poly_coeff_errors` | `(x: series, y: series, degree: int) -> series` | Standard errors of the fitted polynomial coefficients (highest degree first). | series |
| `poly_r2` | `(x: series, y: series, p: series) -> float` | Coefficient of determination of a given polynomial on data. | series |
| `poly_regression_stats` | `(x: series, y: series, degree: int) -> (r2: float, adj_r2: float, residual_se: float, f_stat: float)` | R-squared, adjusted R-squared, residual standard error and F statistic of a polynomial fit. | series |
| `poly_residuals` | `(x: series, y: series, p: series) -> series` | Residuals y - p(x) of data against a polynomial. | series |

### polynomial/rootcount

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `count_real_roots` | `(p: series) -> int` | Total number of distinct real roots of a polynomial. | series |
| `descartes_sign_changes` | `(p: series, positive: bool = true) -> int` | Descartes' rule of signs: sign changes bounding the number of positive (or negative) real roots. | series |
| `root_bound_cauchy` | `(p: series) -> float` | Cauchy upper bound on the magnitude of all roots. | series |
| `root_bound_fujiwara` | `(p: series) -> float` | Fujiwara upper bound on the magnitude of all roots (usually the tightest of the three). | series |
| `root_bound_lagrange` | `(p: series) -> float` | Lagrange upper bound on the magnitude of all roots. | series |
| `sturm_count` | `(p: series, lo: float, hi: float) -> int` | Number of distinct real roots in (lo, hi] by Sturm's theorem. | series |

### polynomial/roots

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `poly_deflate` | `(p: series, root: float) -> series` | Divide out a known root: quotient of p by (x - root). | series |
| `poly_discriminant` | `(p: series) -> float` | Discriminant of a polynomial: zero iff it has a repeated root. | series |
| `poly_from_complex_roots` | `(re: series, im: series) -> series` | Real polynomial from roots given as real and imaginary parts (conjugate pairs). | series |
| `poly_from_roots` | `(roots: series) -> series` | Monic polynomial with the given real roots. | series |
| `poly_resultant` | `(a: series, b: series) -> float` | Resultant of two polynomials (zero iff they share a root). | series |
| `poly_squarefree` | `(p: series, tol: float = 0.000000001) -> series` | Square-free part of a polynomial: same distinct roots, all simple. | series |
| `polygcd` | `(a: series, b: series, tol: float = 0.0000000001) -> series` | Monic greatest common divisor of two polynomials (Euclid with tolerance). | series |
| `polylcm` | `(a: series, b: series) -> series` | Monic least common multiple of two polynomials. | series |
| `polyroots` | `(p: series) -> (re: series, im: series)` | All roots of a polynomial as real and imaginary parts, sorted. | series |
| `polyroots_real` | `(p: series, tol: float = 0.000000001) -> series` | Real roots of a polynomial, ascending. | series |
| `root_power_sums` | `(p: series, count: int) -> series` | Power sums of the roots s_1..s_count via Newton's identities, without root finding. | series |
| `vieta_symmetric_functions` | `(p: series) -> series` | Elementary symmetric functions e_1..e_n of the roots from the coefficients (Vieta). | series |

## price

### price/transform

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `median_price` <br>*also hl2* | `(high: float, low: float) -> float` | Median price (H + L) / 2, the midpoint of the bar range. | pure |
| `ohlc4` <br>*also avgprice* | `(open: float, high: float, low: float, close: float) -> float` | Average of open, high, low and close. | pure |
| `typical_price` <br>*also hlc3* | `(high: float, low: float, close: float) -> float` | Typical price (H + L + C) / 3. | pure |
| `weighted_close` <br>*also hlcc4, wclprice* | `(high: float, low: float, close: float) -> float` | Weighted close (H + L + 2 C) / 4. | pure |

## probability

### probability/continuous

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `betacdf` | `(x: float, a: float, b: float) -> float` | Cumulative distribution function P(X <= x) of the beta distribution. | pure |
| `betaisf` | `(q: float, a: float, b: float) -> float` | Inverse survival function of the beta distribution: x with P(X > x) = q. | pure |
| `betalogpdf` | `(x: float, a: float, b: float) -> float` | Natural log of the beta probability density. | pure |
| `betapdf` | `(x: float, a: float, b: float) -> float` | Probability density of the beta distribution at x. | pure |
| `betappf` <br>*also betainv* | `(p: float, a: float, b: float) -> float` | Quantile function (inverse cdf) of the beta distribution. | pure |
| `betasf` | `(x: float, a: float, b: float) -> float` | Survival function P(X > x) = 1 - cdf of the beta distribution. | pure |
| `betastats` | `(a: float, b: float) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the beta distribution. | pure |
| `cauchycdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the Cauchy distribution. | pure |
| `cauchyisf` | `(q: float, loc: float = 0.0, scale: float = 1.0) -> float` | Inverse survival function of the Cauchy distribution: x with P(X > x) = q. | pure |
| `cauchylogpdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Natural log of the Cauchy probability density. | pure |
| `cauchypdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Probability density of the Cauchy distribution at x. | pure |
| `cauchyppf` <br>*also cauchyinv* | `(p: float, loc: float = 0.0, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the Cauchy distribution. | pure |
| `cauchysf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the Cauchy distribution. | pure |
| `chi2_critical` | `(df: float, confidence: float = 0.95) -> float` | Upper-tail chi-square critical value for a confidence level. | pure |
| `chi2cdf` | `(x: float, df: float) -> float` | Cumulative distribution function P(X <= x) of the chi-square distribution. | pure |
| `chi2isf` | `(q: float, df: float) -> float` | Inverse survival function of the chi-square distribution: x with P(X > x) = q. | pure |
| `chi2logpdf` | `(x: float, df: float) -> float` | Natural log of the chi-square probability density. | pure |
| `chi2pdf` | `(x: float, df: float) -> float` | Probability density of the chi-square distribution at x. | pure |
| `chi2ppf` <br>*also chi2inv* | `(p: float, df: float) -> float` | Quantile function (inverse cdf) of the chi-square distribution. | pure |
| `chi2sf` <br>*also chi2_pvalue* | `(x: float, df: float) -> float` | Survival function P(X > x) = 1 - cdf of the chi-square distribution. | pure |
| `chi2stats` | `(df: float) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the chi-square distribution. | pure |
| `exponcdf` | `(x: float, rate: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the exponential distribution. | pure |
| `exponisf` | `(q: float, rate: float = 1.0) -> float` | Inverse survival function of the exponential distribution: x with P(X > x) = q. | pure |
| `exponlogpdf` | `(x: float, rate: float = 1.0) -> float` | Natural log of the exponential probability density. | pure |
| `exponpdf` | `(x: float, rate: float = 1.0) -> float` | Probability density of the exponential distribution at x. | pure |
| `exponppf` <br>*also expinv* | `(p: float, rate: float = 1.0) -> float` | Quantile function (inverse cdf) of the exponential distribution. | pure |
| `exponsf` | `(x: float, rate: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the exponential distribution. | pure |
| `exponstats` | `(rate: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the exponential distribution. | pure |
| `f_critical` | `(df1: float, df2: float, confidence: float = 0.95) -> float` | Upper-tail F critical value for a confidence level. | pure |
| `fcdf` | `(x: float, df1: float, df2: float) -> float` | Cumulative distribution function P(X <= x) of the F distribution. | pure |
| `fisf` | `(q: float, df1: float, df2: float) -> float` | Inverse survival function of the F distribution: x with P(X > x) = q. | pure |
| `flogpdf` | `(x: float, df1: float, df2: float) -> float` | Natural log of the F probability density. | pure |
| `fpdf` | `(x: float, df1: float, df2: float) -> float` | Probability density of the F distribution at x. | pure |
| `fppf` <br>*also finv* | `(p: float, df1: float, df2: float) -> float` | Quantile function (inverse cdf) of the F distribution. | pure |
| `fsf` <br>*also f_pvalue* | `(x: float, df1: float, df2: float) -> float` | Survival function P(X > x) = 1 - cdf of the F distribution. | pure |
| `fstats` | `(df1: float, df2: float) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the F distribution. | pure |
| `gammacdf` | `(x: float, shape: float, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the gamma distribution. | pure |
| `gammaisf` | `(q: float, shape: float, scale: float = 1.0) -> float` | Inverse survival function of the gamma distribution: x with P(X > x) = q. | pure |
| `gammalogpdf` | `(x: float, shape: float, scale: float = 1.0) -> float` | Natural log of the gamma probability density. | pure |
| `gammapdf` | `(x: float, shape: float, scale: float = 1.0) -> float` | Probability density of the gamma distribution at x. | pure |
| `gammappf` <br>*also gammainv* | `(p: float, shape: float, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the gamma distribution. | pure |
| `gammasf` | `(x: float, shape: float, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the gamma distribution. | pure |
| `gammastats` | `(shape: float, scale: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the gamma distribution. | pure |
| `gevcdf` | `(x: float, shape: float, loc: float = 0.0, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the generalised extreme value distribution. | pure |
| `gevisf` | `(q: float, shape: float, loc: float = 0.0, scale: float = 1.0) -> float` | Inverse survival function of the generalised extreme value distribution: x with P(X > x) = q. | pure |
| `gevlogpdf` | `(x: float, shape: float, loc: float = 0.0, scale: float = 1.0) -> float` | Natural log of the generalised extreme value probability density. | pure |
| `gevpdf` | `(x: float, shape: float, loc: float = 0.0, scale: float = 1.0) -> float` | Probability density of the generalised extreme value distribution at x. | pure |
| `gevppf` <br>*also gevinv* | `(p: float, shape: float, loc: float = 0.0, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the generalised extreme value distribution. | pure |
| `gevsf` | `(x: float, shape: float, loc: float = 0.0, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the generalised extreme value distribution. | pure |
| `gevstats` | `(shape: float, loc: float = 0.0, scale: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the generalised extreme value distribution. | pure |
| `gumbelcdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the Gumbel (largest extreme value) distribution. | pure |
| `gumbelisf` | `(q: float, loc: float = 0.0, scale: float = 1.0) -> float` | Inverse survival function of the Gumbel (largest extreme value) distribution: x with P(X > x) = q. | pure |
| `gumbellogpdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Natural log of the Gumbel (largest extreme value) probability density. | pure |
| `gumbelpdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Probability density of the Gumbel (largest extreme value) distribution at x. | pure |
| `gumbelppf` <br>*also gumbelinv* | `(p: float, loc: float = 0.0, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the Gumbel (largest extreme value) distribution. | pure |
| `gumbelsf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the Gumbel (largest extreme value) distribution. | pure |
| `gumbelstats` | `(loc: float = 0.0, scale: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the Gumbel (largest extreme value) distribution. | pure |
| `halfnormcdf` | `(x: float, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the half-normal distribution. | pure |
| `halfnormisf` | `(q: float, scale: float = 1.0) -> float` | Inverse survival function of the half-normal distribution: x with P(X > x) = q. | pure |
| `halfnormpdf` | `(x: float, scale: float = 1.0) -> float` | Probability density of the half-normal distribution at x. | pure |
| `halfnormppf` <br>*also halfnorminv* | `(p: float, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the half-normal distribution. | pure |
| `halfnormsf` | `(x: float, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the half-normal distribution. | pure |
| `halfnormstats` | `(scale: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the half-normal distribution. | pure |
| `invgammacdf` | `(x: float, shape: float, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the inverse gamma distribution. | pure |
| `invgammaisf` | `(q: float, shape: float, scale: float = 1.0) -> float` | Inverse survival function of the inverse gamma distribution: x with P(X > x) = q. | pure |
| `invgammalogpdf` | `(x: float, shape: float, scale: float = 1.0) -> float` | Natural log of the inverse gamma probability density. | pure |
| `invgammapdf` | `(x: float, shape: float, scale: float = 1.0) -> float` | Probability density of the inverse gamma distribution at x. | pure |
| `invgammappf` <br>*also invgammainv* | `(p: float, shape: float, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the inverse gamma distribution. | pure |
| `invgammasf` | `(x: float, shape: float, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the inverse gamma distribution. | pure |
| `invgammastats` | `(shape: float, scale: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the inverse gamma distribution. | pure |
| `laplacecdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the Laplace (double exponential) distribution. | pure |
| `laplaceisf` | `(q: float, loc: float = 0.0, scale: float = 1.0) -> float` | Inverse survival function of the Laplace (double exponential) distribution: x with P(X > x) = q. | pure |
| `laplacelogpdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Natural log of the Laplace (double exponential) probability density. | pure |
| `laplacepdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Probability density of the Laplace (double exponential) distribution at x. | pure |
| `laplaceppf` <br>*also laplaceinv* | `(p: float, loc: float = 0.0, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the Laplace (double exponential) distribution. | pure |
| `laplacesf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the Laplace (double exponential) distribution. | pure |
| `laplacestats` | `(loc: float = 0.0, scale: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the Laplace (double exponential) distribution. | pure |
| `levycdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the Levy distribution. | pure |
| `levyisf` | `(q: float, loc: float = 0.0, scale: float = 1.0) -> float` | Inverse survival function of the Levy distribution: x with P(X > x) = q. | pure |
| `levylogpdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Natural log of the Levy probability density. | pure |
| `levypdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Probability density of the Levy distribution at x. | pure |
| `levyppf` <br>*also levyinv* | `(p: float, loc: float = 0.0, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the Levy distribution. | pure |
| `levysf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the Levy distribution. | pure |
| `logisticcdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the logistic distribution. | pure |
| `logisticisf` | `(q: float, loc: float = 0.0, scale: float = 1.0) -> float` | Inverse survival function of the logistic distribution: x with P(X > x) = q. | pure |
| `logisticlogpdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Natural log of the logistic probability density. | pure |
| `logisticpdf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Probability density of the logistic distribution at x. | pure |
| `logisticppf` <br>*also logisticinv, logit_scaled* | `(p: float, loc: float = 0.0, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the logistic distribution. | pure |
| `logisticsf` | `(x: float, loc: float = 0.0, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the logistic distribution. | pure |
| `logisticstats` | `(loc: float = 0.0, scale: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the logistic distribution. | pure |
| `loglogisticcdf` | `(x: float, scale: float, shape: float) -> float` | Cumulative distribution function P(X <= x) of the log-logistic (Fisk) distribution. | pure |
| `loglogisticisf` | `(q: float, scale: float, shape: float) -> float` | Inverse survival function of the log-logistic (Fisk) distribution: x with P(X > x) = q. | pure |
| `loglogisticpdf` | `(x: float, scale: float, shape: float) -> float` | Probability density of the log-logistic (Fisk) distribution at x. | pure |
| `loglogisticppf` <br>*also loglogisticinv, fiskinv* | `(p: float, scale: float, shape: float) -> float` | Quantile function (inverse cdf) of the log-logistic (Fisk) distribution. | pure |
| `loglogisticsf` | `(x: float, scale: float, shape: float) -> float` | Survival function P(X > x) = 1 - cdf of the log-logistic (Fisk) distribution. | pure |
| `lognormcdf` | `(x: float, mu: float = 0.0, sigma: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the lognormal distribution. | pure |
| `lognormlogpdf` | `(x: float, mu: float = 0.0, sigma: float = 1.0) -> float` | Natural log of the lognormal probability density. | pure |
| `lognormpdf` | `(x: float, mu: float = 0.0, sigma: float = 1.0) -> float` | Probability density of the lognormal distribution at x. | pure |
| `lognormppf` <br>*also logninv* | `(p: float, mu: float = 0.0, sigma: float = 1.0) -> float` | Quantile function (inverse cdf) of the lognormal distribution. | pure |
| `lognormsf` | `(x: float, mu: float = 0.0, sigma: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the lognormal distribution. | pure |
| `lognormstats` | `(mu: float = 0.0, sigma: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the lognormal distribution. | pure |
| `maxwellcdf` | `(x: float, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the Maxwell-Boltzmann distribution. | pure |
| `maxwellpdf` | `(x: float, scale: float = 1.0) -> float` | Probability density of the Maxwell-Boltzmann distribution at x. | pure |
| `maxwellppf` <br>*also maxwellinv* | `(p: float, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the Maxwell-Boltzmann distribution. | pure |
| `maxwellsf` | `(x: float, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the Maxwell-Boltzmann distribution. | pure |
| `maxwellstats` | `(scale: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the Maxwell-Boltzmann distribution. | pure |
| `mills_ratio` | `(x: float) -> float` | Mills ratio sf(x)/pdf(x) of the standard normal. | pure |
| `ncfcdf` | `(x: float, df1: float, df2: float, nc: float) -> float` | Cumulative distribution of the noncentral F distribution. | pure |
| `ncfsf` | `(x: float, df1: float, df2: float, nc: float) -> float` | Survival function of the noncentral F distribution. | pure |
| `nctcdf` | `(x: float, df: float, nc: float) -> float` | Cumulative distribution of the noncentral t distribution. | pure |
| `nctpdf` | `(x: float, df: float, nc: float) -> float` | Density of the noncentral t distribution. | pure |
| `nctppf` | `(p: float, df: float, nc: float) -> float` | Quantile function of the noncentral t distribution. | pure |
| `nctsf` | `(x: float, df: float, nc: float) -> float` | Survival function of the noncentral t distribution. | pure |
| `ncx2cdf` | `(x: float, df: float, nc: float) -> float` | Cumulative distribution of the noncentral chi-square distribution. | pure |
| `ncx2pdf` | `(x: float, df: float, nc: float) -> float` | Density of the noncentral chi-square distribution. | pure |
| `ncx2sf` | `(x: float, df: float, nc: float) -> float` | Survival function of the noncentral chi-square distribution. | pure |
| `normcdf` | `(x: float, mu: float = 0.0, sigma: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the normal distribution. | pure |
| `normhazard` | `(x: float) -> float` | Hazard rate (inverse Mills ratio) pdf/sf of the standard normal. | pure |
| `normisf` <br>*also norminvsf* | `(q: float, mu: float = 0.0, sigma: float = 1.0) -> float` | Inverse survival function of the normal distribution: x with P(X > x) = q. | pure |
| `normlogcdf` | `(x: float, mu: float = 0.0, sigma: float = 1.0) -> float` | Natural log of the normal cdf, accurate far into the lower tail. | pure |
| `normlogpdf` | `(x: float, mu: float = 0.0, sigma: float = 1.0) -> float` | Natural log of the normal probability density. | pure |
| `normpdf` | `(x: float, mu: float = 0.0, sigma: float = 1.0) -> float` | Probability density of the normal distribution at x. | pure |
| `normppf` <br>*also norminv* | `(p: float, mu: float = 0.0, sigma: float = 1.0) -> float` | Quantile function (inverse cdf) of the normal distribution. | pure |
| `normprob` | `(a: float, b: float, mu: float = 0.0, sigma: float = 1.0) -> float` | Probability that a normal variable lies between a and b. | pure |
| `normsf` | `(x: float, mu: float = 0.0, sigma: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the normal distribution. | pure |
| `paretocdf` | `(x: float, scale: float, shape: float) -> float` | Cumulative distribution function P(X <= x) of the Pareto (type I) distribution. | pure |
| `paretoisf` | `(q: float, scale: float, shape: float) -> float` | Inverse survival function of the Pareto (type I) distribution: x with P(X > x) = q. | pure |
| `paretologpdf` | `(x: float, scale: float, shape: float) -> float` | Natural log of the Pareto (type I) probability density. | pure |
| `paretopdf` | `(x: float, scale: float, shape: float) -> float` | Probability density of the Pareto (type I) distribution at x. | pure |
| `paretoppf` <br>*also paretoinv* | `(p: float, scale: float, shape: float) -> float` | Quantile function (inverse cdf) of the Pareto (type I) distribution. | pure |
| `paretosf` | `(x: float, scale: float, shape: float) -> float` | Survival function P(X > x) = 1 - cdf of the Pareto (type I) distribution. | pure |
| `paretostats` | `(scale: float, shape: float) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the Pareto (type I) distribution. | pure |
| `rayleighcdf` | `(x: float, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the Rayleigh distribution. | pure |
| `rayleighisf` | `(q: float, scale: float = 1.0) -> float` | Inverse survival function of the Rayleigh distribution: x with P(X > x) = q. | pure |
| `rayleighpdf` | `(x: float, scale: float = 1.0) -> float` | Probability density of the Rayleigh distribution at x. | pure |
| `rayleighppf` <br>*also rayleighinv* | `(p: float, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the Rayleigh distribution. | pure |
| `rayleighsf` | `(x: float, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the Rayleigh distribution. | pure |
| `rayleighstats` | `(scale: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the Rayleigh distribution. | pure |
| `skewnormcdf` | `(x: float, alpha: float, loc: float = 0.0, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the skew normal distribution. | pure |
| `skewnormlogpdf` | `(x: float, alpha: float, loc: float = 0.0, scale: float = 1.0) -> float` | Natural log of the skew normal probability density. | pure |
| `skewnormpdf` | `(x: float, alpha: float, loc: float = 0.0, scale: float = 1.0) -> float` | Probability density of the skew normal distribution at x. | pure |
| `skewnormppf` <br>*also skewnorminv* | `(p: float, alpha: float, loc: float = 0.0, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the skew normal distribution. | pure |
| `skewnormsf` | `(x: float, alpha: float, loc: float = 0.0, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the skew normal distribution. | pure |
| `skewnormstats` | `(alpha: float, loc: float = 0.0, scale: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the skew normal distribution. | pure |
| `t_critical` <br>*also tcrit* | `(df: float, confidence: float = 0.95) -> float` | Two-sided Student t critical value for a confidence level. | pure |
| `t_pvalue` | `(t: float, df: float, alternative: text = "two-sided") -> float` | p-value of a t statistic: two-sided, greater or less. | pure |
| `tcdf` | `(x: float, df: float, loc: float = 0.0, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the Student t distribution. | pure |
| `tisf` | `(q: float, df: float, loc: float = 0.0, scale: float = 1.0) -> float` | Inverse survival function of the Student t distribution: x with P(X > x) = q. | pure |
| `tlogpdf` | `(x: float, df: float, loc: float = 0.0, scale: float = 1.0) -> float` | Natural log of the Student t probability density. | pure |
| `tpdf` | `(x: float, df: float, loc: float = 0.0, scale: float = 1.0) -> float` | Probability density of the Student t distribution at x. | pure |
| `tppf` <br>*also tinv* | `(p: float, df: float, loc: float = 0.0, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the Student t distribution. | pure |
| `triangularcdf` | `(x: float, a: float, c: float, b: float) -> float` | Cumulative distribution function P(X <= x) of the triangular distribution. | pure |
| `triangularpdf` | `(x: float, a: float, c: float, b: float) -> float` | Probability density of the triangular distribution at x. | pure |
| `triangularppf` <br>*also triangularinv* | `(p: float, a: float, c: float, b: float) -> float` | Quantile function (inverse cdf) of the triangular distribution. | pure |
| `triangularsf` | `(x: float, a: float, c: float, b: float) -> float` | Survival function P(X > x) = 1 - cdf of the triangular distribution. | pure |
| `triangularstats` | `(a: float, c: float, b: float) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the triangular distribution. | pure |
| `tstats` | `(df: float, loc: float = 0.0, scale: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the Student t distribution. | pure |
| `tsurv` <br>*also t_sf* | `(x: float, df: float, loc: float = 0.0, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the Student t distribution. | pure |
| `uniformcdf` | `(x: float, a: float = 0.0, b: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the continuous uniform distribution. | pure |
| `uniformpdf` | `(x: float, a: float = 0.0, b: float = 1.0) -> float` | Probability density of the continuous uniform distribution at x. | pure |
| `uniformppf` | `(p: float, a: float = 0.0, b: float = 1.0) -> float` | Quantile function (inverse cdf) of the continuous uniform distribution. | pure |
| `uniformsf` | `(x: float, a: float = 0.0, b: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the continuous uniform distribution. | pure |
| `uniformstats` | `(a: float = 0.0, b: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the continuous uniform distribution. | pure |
| `vonmisescdf` | `(x: float, kappa: float, mu: float = 0.0) -> float` | Cumulative distribution function P(X <= x) of the von Mises distribution. | pure |
| `vonmiseslogpdf` | `(x: float, kappa: float, mu: float = 0.0) -> float` | Natural log of the von Mises probability density. | pure |
| `vonmisespdf` | `(x: float, kappa: float, mu: float = 0.0) -> float` | Probability density of the von Mises distribution at x. | pure |
| `vonmisessf` | `(x: float, kappa: float, mu: float = 0.0) -> float` | Survival function P(X > x) = 1 - cdf of the von Mises distribution. | pure |
| `waldcdf` | `(x: float, mean: float, shape: float) -> float` | Cumulative distribution function P(X <= x) of the inverse Gaussian (Wald) distribution. | pure |
| `waldpdf` | `(x: float, mean: float, shape: float) -> float` | Probability density of the inverse Gaussian (Wald) distribution at x. | pure |
| `waldppf` <br>*also waldinv, invgaussinv* | `(p: float, mean: float, shape: float) -> float` | Quantile function (inverse cdf) of the inverse Gaussian (Wald) distribution. | pure |
| `waldsf` | `(x: float, mean: float, shape: float) -> float` | Survival function P(X > x) = 1 - cdf of the inverse Gaussian (Wald) distribution. | pure |
| `waldstats` | `(mean: float, shape: float) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the inverse Gaussian (Wald) distribution. | pure |
| `weibullcdf` | `(x: float, shape: float, scale: float = 1.0) -> float` | Cumulative distribution function P(X <= x) of the Weibull distribution. | pure |
| `weibullisf` | `(q: float, shape: float, scale: float = 1.0) -> float` | Inverse survival function of the Weibull distribution: x with P(X > x) = q. | pure |
| `weibulllogpdf` | `(x: float, shape: float, scale: float = 1.0) -> float` | Natural log of the Weibull probability density. | pure |
| `weibullpdf` | `(x: float, shape: float, scale: float = 1.0) -> float` | Probability density of the Weibull distribution at x. | pure |
| `weibullppf` <br>*also weibullinv* | `(p: float, shape: float, scale: float = 1.0) -> float` | Quantile function (inverse cdf) of the Weibull distribution. | pure |
| `weibullsf` | `(x: float, shape: float, scale: float = 1.0) -> float` | Survival function P(X > x) = 1 - cdf of the Weibull distribution. | pure |
| `weibullstats` | `(shape: float, scale: float = 1.0) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the Weibull distribution. | pure |
| `z_critical` <br>*also zcrit* | `(confidence: float = 0.95) -> float` | Two-sided standard normal critical value for a confidence level. | pure |
| `z_pvalue` | `(z: float, alternative: text = "two-sided") -> float` | p-value of a z statistic: two-sided, greater or less. | pure |

### probability/discrete

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bernoullicdf` | `(k: float, p: float) -> float` | Cumulative distribution function P(X <= k) of the Bernoulli distribution. | pure |
| `bernoullipmf` | `(k: float, p: float) -> float` | Probability mass of the Bernoulli distribution at k. | pure |
| `bernoullippf` <br>*also bernoulliinv* | `(p: float, p: float) -> float` | Quantile function (inverse cdf) of the Bernoulli distribution. | pure |
| `bernoullisf` | `(k: float, p: float) -> float` | Survival function P(X > k) = 1 - cdf of the Bernoulli distribution. | pure |
| `bernoullistats` | `(p: float) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the Bernoulli distribution. | pure |
| `betabinomcdf` | `(k: float, n: int, a: float, b: float) -> float` | Cumulative distribution function P(X <= k) of the beta-binomial distribution. | pure |
| `betabinompmf` | `(k: float, n: int, a: float, b: float) -> float` | Probability mass of the beta-binomial distribution at k. | pure |
| `betabinomstats` | `(n: int, a: float, b: float) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the beta-binomial distribution. | pure |
| `binomcdf` | `(k: float, n: int, p: float) -> float` | Cumulative distribution function P(X <= k) of the binomial distribution. | pure |
| `binomlogpmf` | `(k: float, n: int, p: float) -> float` | Natural log of the binomial probability mass. | pure |
| `binompmf` | `(k: float, n: int, p: float) -> float` | Probability mass of the binomial distribution at k. | pure |
| `binomppf` <br>*also binominv* | `(p: float, n: int, p: float) -> float` | Quantile function (inverse cdf) of the binomial distribution. | pure |
| `binomsf` | `(k: float, n: int, p: float) -> float` | Survival function P(X > k) = 1 - cdf of the binomial distribution. | pure |
| `binomstats` | `(n: int, p: float) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the binomial distribution. | pure |
| `dunifcdf` | `(k: float, lo: int, hi: int) -> float` | Cumulative distribution function P(X <= k) of the discrete uniform distribution. | pure |
| `dunifpmf` | `(k: float, lo: int, hi: int) -> float` | Probability mass of the discrete uniform distribution at k. | pure |
| `dunifppf` <br>*also dunifinv* | `(p: float, lo: int, hi: int) -> float` | Quantile function (inverse cdf) of the discrete uniform distribution. | pure |
| `dunifsf` | `(k: float, lo: int, hi: int) -> float` | Survival function P(X > k) = 1 - cdf of the discrete uniform distribution. | pure |
| `dunifstats` | `(lo: int, hi: int) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the discrete uniform distribution. | pure |
| `geomcdf` | `(k: float, p: float) -> float` | Cumulative distribution function P(X <= k) of the geometric distribution. | pure |
| `geomlogpmf` | `(k: float, p: float) -> float` | Natural log of the geometric probability mass. | pure |
| `geompmf` | `(k: float, p: float) -> float` | Probability mass of the geometric distribution at k. | pure |
| `geomppf` <br>*also geominv* | `(p: float, p: float) -> float` | Quantile function (inverse cdf) of the geometric distribution. | pure |
| `geomsf` | `(k: float, p: float) -> float` | Survival function P(X > k) = 1 - cdf of the geometric distribution. | pure |
| `geomstats` | `(p: float) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the geometric distribution. | pure |
| `hypergeomcdf` | `(k: float, total: int, successes: int, draws: int) -> float` | Cumulative distribution function P(X <= k) of the hypergeometric distribution. | pure |
| `hypergeomlogpmf` | `(k: float, total: int, successes: int, draws: int) -> float` | Natural log of the hypergeometric probability mass. | pure |
| `hypergeompmf` | `(k: float, total: int, successes: int, draws: int) -> float` | Probability mass of the hypergeometric distribution at k. | pure |
| `hypergeomppf` <br>*also hypergeominv* | `(p: float, total: int, successes: int, draws: int) -> float` | Quantile function (inverse cdf) of the hypergeometric distribution. | pure |
| `hypergeomsf` | `(k: float, total: int, successes: int, draws: int) -> float` | Survival function P(X > k) = 1 - cdf of the hypergeometric distribution. | pure |
| `hypergeomstats` | `(total: int, successes: int, draws: int) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the hypergeometric distribution. | pure |
| `nbinomcdf` | `(k: float, r: float, p: float) -> float` | Cumulative distribution function P(X <= k) of the negative binomial distribution. | pure |
| `nbinomlogpmf` | `(k: float, r: float, p: float) -> float` | Natural log of the negative binomial probability mass. | pure |
| `nbinompmf` | `(k: float, r: float, p: float) -> float` | Probability mass of the negative binomial distribution at k. | pure |
| `nbinomppf` <br>*also nbinominv* | `(p: float, r: float, p: float) -> float` | Quantile function (inverse cdf) of the negative binomial distribution. | pure |
| `nbinomsf` | `(k: float, r: float, p: float) -> float` | Survival function P(X > k) = 1 - cdf of the negative binomial distribution. | pure |
| `nbinomstats` | `(r: float, p: float) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the negative binomial distribution. | pure |
| `poissoncdf` | `(k: float, lam: float) -> float` | Cumulative distribution function P(X <= k) of the Poisson distribution. | pure |
| `poissonlogpmf` | `(k: float, lam: float) -> float` | Natural log of the Poisson probability mass. | pure |
| `poissonpmf` | `(k: float, lam: float) -> float` | Probability mass of the Poisson distribution at k. | pure |
| `poissonppf` <br>*also poissoninv* | `(p: float, lam: float) -> float` | Quantile function (inverse cdf) of the Poisson distribution. | pure |
| `poissonsf` | `(k: float, lam: float) -> float` | Survival function P(X > k) = 1 - cdf of the Poisson distribution. | pure |
| `poissonstats` | `(lam: float) -> (mean: float, variance: float, skewness: float, kurtosis: float)` | Mean, variance, skewness and excess kurtosis of the Poisson distribution. | pure |

### probability/multivariate

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bvnormcdf` <br>*also bvncdf* | `(x: float, y: float, rho: float, mux: float = 0.0, muy: float = 0.0, sx: float = 1.0, sy: float = 1.0) -> float` | Bivariate normal cdf P(X <= x, Y <= y) for correlation rho. | pure |
| `bvnormcond` | `(x: float, rho: float, mux: float = 0.0, muy: float = 0.0, sx: float = 1.0, sy: float = 1.0) -> (mean: float, sd: float)` | Conditional mean and standard deviation of Y given X = x for a bivariate normal. | pure |
| `bvnormlogpdf` | `(x: float, y: float, rho: float, mux: float = 0.0, muy: float = 0.0, sx: float = 1.0, sy: float = 1.0) -> float` | Natural log of the bivariate normal density. | pure |
| `bvnormpdf` <br>*also bvnpdf* | `(x: float, y: float, rho: float, mux: float = 0.0, muy: float = 0.0, sx: float = 1.0, sy: float = 1.0) -> float` | Bivariate normal probability density. | pure |
| `bvnormrect` | `(x1: float, x2: float, y1: float, y2: float, rho: float, mux: float = 0.0, muy: float = 0.0, sx: float = 1.0, sy: float = 1.0) -> float` | Probability that a bivariate normal falls in the rectangle (x1, x2] x (y1, y2]. | pure |
| `bvnormsf` | `(x: float, y: float, rho: float, mux: float = 0.0, muy: float = 0.0, sx: float = 1.0, sy: float = 1.0) -> float` | Bivariate normal upper orthant probability P(X > x, Y > y). | pure |
| `dirichletentropy` | `(alpha: series) -> float` | Differential entropy of a Dirichlet distribution. | series |
| `dirichletlogpdf` | `(x: series, alpha: series) -> float` | Log density of the Dirichlet distribution on the probability simplex. | series |
| `dirichletmean` | `(alpha: series) -> series` | Mean vector alpha / sum(alpha) of a Dirichlet distribution. | series |
| `dirichletpdf` | `(x: series, alpha: series) -> float` | Density of the Dirichlet distribution on the probability simplex. | series |
| `dirichletvar` | `(alpha: series) -> series` | Variance vector of a Dirichlet distribution. | series |
| `multinomlogpmf` | `(counts: ints, probs: series) -> float` | Log probability of observed category counts under a multinomial distribution. | series |
| `multinompmf` | `(counts: ints, probs: series) -> float` | Probability of observed category counts under a multinomial distribution. | series |
| `mvnormentropy` | `(cov: matrix) -> float` | Differential entropy of a multivariate normal with covariance cov. | series |
| `mvnormkl` | `(mean0: series, cov0: matrix, mean1: series, cov1: matrix) -> float` | Kullback-Leibler divergence KL(N0 \|\| N1) between two multivariate normals. | series |
| `mvnormlogpdf` <br>*also mvn_logpdf* | `(x: series, mean: series, cov: matrix) -> float` | Log density of a multivariate normal at x for a mean vector and covariance matrix. | series |
| `mvnormlogpdf_rows` | `(data: matrix, mean: series, cov: matrix) -> series` | Log density of a multivariate normal for every row of a data matrix. | series |
| `mvnormpdf` <br>*also mvn_pdf* | `(x: series, mean: series, cov: matrix) -> float` | Density of a multivariate normal at x for a mean vector and covariance matrix. | series |
| `mvtlogpdf` | `(x: series, loc: series, shape: matrix, df: float) -> float` | Log density of a multivariate Student t distribution. | series |
| `mvtpdf` | `(x: series, loc: series, shape: matrix, df: float) -> float` | Density of a multivariate Student t distribution. | series |

## random

### random/basic

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `random` <br>*also rand, random_float* | `() -> float` | A uniform random number in [0, 1). | pure |
| `random_bool` <br>*also coin_flip, bernoulli_draw* | `(p: float) -> bool` | True with probability p, otherwise false. | pure |
| `random_exponential` <br>*also rexp* | `(rate: float) -> float` | A random waiting time from the exponential distribution with the given rate. | pure |
| `random_int` <br>*also randint, random_integer* | `(lo: int, hi: int) -> int` | A random whole number from lo to hi, both included. | pure |
| `random_normal` <br>*also randn, random_gaussian, standard_normal_draw* | `() -> float` | A random draw from the standard normal distribution (mean 0, sd 1). | pure |
| `random_uniform` <br>*also runif* | `(a: float, b: float) -> float` | A uniform random number between a and b. | pure |
| `seed` <br>*also set_seed, random_seed* | `(n: int) -> int` | Reseed the random generator so later draws repeat exactly. | pure |

### random/bootstrap

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bootstrap_ci` | `(xs: series, stat: text, n_resamples: int, level: float) -> (lo: float, hi: float)` | Percentile bootstrap confidence interval for a statistic of the data. | series |
| `bootstrap_means` | `(xs: series, n_resamples: int) -> series` | Means of n_resamples bootstrap resamples of the data. | series |
| `bootstrap_sample` | `(xs: series) -> series` | One bootstrap resample: len(xs) values drawn with replacement. | series |

### random/process

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `brownian_motion` <br>*also wiener_process* | `(n: int, dt: float) -> series` | Standard Brownian motion (Wiener process) sampled every dt. | series |
| `gbm_path` <br>*also geometric_brownian_motion* | `(s0: float, mu: float, sigma: float, dt: float, n: int) -> series` | Geometric Brownian motion price path with exact log-normal steps. | series |
| `jump_diffusion` <br>*also merton_jump_diffusion* | `(s0: float, mu: float, sigma: float, intensity: float, jump_mean: float, jump_sigma: float, dt: float, n: int) -> series` | Merton jump-diffusion price path: GBM plus random log-normal jumps. | series |
| `monte_carlo_pi` | `(n: int) -> float` | Monte Carlo estimate of pi from n random points in the unit square. | pure |
| `ou_process` <br>*also ornstein_uhlenbeck* | `(n: int, x0: float, theta: float, mu: float, sigma: float, dt: float) -> series` | Ornstein-Uhlenbeck mean-reverting process using the exact transition. | series |
| `poisson_process` | `(rate: float, t_max: float) -> series` | Arrival times of a Poisson process with the given rate on [0, t_max]. | series |
| `random_walk` | `(n: int, step: float) -> series` | A symmetric random walk of n values: each step is +step or -step, starting at 0. | series |

### random/quasi

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `halton` | `(n: int, d: int) -> matrix` | Halton low-discrepancy sequence: n points in d dimensions on [0, 1). | series |
| `latin_hypercube` <br>*also lhs* | `(n: int, d: int) -> matrix` | Latin hypercube sample: n points in d dimensions on [0, 1)^d. | series |
| `random_matrix_normal` | `(rows: int, cols: int, mu: float, sigma: float) -> matrix` | A rows x cols matrix of normal random numbers. | series |
| `sobol` | `(n: int, d: int) -> matrix` | Sobol low-discrepancy sequence: n points in d dimensions on [0, 1). | series |

### random/sampling

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `permutation` <br>*also random_permutation* | `(n: int) -> ints` | A random ordering of the whole numbers 0 to n - 1. | series |
| `random_pick` <br>*also random_choice, choice* | `(xs: series) -> float` | A random element of the list, all equally likely. | series |
| `random_pick_weighted` <br>*also weighted_choice* | `(xs: series, weights: series) -> float` | A random element of xs, chosen with the given weights. | series |
| `sample` <br>*also sample_without_replacement* | `(xs: series, k: int) -> series` | k distinct elements picked at random from a list, without replacement. | series |
| `sample_with_replacement` | `(xs: series, k: int) -> series` | k random elements drawn from a list, each draw independent. | series |
| `shuffle` <br>*also random_shuffle* | `(xs: series) -> series` | The values of a list in random order. | series |

### random/series

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `random_ints` <br>*also randints* | `(n: int, lo: int, hi: int) -> ints` | A list of n random whole numbers from lo to hi, both included. | series |
| `random_normals` <br>*also rnorm, normal_sample* | `(n: int, mu: float, sigma: float) -> series` | A list of n normal random numbers with mean mu and standard deviation sigma. | series |
| `random_uniforms` <br>*also runif_n* | `(n: int, a: float, b: float) -> series` | A list of n uniform random numbers between a and b. | series |

## regression

### regression/benchmark

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `capm_alpha` | `(returns: series, benchmark: series, risk_free: float = 0.0) -> float` | Jensen's alpha per period: intercept of the excess-return regression. | series |
| `capm_beta` <br>*also regression_beta* | `(returns: series, benchmark: series) -> float` | Beta of an asset against a benchmark: cov(r, b) / var(b). | series |
| `capm_regression` | `(returns: series, benchmark: series, risk_free: float = 0.0) -> (alpha: float, beta: float, r2: float, alpha_t: float, beta_t: float, residual_sd: float)` | Single-index (CAPM) regression of asset returns on benchmark returns. | series |
| `hedge_ratio_ols` | `(y: series, x: series, intercept: bool = true) -> (intercept: float, ratio: float)` | OLS hedge ratio of y on x (the cointegration regression). | series |
| `spread_ols` | `(y: series, x: series, intercept: bool = true) -> series` | Spread y - a - ratio x from the OLS hedge regression (cointegration residual). | series |
| `spread_zscore_ols` | `(y: series, x: series, intercept: bool = true) -> series` | OLS spread standardised by its own mean and sample standard deviation. | series |

### regression/curve_fit

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `exponential_fit` | `(x: series, y: series) -> (a: float, b: float, r2: float)` | Fit y = a exp(b x) by least squares on ln y. | series |
| `logarithmic_fit` | `(x: series, y: series) -> (a: float, b: float, r2: float)` | Fit y = a + b ln(x) by least squares. | series |
| `power_law_fit` | `(x: series, y: series) -> (a: float, b: float, r2: float)` | Fit y = a x^b by least squares on the log-log data. | series |

### regression/diagnostics

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `durbin_watson` | `(residuals: series) -> float` | Durbin-Watson statistic for first-order autocorrelation of residuals. | series |
| `ols_cooks_distance` | `(x: matrix, y: series, intercept: bool = true) -> series` | Cook's distance of every observation. | series |
| `ols_dffits` | `(x: matrix, y: series, intercept: bool = true) -> series` | DFFITS influence measure of every observation. | series |
| `ols_external_studentized_residuals` | `(x: matrix, y: series, intercept: bool = true) -> series` | Externally studentised (leave-one-out, RStudent) residuals. | series |
| `ols_hat_values` | `(x: matrix, y: series, intercept: bool = true) -> series` | Leverage (diagonal of the hat matrix) of every observation, including the intercept column. | series |
| `ols_studentized_residuals` | `(x: matrix, y: series, intercept: bool = true) -> series` | Internally studentised residuals e_i / (s sqrt(1 - h_i)). | series |
| `ols_vif` | `(x: matrix) -> series` | Variance inflation factor of every column of x. | series |

### regression/errors_in_variables

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `deming_regression` | `(x: series, y: series, delta: float = 1.0) -> (intercept: float, slope: float)` | Deming regression: line fit when both x and y carry measurement error. | series |
| `orthogonal_regression` | `(x: series, y: series) -> (intercept: float, slope: float)` | Orthogonal (perpendicular-distance) regression line, equal error variances. | series |
| `reduced_major_axis` | `(x: series, y: series) -> (intercept: float, slope: float)` | Reduced major axis (geometric mean) regression line. | series |
| `tls_coefficients` | `(x: matrix, y: series, intercept: bool = true) -> series` | Total least squares coefficients (errors in every column of x and in y), intercept first. | series |

### regression/glm

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `logistic_coefficients` | `(x: matrix, y: series, intercept: bool = true, max_iter: int = 100, tol: float = 1e-12) -> series` | Logistic regression coefficients by IRLS, intercept first. | series |
| `logistic_predict` | `(x: matrix, y: series, x_new: matrix, intercept: bool = true) -> series` | Fit a logistic regression and return predicted probabilities for new rows. | series |
| `logistic_std_errors` | `(x: matrix, y: series, intercept: bool = true, max_iter: int = 100, tol: float = 1e-12) -> series` | Standard errors of the logistic regression coefficients (inverse Fisher information). | series |
| `logistic_summary` | `(x: matrix, y: series, intercept: bool = true) -> (log_likelihood: float, null_log_likelihood: float, mcfadden_r2: float, aic: float, bic: float, deviance: float)` | Logistic regression fit statistics: log-likelihood, McFadden pseudo R^2, AIC, BIC, deviance. | series |
| `poisson_coefficients` | `(x: matrix, y: series, intercept: bool = true, max_iter: int = 100, tol: float = 1e-12) -> series` | Poisson regression (log link) coefficients by IRLS, intercept first. | series |
| `poisson_predict` | `(x: matrix, y: series, x_new: matrix, intercept: bool = true) -> series` | Fit a Poisson regression and return the predicted mean counts exp(x b) for new rows. | series |
| `poisson_std_errors` | `(x: matrix, y: series, intercept: bool = true, max_iter: int = 100, tol: float = 1e-12) -> series` | Standard errors of the Poisson regression coefficients. | series |
| `poisson_summary` | `(x: matrix, y: series, intercept: bool = true) -> (log_likelihood: float, deviance: float, aic: float, bic: float)` | Poisson regression fit statistics: log-likelihood, deviance, AIC, BIC. | series |

### regression/nonparametric

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bandwidth_scott` | `(x: series) -> float` | Scott's rule kernel bandwidth 1.059 min(sd, IQR / 1.349) n^(-1/5). | series |
| `bandwidth_silverman` | `(x: series) -> float` | Silverman's rule-of-thumb kernel bandwidth 0.9 min(sd, IQR / 1.349) n^(-1/5). | series |
| `isotonic_fit` | `(x: series, y: series, increasing: bool = true) -> series` | Monotone fit of y against x evaluated at each observation (rows may be in any order). | series |
| `isotonic_predict` | `(x: series, y: series, x_new: series, increasing: bool = true) -> series` | Monotone regression prediction at new x: interpolated fit, clipped outside the data range. | series |
| `isotonic_regression` | `(y: series, increasing: bool = true) -> series` | Isotonic regression of y in order: closest non-decreasing (or non-increasing) least-squares fit. | series |
| `isotonic_regression_weighted` | `(y: series, w: series, increasing: bool = true) -> series` | Weighted isotonic regression of y in order (weights must be positive). | series |
| `local_linear_regression` | `(x: series, y: series, x_new: series, bandwidth: float, kernel: text = "gaussian") -> series` | Local linear kernel regression: kernel-weighted line fitted around each new x. | series |
| `loess_predict` | `(x: series, y: series, x_new: series, frac: float = 0.75, degree: int = 1) -> series` | LOESS: local polynomial regression evaluated at new x values (non-robust). | series |
| `lowess` | `(x: series, y: series, frac: float = 0.6667, iterations: int = 3) -> series` | LOWESS robust local-linear smoother (Cleveland): fitted curve at every x, in the input order. | series |
| `nadaraya_watson` | `(x: series, y: series, x_new: series, bandwidth: float, kernel: text = "gaussian") -> series` | Nadaraya-Watson kernel regression: kernel-weighted local mean at new x values. | series |

### regression/ols

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `ols_adj_r2` | `(x: matrix, y: series, intercept: bool = true) -> float` | Adjusted R^2 (penalises the number of regressors). | series |
| `ols_aic` | `(x: matrix, y: series, intercept: bool = true) -> float` | Akaike information criterion of the OLS fit. | series |
| `ols_bic` | `(x: matrix, y: series, intercept: bool = true) -> float` | Bayesian (Schwarz) information criterion of the OLS fit. | series |
| `ols_coefficients` <br>*also ols* | `(x: matrix, y: series, intercept: bool = true) -> series` | Ordinary least squares coefficients of y on the columns of x. | series |
| `ols_conf_int` | `(x: matrix, y: series, level: float = 0.95, intercept: bool = true) -> matrix` | Confidence intervals of the OLS coefficients (k x 2: lower, upper). | series |
| `ols_f_test` | `(x: matrix, y: series, intercept: bool = true) -> (f: float, p: float, df_model: float, df_resid: float)` | Overall F test that all slope coefficients are zero. | series |
| `ols_fitted` | `(x: matrix, y: series, intercept: bool = true) -> series` | Fitted values X b, aligned with the input rows (NaN at dropped rows). | series |
| `ols_log_likelihood` | `(x: matrix, y: series, intercept: bool = true) -> float` | Gaussian log-likelihood of the OLS fit at the maximum-likelihood variance. | series |
| `ols_mean_interval` | `(x: matrix, y: series, x_new: matrix, level: float = 0.95, intercept: bool = true) -> (mean: series, lower: series, upper: series)` | Confidence interval for the regression line (the mean response) at each new row. | series |
| `ols_newey_west_std_errors` | `(x: matrix, y: series, lags: int, intercept: bool = true, correction: bool = false) -> series` | Newey-West (HAC) standard errors robust to heteroskedasticity and autocorrelation. | series |
| `ols_p_values` | `(x: matrix, y: series, intercept: bool = true) -> series` | Two-sided p-values of the OLS coefficient t tests. | series |
| `ols_predict` | `(x: matrix, y: series, x_new: matrix, intercept: bool = true) -> series` | Predictions of the fitted OLS line / plane at new rows. | series |
| `ols_predict_interval` | `(x: matrix, y: series, x_new: matrix, level: float = 0.95, intercept: bool = true) -> (mean: series, lower: series, upper: series)` | Prediction interval for a new observation at each new row. | series |
| `ols_r2` | `(x: matrix, y: series, intercept: bool = true) -> float` | Coefficient of determination R^2 of the regression. | series |
| `ols_residuals` | `(x: matrix, y: series, intercept: bool = true) -> series` | OLS residuals y - X b, aligned with the input rows (NaN at dropped rows). | series |
| `ols_robust_std_errors` | `(x: matrix, y: series, kind: text = "hc1", intercept: bool = true) -> series` | Heteroskedasticity-robust (White, HC0-HC3) standard errors of the OLS coefficients. | series |
| `ols_sigma` | `(x: matrix, y: series, intercept: bool = true) -> float` | Residual standard error sqrt(RSS / (n - k)). | series |
| `ols_simple` <br>*also simple_regression* | `(x: series, y: series) -> (intercept: float, slope: float, r2: float, intercept_se: float, slope_se: float, slope_p: float)` | Simple linear regression y = a + b x with standard errors and slope p-value. | series |
| `ols_std_errors` | `(x: matrix, y: series, intercept: bool = true) -> series` | Classical standard errors of the OLS coefficients. | series |
| `ols_summary` | `(x: matrix, y: series, intercept: bool = true) -> (nobs: float, df_model: float, df_resid: float, r2: float, adj_r2: float, sigma: float, f_stat: float, f_pvalue: float, aic: float, bic: float, log_likelihood: float, durbin_watson: float)` | One-call regression summary: sample size, R^2, F test, information criteria, Durbin-Watson. | series |
| `ols_t_stats` | `(x: matrix, y: series, intercept: bool = true) -> series` | t statistics (coefficient / standard error) of the OLS coefficients. | series |
| `ols_through_origin` | `(x: series, y: series) -> (slope: float, slope_se: float, r2: float)` | Regression through the origin y = b x with the uncentred R^2. | series |
| `wls_coefficients` | `(x: matrix, y: series, w: series, intercept: bool = true) -> series` | Weighted least squares coefficients. | series |
| `wls_r2` | `(x: matrix, y: series, w: series, intercept: bool = true) -> float` | Weighted R^2 of the weighted least squares fit. | series |
| `wls_residuals` | `(x: matrix, y: series, w: series, intercept: bool = true) -> series` | Unweighted residuals y - X b of the weighted fit. | series |
| `wls_std_errors` | `(x: matrix, y: series, w: series, intercept: bool = true) -> series` | Standard errors of the weighted least squares coefficients. | series |

### regression/penalised

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `elastic_net_coefficients` | `(x: matrix, y: series, alpha: float, l1_ratio: float = 0.5, intercept: bool = true, max_iter: int = 100000) -> series` | Elastic net (L1 + L2) regression by coordinate descent, intercept first. | series |
| `lasso_alpha_max` | `(x: matrix, y: series, intercept: bool = true) -> float` | Smallest alpha for which the lasso solution is all zeros. | series |
| `lasso_coefficients` | `(x: matrix, y: series, alpha: float, intercept: bool = true, max_iter: int = 100000) -> series` | Lasso (L1-penalised) regression by cyclic coordinate descent, intercept first. | series |
| `ridge_coefficients` | `(x: matrix, y: series, alpha: float, intercept: bool = true) -> series` | Ridge (L2-penalised) regression coefficients, intercept first. | series |
| `ridge_effective_df` | `(x: matrix, alpha: float, intercept: bool = true) -> float` | Effective degrees of freedom of a ridge fit: trace of the ridge hat matrix. | series |

### regression/polynomial

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `polyreg_design` | `(x: series, degree: int) -> matrix` | Design matrix with columns x, x^2, ..., x^degree for polynomial regression. | series |
| `polyreg_predict` | `(x: series, y: series, degree: int, x_new: series) -> series` | Fit a least-squares polynomial of the given degree and evaluate it at new x values. | series |

### regression/robust

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `huber_regression` | `(x: matrix, y: series, t: float = 1.345, intercept: bool = true, max_iter: int = 200, tol: float = 1e-12) -> series` | Huber M-estimator regression: quadratic loss for small residuals, linear for large ones. | series |
| `lad_regression` | `(x: matrix, y: series, intercept: bool = true) -> series` | Least absolute deviations (median) regression coefficients. | series |
| `quantile_regression` | `(x: matrix, y: series, tau: float = 0.5, intercept: bool = true) -> series` | Quantile regression: coefficients of the conditional tau-quantile of y given x. | series |
| `quantile_regression_path` | `(x: matrix, y: series, taus: series, intercept: bool = true) -> matrix` | Quantile regression coefficients for several quantile levels (one column per tau). | series |
| `robust_regression_scale` | `(x: matrix, y: series, kind: text = "huber", c: float = 1.345, intercept: bool = true) -> float` | Residual scale (median \|e\| / 0.6745) of the final Huber or Tukey robust fit. | series |
| `robust_regression_weights` | `(x: matrix, y: series, kind: text = "huber", c: float = 1.345, intercept: bool = true) -> series` | Final IRLS weights (0 to 1) of every row of a Huber or Tukey robust fit; low weights flag outliers. | series |
| `siegel_repeated_medians` | `(x: series, y: series) -> (intercept: float, slope: float)` | Siegel repeated-medians line: median over points of the median slope to all other points. | series |
| `theil_sen` | `(x: series, y: series, confidence: float = 0.95) -> (intercept: float, slope: float, slope_low: float, slope_high: float)` | Theil-Sen line: median of all pair slopes, with a confidence interval for the slope. | series |
| `theil_sen_slope` | `(x: series, y: series) -> float` | Theil-Sen slope: the median of all pairwise slopes. | series |
| `tukey_regression` | `(x: matrix, y: series, c: float = 4.685, intercept: bool = true, max_iter: int = 200, tol: float = 1e-12) -> series` | Tukey bisquare M-estimator regression: gross outliers get weight zero. | series |

### regression/rolling

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `expanding_ols_intercept` | `(y: float, x: float, min_periods: int = 2) -> float` | Intercept of the expanding (all rows so far) OLS regression of y on x. | stream |
| `expanding_ols_r2` | `(y: float, x: float, min_periods: int = 2) -> float` | R^2 of the expanding (all rows so far) OLS regression of y on x. | stream |
| `expanding_ols_residual` | `(y: float, x: float, min_periods: int = 2) -> float` | Residual of the expanding (all rows so far) OLS regression of y on x. | stream |
| `expanding_ols_slope` | `(y: float, x: float, min_periods: int = 2) -> float` | Slope of the expanding (all rows so far) OLS regression of y on x. | stream |
| `expanding_ols_zscore` | `(y: float, x: float, min_periods: int = 2) -> float` | Residual z-score of the expanding (all rows so far) OLS regression of y on x. | stream |
| `rolling_ols` | `(y: float, x: float, n: int = 20) -> (intercept: float, slope: float, r2: float)` | Rolling OLS regression of y on x: intercept, slope and R^2 in one pass. | stream |
| `rolling_ols_intercept` | `(y: float, x: float, n: int = 20) -> float` | Intercept of the rolling OLS regression of y on x. | stream |
| `rolling_ols_r2` | `(y: float, x: float, n: int = 20) -> float` | R^2 of the rolling OLS regression of y on x. | stream |
| `rolling_ols_residual` | `(y: float, x: float, n: int = 20) -> float` | Residual of the current row against the rolling OLS line. | stream |
| `rolling_ols_slope` | `(y: float, x: float, n: int = 20) -> float` | Slope of the rolling OLS regression of y on x. | stream |
| `rolling_ols_stderr` | `(y: float, x: float, n: int = 20) -> float` | Residual standard error of the rolling OLS regression. | stream |
| `rolling_ols_tstat` | `(y: float, x: float, n: int = 20) -> float` | t statistic of the slope of the rolling OLS regression. | stream |
| `rolling_ols_zscore` | `(y: float, x: float, n: int = 20) -> float` | Current residual divided by the window's residual standard error (z-score of the spread). | stream |

## series

### series/missing

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `ffill` <br>*also forward_fill, fill_forward, locf* | `(x: float) -> float` | Forward fill: carry the last real value over NaN gaps. | stream |

### series/shape

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `head` | `(xs: series, n: int) -> series` | First n elements. | series |
| `length` | `(xs: series) -> int` | Number of elements in a list or column. | series |

## signal

### signal/biquad

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `biquad_allpass` | `(f0: float, fs: float, q: float = 0.7071067811865476) -> (b: series, a: series)` | RBJ biquad all-pass at f0 Hz (unit magnitude, phase shift); returns (b, a). | pure |
| `biquad_bandpass` | `(f0: float, fs: float, q: float = 0.7071067811865476) -> (b: series, a: series)` | RBJ biquad band-pass (constant skirt gain, peak gain q) at f0 Hz; returns (b, a). | pure |
| `biquad_bandpass_0db` | `(f0: float, fs: float, q: float = 0.7071067811865476) -> (b: series, a: series)` | RBJ biquad band-pass with 0 dB peak gain at f0 Hz; returns (b, a). | pure |
| `biquad_highpass` | `(f0: float, fs: float, q: float = 0.7071067811865476) -> (b: series, a: series)` | RBJ biquad high-pass at f0 Hz; returns (b, a). | pure |
| `biquad_highshelf` | `(f0: float, fs: float, gain_db: float, q: float = 0.7071067811865476) -> (b: series, a: series)` | RBJ high-shelf biquad: gain_db above f0 Hz; returns (b, a). | pure |
| `biquad_lowpass` | `(f0: float, fs: float, q: float = 0.7071067811865476) -> (b: series, a: series)` | RBJ biquad low-pass at f0 Hz; returns (b, a). | pure |
| `biquad_lowshelf` | `(f0: float, fs: float, gain_db: float, q: float = 0.7071067811865476) -> (b: series, a: series)` | RBJ low-shelf biquad: gain_db below f0 Hz; returns (b, a). | pure |
| `biquad_notch` | `(f0: float, fs: float, q: float = 0.7071067811865476) -> (b: series, a: series)` | RBJ biquad notch (band-reject) at f0 Hz; returns (b, a). | pure |
| `biquad_peak` | `(f0: float, fs: float, q: float, gain_db: float) -> (b: series, a: series)` | RBJ peaking-EQ biquad: boost or cut of gain_db at f0 Hz with quality factor q; returns (b, a). | pure |

### signal/convolution

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `autocorr_fft` | `(x: series, nlags: int, demean: bool = true) -> series` | Sample autocorrelation at lags 0..nlags computed with FFTs (O(n log n)). | series |
| `convolve_circular` | `(a: series, b: series) -> series` | Circular (periodic) convolution of two series of equal length via FFT. | series |
| `convolve_direct` | `(a: series, b: series, mode: text = "full") -> series` | Linear convolution by the O(n m) definition; mode full / same / valid. | series |
| `convolve_fft` | `(a: series, b: series, mode: text = "full") -> series` | Linear convolution with FFTs in O(n log n); mode full / same / valid. | series |
| `correlate_direct` | `(a: series, b: series, mode: text = "full") -> series` | Cross-correlation sum_n a[n + k] b[n] by the definition; mode full / same / valid. | series |
| `correlate_fft` | `(a: series, b: series, mode: text = "full") -> series` | Cross-correlation with FFTs in O(n log n); mode full / same / valid. | series |
| `xcorr` | `(x: series, y: series, normalize: bool = false) -> (lags: series, values: series)` | Full cross-correlation with its lag axis; optional normalisation to [-1, 1]. | series |

### signal/fft

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `complex_magnitude` | `(re: series, im: series) -> series` | Element-wise magnitude sqrt(re^2 + im^2) of a complex series. | series |
| `complex_phase` | `(re: series, im: series) -> series` | Element-wise argument atan2(im, re) of a complex series, radians. | series |
| `fft` <br>*also fourier_transform* | `(x: series, n: int = 0) -> (re: series, im: series)` | Fast Fourier transform of a real series (any length); returns (re, im). | series |
| `fft2` | `(m: matrix) -> (re: matrix, im: matrix)` | 2-D FFT of a real matrix (rows then columns); returns (re, im) matrices. | series |
| `fft_complex` | `(re: series, im: series) -> (re: series, im: series)` | FFT of a complex series given as separate real and imaginary parts. | series |
| `fft_imag` | `(x: series, n: int = 0) -> series` | Imaginary parts of the FFT bins of a real series. | series |
| `fft_magnitude` | `(x: series, n: int = 0) -> series` | Magnitude \|X[k]\| of every FFT bin of a real series. | series |
| `fft_phase` | `(x: series, n: int = 0) -> series` | Phase angle (radians, -pi..pi) of every FFT bin of a real series. | series |
| `fft_power` | `(x: series, n: int = 0) -> series` | Power \|X[k]\|^2 of every FFT bin of a real series. | series |
| `fft_real` | `(x: series, n: int = 0) -> series` | Real parts of the FFT bins of a real series. | series |
| `fftfreq` | `(n: int, d: float = 1.0) -> series` | DFT sample frequencies for n points with sample spacing d (numpy order). | pure |
| `fftshift` | `(x: series) -> series` | Move the zero-frequency bin to the centre of a spectrum (numpy fftshift). | series |
| `ifft` | `(re: series, im: series) -> (re: series, im: series)` | Inverse FFT of a complex spectrum (1/N scaling); returns (re, im). | series |
| `ifft2` | `(re: matrix, im: matrix) -> (re: matrix, im: matrix)` | Inverse 2-D FFT of a complex matrix (re, im) with 1 / (rows cols) scaling. | series |
| `ifft_real` | `(re: series, im: series) -> series` | Real part of the inverse FFT (for spectra of real signals). | series |
| `ifftshift` | `(x: series) -> series` | Inverse of fftshift (exact for odd lengths too). | series |
| `irfft` | `(re: series, im: series, n: int = 0) -> series` | Inverse of rfft: real series of length n from a one-sided spectrum. | series |
| `next_fast_len` | `(n: int, real: bool = true) -> int` | Smallest length >= n that is cheap for FFT libraries (scipy next_fast_len). | pure |
| `rfft` | `(x: series, n: int = 0) -> (re: series, im: series)` | One-sided FFT of a real series: bins 0..n/2; returns (re, im). | series |
| `rfft_magnitude` | `(x: series, n: int = 0) -> series` | Magnitude of the one-sided FFT bins 0..n/2 of a real series. | series |
| `rfft_phase` | `(x: series, n: int = 0) -> series` | Phase angle (radians) of the one-sided FFT bins of a real series. | series |
| `rfft_power` | `(x: series, n: int = 0) -> series` | Power \|X[k]\|^2 of the one-sided FFT bins 0..n/2 of a real series. | series |
| `rfftfreq` | `(n: int, d: float = 1.0) -> series` | Frequencies of the one-sided rfft bins 0..n/2 for sample spacing d. | pure |
| `zero_pad` | `(x: series, n: int) -> series` | Pad a series with zeros at the end to length n (truncates when shorter). | series |
| `zero_pad_pow2` | `(x: series) -> series` | Pad a series with zeros to the next power-of-two length. | series |

### signal/filtering

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `filtfilt` | `(b: series, a: series, x: series, padlen: int = -1) -> series` | Zero-phase forward-backward filtering with odd-extension padding (scipy filtfilt). | series |
| `impulse_response` | `(b: series, a: series, n: int) -> series` | First n samples of the impulse response of the filter b / a. | series |
| `lfilter` | `(b: series, a: series, x: series) -> series` | Filter x with the transfer function b / a (direct form II transposed, zero state; scipy lfilter). | series |
| `lfilter_zi` | `(b: series, a: series) -> series` | Initial filter state for a steady unit-step input (scipy lfilter_zi); max(len a, len b) - 1 values. | series |
| `sosfilt` | `(sos: matrix, x: series) -> series` | Filter x with a cascade of second-order sections (rows b0 b1 b2 a0 a1 a2; scipy sosfilt). | series |
| `sosfiltfilt` | `(sos: matrix, x: series, padlen: int = -1) -> series` | Zero-phase forward-backward filtering with second-order sections (scipy sosfiltfilt). | series |

### signal/fir

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `firwin_bandpass` | `(numtaps: int, low: float, high: float, fs: float = 2.0, window: text = "hamming") -> series` | Windowed-sinc band-pass FIR filter coefficients (scipy firwin). | pure |
| `firwin_bandstop` | `(numtaps: int, low: float, high: float, fs: float = 2.0, window: text = "hamming") -> series` | Windowed-sinc band-stop (notch) FIR filter coefficients (scipy firwin). | pure |
| `firwin_highpass` | `(numtaps: int, cutoff: float, fs: float = 2.0, window: text = "hamming") -> series` | Windowed-sinc high-pass FIR filter coefficients (scipy firwin). | pure |
| `firwin_lowpass` | `(numtaps: int, cutoff: float, fs: float = 2.0, window: text = "hamming") -> series` | Windowed-sinc low-pass FIR filter coefficients (scipy firwin). | pure |
| `kaiser_beta` | `(atten_db: float) -> float` | Kaiser window beta for a stop-band attenuation in dB (Kaiser formula). | pure |
| `kaiserord` | `(ripple_db: float, width: float) -> (numtaps: int, beta: float)` | Kaiser design rule: filter length and window beta for a ripple (dB) and a transition width. | pure |

### signal/hilbert

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `hilbert_analytic` | `(x: series) -> (re: series, im: series)` | Analytic signal x + i H[x] of a real series (scipy hilbert); returns (re, im). | series |
| `hilbert_envelope` | `(x: series) -> series` | Instantaneous amplitude (envelope) \|x + i H[x]\| of a real series. | series |
| `hilbert_frequency` | `(x: series, fs: float = 1.0) -> series` | Instantaneous frequency (Hz) between samples from the analytic signal; n - 1 values. | series |
| `hilbert_phase` | `(x: series) -> series` | Unwrapped instantaneous phase (radians) of the analytic signal. | series |
| `hilbert_transform` | `(x: series) -> series` | Hilbert transform H[x] of a real series (the imaginary part of the analytic signal). | series |
| `phase_unwrap` | `(phase: series) -> series` | Unwrap a radian phase series: correct jumps larger than pi by multiples of 2 pi (numpy unwrap). | series |

### signal/iir

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `butter_band_sos` | `(order: int, low: float, high: float, fs: float = 2.0, btype: text = "bandpass") -> matrix` | Butterworth band-pass / band-stop filter as second-order sections (scipy butter, sos). | pure |
| `butter_sos` | `(order: int, cutoff: float, fs: float = 2.0, btype: text = "lowpass") -> matrix` | Butterworth low-pass / high-pass filter as second-order sections (scipy butter, sos). | pure |
| `cheby1_band_sos` | `(order: int, ripple_db: float, low: float, high: float, fs: float = 2.0, btype: text = "bandpass") -> matrix` | Chebyshev type I band-pass / band-stop as second-order sections. | pure |
| `cheby1_sos` | `(order: int, ripple_db: float, cutoff: float, fs: float = 2.0, btype: text = "lowpass") -> matrix` | Chebyshev type I low-pass / high-pass (equiripple pass band) as second-order sections. | pure |
| `cheby2_band_sos` | `(order: int, atten_db: float, low: float, high: float, fs: float = 2.0, btype: text = "bandpass") -> matrix` | Chebyshev type II band-pass / band-stop as second-order sections. | pure |
| `cheby2_sos` | `(order: int, atten_db: float, cutoff: float, fs: float = 2.0, btype: text = "lowpass") -> matrix` | Chebyshev type II low-pass / high-pass (equiripple stop band) as second-order sections. | pure |
| `sos_to_tf` | `(sos: matrix) -> (b: series, a: series)` | Convert second-order sections to one transfer function (b, a) by polynomial multiplication. | series |

### signal/peaks

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `find_peaks` | `(x: series, min_height: float = -1.0e300, min_distance: int = 1, min_prominence: float = 0.0) -> ints` | Indices (0-based) of local maxima with height, distance and prominence filters (scipy find_peaks). | series |
| `find_valleys` | `(x: series, min_depth: float = 0.0, min_distance: int = 1) -> ints` | Indices of local minima (peaks of -x) with optional depth (prominence) and distance filters. | series |
| `peak_prominences` | `(x: series, peaks: ints) -> (prominences: series, left_bases: ints, right_bases: ints)` | Prominence of each listed peak plus its left and right base indices (scipy peak_prominences). | series |
| `peak_widths` | `(x: series, peaks: ints, rel_height: float = 0.5) -> (widths: series, heights: series, left_ips: series, right_ips: series)` | Width of each listed peak at rel_height of its prominence below the top (scipy peak_widths). | series |
| `sign_change_indices` | `(x: series) -> ints` | Indices i where the sign changes between x[i-1] and x[i] (zero counts as non-negative). | series |
| `zero_crossing_rate` | `(x: series) -> float` | Fraction of consecutive sample pairs whose sign changes: crossings / (n - 1). | series |

### signal/resample

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `decimate` | `(x: series, q: int) -> series` | Downsample by an integer factor q after an order-8 Chebyshev-I anti-alias filter (scipy decimate). | series |
| `downsample` | `(x: series, q: int, offset: int = 0) -> series` | Keep every q-th sample starting at offset (no filtering; may alias). | series |
| `envelope_peak` | `(x: series, window: int) -> series` | Trailing peak envelope max(\|x\|) over the last window samples (shorter at the start). | series |
| `envelope_rms` | `(x: series, window: int) -> series` | Trailing RMS envelope sqrt(mean(x^2)) over the last window samples (shorter at the start). | series |
| `resample_linear` | `(x: series, m: int) -> series` | Linear interpolation onto m equally spaced points spanning the same interval (ends kept). | series |
| `upsample_zeros` | `(x: series, q: int) -> series` | Zero stuffing: insert q - 1 zeros after every sample (length n * q). | series |

### signal/response

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `freqz` | `(b: series, a: series, n: int = 512) -> (w: series, re: series, im: series)` | Frequency response H(e^jw) of b / a at n points w = pi k / n (scipy freqz); returns (w, re, im). | series |
| `freqz_magnitude` | `(b: series, a: series, n: int = 512) -> series` | Magnitude \|H\| of the frequency response of b / a on w = pi k / n. | series |
| `freqz_phase` | `(b: series, a: series, n: int = 512) -> series` | Phase angle (radians, principal value) of the frequency response of b / a on w = pi k / n. | series |
| `group_delay` | `(b: series, a: series, n: int = 512) -> series` | Group delay in samples of b / a on w = pi k / n (scipy group_delay). | series |
| `sos_freqz_magnitude` | `(sos: matrix, n: int = 512) -> series` | Magnitude of the frequency response of a second-order-section cascade on w = pi k / n. | series |

### signal/smoothing

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `gaussian_smooth` | `(x: series, sigma: float, truncate: float = 4.0) -> series` | Gaussian smoothing with standard deviation sigma samples; edges replicate (scipy gaussian_filter1d). | series |
| `matched_filter` | `(x: series, tmpl: series) -> series` | Matched filter: correlation of x with the unit-energy template, n - m + 1 values. | series |
| `median_filter` | `(x: series, window: int) -> series` | Sliding median over window samples; edges replicate the end values (scipy ndimage, mode nearest). | series |
| `wiener_filter` | `(x: series, window: int, noise: float = -1.0) -> series` | Adaptive Wiener noise filter over an odd window of samples (scipy wiener). | series |

### signal/transforms

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `czt` | `(re: series, im: series, m: int, w_re: float, w_im: float, a_re: float, a_im: float) -> (re: series, im: series)` | Chirp-z transform on a spiral contour; returns (re, im) of m points. | series |
| `dct` | `(x: series, type: int = 2, ortho: bool = false) -> series` | Discrete cosine transform, types 1-4 (type 2 by default), optional orthonormal scaling. | series |
| `dst` | `(x: series, type: int = 2, ortho: bool = false) -> series` | Discrete sine transform, types 1-4 (type 2 by default), optional orthonormal scaling. | series |
| `goertzel` | `(x: series, k: float) -> (re: float, im: float)` | Single-bin DFT X(k) by the Goertzel recurrence (fractional bin index allowed); returns (re, im). | series |
| `goertzel_power` | `(x: series, freq: float, fs: float) -> float` | Power \|X(f)\|^2 of a series at frequency f (Hz) for sampling rate fs, via Goertzel. | series |
| `idct` | `(x: series, type: int = 2, ortho: bool = false) -> series` | Inverse DCT (scipy idct): idct(dct(x, t), t) returns x. | series |
| `idst` | `(x: series, type: int = 2, ortho: bool = false) -> series` | Inverse DST (scipy idst): idst(dst(x, t), t) returns x. | series |
| `zoom_fft` | `(x: series, m: int, f0: float, f1: float, fs: float) -> (re: series, im: series)` | DFT sampled on m equally spaced frequencies in [f0, f1) Hz (zoom FFT); returns (re, im). | series |

### signal/windows

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `apply_window` | `(x: series, name: text, symmetric: bool = false) -> series` | Multiply a series by a named window of the same length (periodic form by default). | series |
| `bartlett_window` | `(n: int, symmetric: bool = true) -> series` | Bartlett (triangular with zero ends) window of n points. | pure |
| `blackman_harris_window` | `(n: int, symmetric: bool = true) -> series` | Blackman-Harris 4-term window of n points (about -92 dB sidelobes). | pure |
| `blackman_window` | `(n: int, symmetric: bool = true) -> series` | Blackman window of n points (3-term cosine). | pure |
| `bohman_window` | `(n: int, symmetric: bool = true) -> series` | Bohman window of n points. | pure |
| `cosine_window` | `(n: int, symmetric: bool = true) -> series` | Cosine (sine) window of n points. | pure |
| `flattop_window` | `(n: int, symmetric: bool = true) -> series` | Flat-top window of n points (accurate amplitude, wide main lobe). | pure |
| `gaussian_window` | `(n: int, std_dev: float, symmetric: bool = true) -> series` | Gaussian window of n points with standard deviation std_dev in samples. | pure |
| `hamming_window` | `(n: int, symmetric: bool = true) -> series` | Hamming window of n points (0.54 - 0.46 cos). | pure |
| `hann_window` | `(n: int, symmetric: bool = true) -> series` | Hann (raised cosine) window of n points. | pure |
| `kaiser_window` | `(n: int, beta: float, symmetric: bool = true) -> series` | Kaiser window of n points; beta sets the sidelobe / main-lobe trade-off. | pure |
| `lanczos_window` | `(n: int, symmetric: bool = true) -> series` | Lanczos (sinc) window of n points. | pure |
| `nuttall_window` | `(n: int, symmetric: bool = true) -> series` | Nuttall 4-term minimum-sidelobe window of n points. | pure |
| `parzen_window` | `(n: int, symmetric: bool = true) -> series` | Parzen (de la Vallee Poussin) window of n points. | pure |
| `rectangular_window` | `(n: int, symmetric: bool = true) -> series` | Rectangular (boxcar) window of n points: all ones. | pure |
| `triangular_window` | `(n: int, symmetric: bool = true) -> series` | Triangular window of n points whose ends are not zero. | pure |
| `tukey_window` | `(n: int, alpha: float = 0.5, symmetric: bool = true) -> series` | Tukey (tapered cosine) window; alpha is the tapered fraction (0 = rectangular, 1 = Hann). | pure |
| `window_coherent_gain` | `(w: series) -> float` | Coherent gain mean(w) of a window (amplitude scaling of a tone centred in a bin). | series |
| `window_enbw` | `(w: series) -> float` | Equivalent noise bandwidth of a window in FFT bins: N sum(w^2) / (sum w)^2. | series |
| `window_function` | `(name: text, n: int, symmetric: bool = true) -> series` | Window by name: hann, hamming, blackman, ..., "kaiser(8.6)", "gaussian(3)", "tukey(0.3)". | pure |

## special

### special/combinatorics

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `binomial_coefficient` <br>*also n_choose_k, choose, ncr, binom* | `(n: float, k: float) -> float` | Binomial coefficient C(n, k) for real n and k. | pure |
| `log_binomial_coefficient` <br>*also log_choose* | `(n: float, k: float) -> float` | Natural log of C(n, k) without overflow. | pure |
| `stirling_approx` <br>*also stirling_factorial* | `(n: float) -> float` | Stirling approximation of n! with the 1/(12n) correction. | pure |

### special/error

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `dawson` <br>*also dawsn* | `(x: float) -> float` | Dawson integral F(x) = exp(-x^2) * integral of exp(t^2) from 0 to x. | pure |
| `erf` | `(x: float) -> float` | Error function erf(x). | pure |
| `erfc` | `(x: float) -> float` | Complementary error function 1 - erf(x), accurate in the tail. | pure |
| `erfcinv` <br>*also inverse_erfc* | `(q: float) -> float` | Inverse complementary error function: the x with erfc(x) = q. | pure |
| `erfcx` | `(x: float) -> float` | Scaled complementary error function exp(x^2) erfc(x). | pure |
| `erfi` | `(x: float) -> float` | Imaginary error function erfi(x) = -i erf(i x). | pure |
| `erfinv` <br>*also inverse_erf* | `(y: float) -> float` | Inverse error function: the x with erf(x) = y. | pure |

### special/gamma

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `beta_function` <br>*also euler_beta* | `(a: float, b: float) -> float` | Euler beta function B(a, b) = Gamma(a) Gamma(b) / Gamma(a + b). | pure |
| `digamma` <br>*also psi* | `(x: float) -> float` | Digamma function, the derivative of ln Gamma. | pure |
| `gamma` | `(x: float) -> float` | Gamma function, the continuous factorial: gamma(n) = (n-1)!. | pure |
| `gamma_sign` <br>*also gammasgn* | `(x: float) -> float` | Sign (+1 or -1) of the gamma function at x. | pure |
| `log_beta` <br>*also betaln, ln_beta* | `(a: float, b: float) -> float` | Natural log of the beta function ln B(a, b). | pure |
| `log_factorial` | `(n: float) -> float` | Natural log of n! for real n > -1. | pure |
| `log_gamma` <br>*also lgamma, gammaln, ln_gamma* | `(x: float) -> float` | Natural log of the absolute value of the gamma function. | pure |
| `log_multivariate_gamma` <br>*also multigammaln* | `(a: float, d: int) -> float` | Log of the multivariate gamma function of dimension d. | pure |
| `pochhammer` <br>*also rising_factorial, poch* | `(x: float, n: float) -> float` | Pochhammer rising factorial (x)_n = Gamma(x + n) / Gamma(x). | pure |
| `rgamma` <br>*also reciprocal_gamma* | `(x: float) -> float` | Reciprocal gamma function 1/Gamma(x). | pure |
| `trigamma` <br>*also psi1* | `(x: float) -> float` | Trigamma function, the second derivative of ln Gamma. | pure |

### special/incomplete

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `beta_inc` <br>*also betainc, regularized_beta* | `(a: float, b: float, x: float) -> float` | Regularised incomplete beta function I_x(a, b). | pure |
| `beta_inc_c` <br>*also betaincc* | `(a: float, b: float, x: float) -> float` | Complement 1 - I_x(a, b), accurate in the upper tail. | pure |
| `beta_inc_inv` <br>*also betaincinv* | `(a: float, b: float, p: float) -> float` | Inverse of I_x(a, b) in x: the x with I_x(a, b) = p. | pure |
| `beta_incomplete` | `(a: float, b: float, x: float) -> float` | Non-regularised incomplete beta function B(x; a, b). | pure |
| `gamma_lower` | `(a: float, x: float) -> float` | Non-regularised lower incomplete gamma function gamma(a, x). | pure |
| `gamma_p` <br>*also gammainc, regularized_gamma_p* | `(a: float, x: float) -> float` | Regularised lower incomplete gamma function P(a, x). | pure |
| `gamma_p_inv` <br>*also gammaincinv* | `(a: float, p: float) -> float` | Inverse of P(a, x) in x: the x with P(a, x) = p. | pure |
| `gamma_q` <br>*also gammaincc, regularized_gamma_q* | `(a: float, x: float) -> float` | Regularised upper incomplete gamma function Q(a, x) = 1 - P(a, x). | pure |
| `gamma_q_inv` <br>*also gammainccinv* | `(a: float, q: float) -> float` | Inverse of Q(a, x) in x: the x with Q(a, x) = q. | pure |
| `gamma_upper` | `(a: float, x: float) -> float` | Non-regularised upper incomplete gamma function Gamma(a, x). | pure |

### special/lambert

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `lambert_w` <br>*also productlog, lambert_w0* | `(x: float) -> float` | Lambert W function, principal branch W0: the w with w e^w = x. | pure |
| `lambert_w_m1` <br>*also lambert_wm1* | `(x: float) -> float` | Lambert W function, lower branch W-1 on [-1/e, 0). | pure |

### special/misc

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `owens_t` | `(h: float, a: float) -> float` | Owen's T function T(h, a), a bivariate normal probability helper. | pure |

### special/softmax

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `log_softmax` | `(xs: series) -> series` | Log of the softmax: x_i - logsumexp(x). | series |
| `logsumexp` <br>*also log_sum_exp, lse* | `(xs: series) -> float` | Numerically stable log(sum(exp(x))). | series |
| `softmax` | `(xs: series) -> series` | Softmax: exp(x_i) / sum(exp(x)) for every element. | series |

## statistics

### statistics/association

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `chatterjee_xi` <br>*also xi_correlation* | `(xs: series, ys: series) -> float` | Chatterjee's xi: asymmetric rank correlation for any functional relation. | series |
| `contingency_coefficient` <br>*also pearson_contingency* | `(table: matrix) -> float` | Pearson's contingency coefficient sqrt(chi2 / (chi2 + n)). | series |
| `cramers_v` <br>*also cramer_v* | `(table: matrix) -> float` | Cramer's V association between two categorical variables from a count table. | series |
| `cramers_v_corrected` | `(table: matrix) -> float` | Bias-corrected Cramer's V (Bergsma-Wicher). | series |
| `cronbach_alpha` <br>*also cronbach* | `(items: matrix) -> float` | Cronbach's alpha: internal consistency (reliability) of a set of items. | series |
| `distance_correlation` <br>*also dcor* | `(xs: series, ys: series) -> float` | Distance correlation between 0 and 1 (0 means independent). | series |
| `distance_covariance` <br>*also dcov* | `(xs: series, ys: series) -> float` | Distance covariance of two series (zero only for independence). | series |
| `kendall_w` | `(ratings: matrix) -> float` | Kendall's coefficient of concordance W among several raters. | series |
| `log_odds_ratio` | `(a: float, b: float, c: float, d: float) -> float` | Natural log of the odds ratio of a 2x2 table. | pure |
| `mutual_information` | `(xs: series, ys: series, bins: int = 10, base: float = 2.0) -> float` | Mutual information between two series from an equal-width 2D histogram. | series |
| `normalized_mutual_information` | `(xs: series, ys: series, bins: int = 10) -> float` | Mutual information scaled to [0, 1] by the mean of the two entropies. | series |
| `odds_ratio` | `(a: float, b: float, c: float, d: float) -> float` | Odds ratio ad / bc of a 2x2 table. | pure |
| `phi_coefficient` <br>*also matthews_correlation, mcc_2x2* | `(a: float, b: float, c: float, d: float) -> float` | Phi coefficient of a 2x2 table [[a, b], [c, d]] (Pearson r for two binary variables). | pure |
| `rank_biserial` <br>*also cliffs_delta* | `(a: series, b: series) -> float` | Rank-biserial correlation between two independent groups. | series |
| `yule_q` | `(a: float, b: float, c: float, d: float) -> float` | Yule's Q of a 2x2 table: (ad - bc) / (ad + bc). | pure |
| `yule_y` | `(a: float, b: float, c: float, d: float) -> float` | Yule's Y (coefficient of colligation) of a 2x2 table. | pure |

### statistics/correlation

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `adjusted_correlation` | `(r: float, n: int) -> float` | Olkin-Pratt style bias-adjusted correlation. | pure |
| `biweight_midcorrelation` <br>*also bicor* | `(xs: series, ys: series) -> float` | Biweight midcorrelation: a correlation resistant to outliers. | series |
| `blomqvist_beta` | `(xs: series, ys: series) -> float` | Blomqvist's beta (medial correlation): sign agreement around the medians. | series |
| `corr` <br>*also correlation, pearson, pearson_r* | `(xs: series, ys: series) -> float` | Pearson correlation coefficient between two series. | series |
| `fisher_z` <br>*also fisher_transform* | `(r: float) -> float` | Fisher z-transform of a correlation: atanh(r). | pure |
| `fisher_z_inverse` <br>*also inverse_fisher_z* | `(z: float) -> float` | Inverse Fisher transform: tanh(z), back to a correlation. | pure |
| `gaussian_rank_correlation` <br>*also normal_scores_correlation* | `(xs: series, ys: series) -> float` | Correlation of the normal scores (van der Waerden) of two series. | series |
| `goodman_kruskal_gamma` <br>*also gk_gamma* | `(xs: series, ys: series) -> float` | Goodman-Kruskal gamma: (C - D) / (C + D), ignoring ties. | series |
| `kendall_tau_a` | `(xs: series, ys: series) -> float` | Kendall tau-a: (concordant - discordant) / all pairs. | series |
| `kendall_tau_b` <br>*also kendall_tau, kendall* | `(xs: series, ys: series) -> float` | Kendall tau-b rank correlation (corrected for ties). | series |
| `kendall_tau_c` | `(xs: series, ys: series) -> float` | Kendall tau-c (Stuart's tau-c) for rectangular tables of ordinal data. | series |
| `lin_concordance` <br>*also concordance_correlation, lins_ccc* | `(xs: series, ys: series) -> float` | Lin's concordance correlation coefficient: agreement of two measurements. | series |
| `partial_correlation` | `(xs: series, ys: series, zs: series) -> float` | Correlation of x and y after removing the linear effect of z. | series |
| `point_biserial` <br>*also point_biserial_correlation* | `(flags: series, values: series) -> float` | Point-biserial correlation between a 0/1 variable and a numeric one. | series |
| `semipartial_correlation` <br>*also part_correlation* | `(xs: series, ys: series, zs: series) -> float` | Correlation of y with the part of x not explained by z (part correlation). | series |
| `somers_d` | `(xs: series, ys: series) -> float` | Somers' D of y given x: (C - D) / pairs not tied in x. | series |
| `spearman` <br>*also spearman_rho, spearman_correlation* | `(xs: series, ys: series) -> float` | Spearman rank correlation. | series |
| `weighted_correlation` | `(xs: series, ys: series, ws: series) -> float` | Pearson correlation with non-negative weights. | series |
| `winsorized_correlation` | `(xs: series, ys: series, proportion: float = 0.1) -> float` | Pearson correlation after winsorizing both series. | series |

### statistics/covariance

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `correlation_matrix` <br>*also corr_matrix, corrcoef* | `(data: matrix) -> matrix` | Pearson correlation matrix of the columns of a data matrix. | series |
| `covariance` <br>*also cov, sample_covariance* | `(xs: series, ys: series) -> float` | Sample covariance of two series (divides by n - 1). | series |
| `covariance_matrix` <br>*also cov_matrix, variance_covariance_matrix* | `(data: matrix, ddof: int = 1) -> matrix` | Covariance matrix of the columns of a data matrix. | series |
| `covariance_pop` <br>*also cov_pop, population_covariance* | `(xs: series, ys: series) -> float` | Population covariance of two series (divides by n). | series |
| `covariance_to_correlation` <br>*also cov2cor* | `(cov: matrix) -> matrix` | Convert a covariance matrix into a correlation matrix. | series |
| `ewma_covariance_matrix` <br>*also riskmetrics_covariance* | `(data: matrix, decay: float = 0.94) -> matrix` | Exponentially weighted covariance matrix (RiskMetrics style). | series |
| `kendall_matrix` <br>*also kendall_corr_matrix* | `(data: matrix) -> matrix` | Kendall tau-b matrix of the columns. | series |
| `ledoit_wolf_covariance` | `(data: matrix) -> matrix` | Ledoit-Wolf shrunk covariance matrix (well conditioned estimate). | series |
| `ledoit_wolf_shrinkage` | `(data: matrix) -> float` | Ledoit-Wolf shrinkage intensity (0 to 1) for the sample covariance matrix. | series |
| `oas_covariance` | `(data: matrix) -> matrix` | OAS shrunk covariance matrix. | series |
| `oas_shrinkage` | `(data: matrix) -> float` | Oracle approximating shrinkage (OAS) intensity for the covariance matrix. | series |
| `spearman_matrix` <br>*also spearman_corr_matrix* | `(data: matrix) -> matrix` | Spearman rank correlation matrix of the columns. | series |
| `weighted_covariance` | `(xs: series, ys: series, ws: series) -> float` | Covariance with non-negative reliability weights. | series |

### statistics/cumulative

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `cum_abs_sum` <br>*also running_abs_sum* | `(x: float) -> float` | Running sum of the absolute values of x. | stream |
| `cum_argmax` <br>*also running_argmax* | `(x: float) -> float` | Row number (0-based) where the running maximum was first reached. | stream |
| `cum_argmin` <br>*also running_argmin* | `(x: float) -> float` | Row number (0-based) where the running minimum was first reached. | stream |
| `cum_count` <br>*also running_count, expanding_count* | `(x: float) -> float` | Number of valid (non-NaN) values seen so far. | stream |
| `cum_count_if` <br>*also running_count_if* | `(cond: bool) -> float` | Number of rows so far where a condition was true. | stream |
| `cum_first` <br>*also anchor* | `(x: float) -> float` | The first valid value of x, repeated on every row (an anchor). | stream |
| `cum_max` <br>*also cummax, running_max, expanding_max* | `(x: float) -> float` | Highest value seen so far (running maximum). | stream |
| `cum_mean` <br>*also running_mean, expanding_mean, cumulative_average* | `(x: float) -> float` | Average of all values since the first row. | stream |
| `cum_min` <br>*also cummin, running_min, expanding_min* | `(x: float) -> float` | Lowest value seen so far (running minimum). | stream |
| `cum_prod` <br>*also cumprod, running_product* | `(x: float) -> float` | Running product of x since the first row. | stream |
| `cum_range` <br>*also running_range, expanding_range* | `(x: float) -> float` | Distance between the highest and lowest value so far. | stream |
| `cum_std` <br>*also running_stdev, expanding_std* | `(x: float, ddof: int = 1) -> float` | Standard deviation of all values since the first row. | stream |
| `cum_sum` <br>*also cumsum, running_sum* | `(x: float) -> float` | Running total of x since the first row. | stream |
| `cum_sum_if` <br>*also running_sum_if* | `(x: float, cond: bool) -> float` | Running sum of x over the rows where a condition is true. | stream |
| `cum_sum_sq` <br>*also running_sum_squares* | `(x: float) -> float` | Running sum of the squares of x. | stream |
| `cum_var` <br>*also running_variance, expanding_var* | `(x: float, ddof: int = 1) -> float` | Variance of all values since the first row. | stream |

### statistics/descriptive

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `central_moment` | `(xs: series, k: int) -> float` | k-th central moment (1/n) sum (x - mean)^k. | series |
| `coefficient_of_variation` <br>*also cv, relative_stdev* | `(xs: series, ddof: int = 1) -> float` | Standard deviation divided by the mean. | series |
| `contraharmonic_mean` | `(xs: series) -> float` | Sum of squares divided by the sum. | series |
| `count_missing` <br>*also count_nan, nan_count, missing_count* | `(xs: series) -> int` | Number of missing (NaN) values. | series |
| `count_unique` <br>*also distinct_count* | `(xs: series) -> int` | Number of distinct non-missing values. | series |
| `count_valid` <br>*also count_non_nan, valid_count, n_valid* | `(xs: series) -> int` | Number of non-missing (non-NaN) values. | series |
| `cross_entropy` | `(p: series, q: series, base: float = 2.0) -> float` | Cross entropy H(p, q) of q relative to p. | series |
| `cubic_mean` | `(xs: series) -> float` | Cube root of the mean of cubes. | series |
| `deciles` | `(xs: series, method: int = 7) -> series` | The nine decile cut points (10th to 90th percentile). | series |
| `entropy` | `(counts: series, base: float = 2.0) -> float` | Shannon entropy of a distribution given as counts. | series |
| `entropy_samples` | `(xs: series, bins: int = 10, base: float = 2.0) -> float` | Entropy of continuous samples via an equal-width histogram. | series |
| `entropy_values` | `(xs: series, base: float = 2.0) -> float` | Entropy of the empirical distribution of distinct values. | series |
| `five_number_summary` | `(xs: series, method: int = 7) -> (min: float, q1: float, median: float, q3: float, max: float)` | Minimum, quartiles and maximum (Tukey). | series |
| `geometric_mean` <br>*also gmean* | `(xs: series) -> float` | Geometric mean: n-th root of the product. | series |
| `geometric_stdev` <br>*also gstd, geometric_sd* | `(xs: series) -> float` | Geometric standard deviation exp(sd(ln x)). | series |
| `harmonic_mean` <br>*also hmean* | `(xs: series) -> float` | Harmonic mean: n divided by the sum of reciprocals. | series |
| `index_of_dispersion` <br>*also fano_factor, variance_to_mean_ratio* | `(xs: series) -> float` | Variance divided by the mean (Fano factor). | series |
| `interquartile_mean` <br>*also iqm, midmean* | `(xs: series) -> float` | Mean of the values between Q1 and Q3. | series |
| `iqr` <br>*also interquartile_range* | `(xs: series, method: int = 7) -> float` | Interquartile range Q3 - Q1. | series |
| `js_divergence` | `(p: series, q: series, base: float = 2.0) -> float` | Jensen-Shannon divergence (symmetric, bounded). | series |
| `kl_divergence` | `(p: series, q: series, base: float = 2.0) -> float` | Kullback-Leibler divergence D(p \|\| q). | series |
| `kurtosis` <br>*also kurt, excess_kurtosis* | `(xs: series) -> float` | Sample excess kurtosis (adjusted G2). | series |
| `kurtosis_biased` | `(xs: series) -> float` | Moment excess kurtosis g2 = m4/m2^2 - 3. | series |
| `kurtosis_pearson` | `(xs: series) -> float` | Pearson kurtosis m4/m2^2 (normal = 3). | series |
| `l_kurtosis` | `(xs: series) -> float` | L-kurtosis tau4 = l4 / l2. | series |
| `l_moment` | `(xs: series, r: int) -> float` | Sample L-moment of order r (1 to 4). | series |
| `l_skewness` | `(xs: series) -> float` | L-skewness tau3 = l3 / l2. | series |
| `lehmer_mean` | `(xs: series, p: float) -> float` | Lehmer mean sum(x^p) / sum(x^(p-1)). | series |
| `max` | `(xs: series) -> float` | Largest non-missing value of a series. | series |
| `mean` <br>*also average, arithmetic_mean* | `(xs: series) -> float` | Arithmetic mean of the non-missing values. | series |
| `mean_absolute_deviation` <br>*also mean_abs_dev, avedev* | `(xs: series) -> float` | Mean absolute deviation about the mean. | series |
| `mean_deviation_from_median` | `(xs: series) -> float` | Mean absolute deviation about the median. | series |
| `mean_square` | `(xs: series) -> float` | Mean of the squared values. | series |
| `median` | `(xs: series) -> float` | Middle value of the sorted non-missing values. | series |
| `median_high` | `(xs: series) -> float` | Upper of the two middle values for even counts. | series |
| `median_low` | `(xs: series) -> float` | Lower of the two middle values for even counts. | series |
| `midrange` | `(xs: series) -> float` | Average of the smallest and largest value. | series |
| `min` | `(xs: series) -> float` | Smallest non-missing value of a series. | series |
| `mode` | `(xs: series) -> float` | Most frequent value (smallest one when several tie). | series |
| `mode_count` | `(xs: series) -> int` | Frequency of the most common value. | series |
| `multimode` | `(xs: series) -> series` | All most-frequent values in ascending order. | series |
| `percentile` | `(xs: series, p: float, method: int = 7) -> float` | Sample percentile for p in [0, 100]. | series |
| `percentiles` | `(xs: series, ps: series, method: int = 7) -> series` | Several percentiles with one sort. | series |
| `power_mean` <br>*also generalized_mean, holder_mean, pmean* | `(xs: series, p: float) -> float` | Generalised (Holder) mean of order p. | series |
| `product` <br>*also prod* | `(xs: series) -> float` | Product of the non-missing values. | series |
| `quadratic_mean` <br>*also rms, root_mean_square* | `(xs: series) -> float` | Root mean square. | series |
| `quantile` | `(xs: series, q: float, method: int = 7) -> float` | Sample quantile for probability q in [0, 1]. | series |
| `quantiles` | `(xs: series, qs: series, method: int = 7) -> series` | Several quantiles with one sort. | series |
| `quartile_coefficient_of_dispersion` <br>*also qcd* | `(xs: series) -> float` | Robust relative spread (Q3 - Q1) / (Q3 + Q1). | series |
| `quartiles` | `(xs: series, method: int = 7) -> (q1: float, q2: float, q3: float)` | Lower quartile, median and upper quartile. | series |
| `quintiles` | `(xs: series, method: int = 7) -> series` | The four quintile cut points (20th to 80th percentile). | series |
| `raw_moment` | `(xs: series, k: int) -> float` | k-th raw moment (1/n) sum x^k. | series |
| `renyi_entropy` | `(counts: series, alpha: float, base: float = 2.0) -> float` | Renyi entropy of order alpha. | series |
| `se_correlation` | `(r: float, n: int) -> float` | Standard error of a Pearson correlation coefficient. | pure |
| `se_kurtosis` | `(n: int) -> float` | Standard error of sample excess kurtosis under normality. | pure |
| `se_median` | `(xs: series) -> float` | Asymptotic standard error of the median (normal data). | series |
| `se_proportion` | `(p: float, n: int) -> float` | Standard error of a sample proportion. | pure |
| `se_skewness` | `(n: int) -> float` | Standard error of sample skewness under normality. | pure |
| `se_stdev` | `(s: float, n: int) -> float` | Approximate standard error of a standard deviation (normal data). | pure |
| `sem` <br>*also standard_error_of_mean* | `(xs: series) -> float` | Standard error of the mean. | series |
| `skewness` <br>*also skew, sample_skewness* | `(xs: series) -> float` | Sample skewness (adjusted Fisher-Pearson G1). | series |
| `skewness_biased` <br>*also skewness_pop* | `(xs: series) -> float` | Moment skewness g1 (no small-sample correction). | series |
| `standardized_moment` | `(xs: series, k: int) -> float` | k-th central moment divided by sigma^k. | series |
| `stdev` <br>*also std, sample_stdev, stddev* | `(xs: series) -> float` | Sample standard deviation (n-1 denominator). | series |
| `stdev_pop` <br>*also std_pop, population_stdev* | `(xs: series) -> float` | Population standard deviation (n denominator). | series |
| `sum` <br>*also total* | `(xs: series) -> float` | Sum of the non-missing values. | series |
| `sum_abs` | `(xs: series) -> float` | Sum of absolute values (L1 norm). | series |
| `sum_of_squares` | `(xs: series) -> float` | Sum of squared values. | series |
| `sum_squared_deviations` <br>*also css, ssd* | `(xs: series) -> float` | Sum of squared deviations from the mean. | series |
| `summary_stats` | `(xs: series) -> (n: int, mean: float, stdev: float, min: float, q1: float, median: float, q3: float, max: float)` | Count, mean, sd and five-number summary in one pass over a sorted copy. | series |
| `trimmed_mean` <br>*also trim_mean* | `(xs: series, proportion: float = 0.1) -> float` | Mean after cutting a share from both tails. | series |
| `trimmed_stdev` | `(xs: series, proportion: float = 0.1) -> float` | Sample standard deviation of the trimmed data. | series |
| `trimmed_variance` | `(xs: series, proportion: float = 0.1) -> float` | Sample variance of the trimmed data. | series |
| `truncated_mean` <br>*also tmean* | `(xs: series, lower: float, upper: float) -> float` | Mean of the values inside [lower, upper]. | series |
| `truncated_stdev` <br>*also tstd* | `(xs: series, lower: float, upper: float) -> float` | Sample standard deviation of the values inside [lower, upper]. | series |
| `truncated_variance` <br>*also tvar* | `(xs: series, lower: float, upper: float) -> float` | Sample variance of the values inside [lower, upper]. | series |
| `value_range` <br>*also ptp, peak_to_peak* | `(xs: series) -> float` | Largest minus smallest value. | series |
| `variance` <br>*also var, sample_variance* | `(xs: series) -> float` | Sample variance (n-1 denominator). | series |
| `variance_pop` <br>*also var_pop, population_variance* | `(xs: series) -> float` | Population variance (n denominator). | series |
| `weighted_mean` <br>*also wmean, weighted_average* | `(xs: series, ws: series) -> float` | Mean weighted by non-negative weights. | series |
| `weighted_median` <br>*also wmedian* | `(xs: series, ws: series) -> float` | Weighted median (lower weighted median). | series |
| `weighted_quantile` | `(xs: series, ws: series, q: float) -> float` | Weighted quantile (inverted CDF). | series |
| `weighted_stdev` <br>*also wstdev, wstd* | `(xs: series, ws: series, unbiased: bool = true) -> float` | Weighted standard deviation. | series |
| `weighted_variance` <br>*also wvar* | `(xs: series, ws: series, unbiased: bool = true) -> float` | Weighted variance with reliability weights. | series |
| `winsorized_mean` <br>*also winsor_mean* | `(xs: series, proportion: float = 0.1) -> float` | Mean after clamping a share of each tail. | series |
| `winsorized_stdev` | `(xs: series, proportion: float = 0.1) -> float` | Sample standard deviation of the winsorized data. | series |
| `winsorized_variance` | `(xs: series, proportion: float = 0.1) -> float` | Sample variance of the winsorized data. | series |

### statistics/effect

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `anova_power` | `(f: float, n_total: float, groups: int, alpha: float = 0.05) -> float` | Power of a one-way ANOVA F test with Cohen's f, total sample size and group count. | pure |
| `benjamini_hochberg` <br>*also fdr_bh, bh_adjust* | `(ps: series) -> series` | Benjamini-Hochberg adjusted p-values (false discovery rate). | series |
| `benjamini_yekutieli` <br>*also fdr_by* | `(ps: series) -> series` | Benjamini-Yekutieli adjusted p-values (FDR under arbitrary dependence). | series |
| `bonferroni` <br>*also p_adjust_bonferroni* | `(ps: series) -> series` | Bonferroni-adjusted p-values (multiply by the number of tests). | series |
| `chisq_power` | `(w: float, n: float, df: int, alpha: float = 0.05) -> float` | Power of a chi-square test (goodness of fit or independence) with Cohen's w. | pure |
| `cohens_d` <br>*also cohen_d* | `(a: series, b: series) -> float` | Cohen's d: standardised difference between two group means (pooled standard deviation). | series |
| `cohens_d_1samp` | `(xs: series, mu: float = 0.0) -> float` | Cohen's d for one sample: (mean - mu) / sample standard deviation. | series |
| `cohens_d_ci` | `(d: float, n1: int, n2: int, confidence: float = 0.95) -> (lower: float, upper: float)` | Exact confidence interval for Cohen's d (noncentral t inversion). | pure |
| `cohens_d_paired` | `(a: series, b: series) -> float` | Cohen's d for paired data (d_z): mean difference over the standard deviation of the differences. | series |
| `cohens_d_stats` | `(mean1: float, sd1: float, n1: int, mean2: float, sd2: float, n2: int) -> float` | Cohen's d from summary statistics (means, standard deviations, sizes). | pure |
| `cohens_f` | `(eta_squared: float) -> float` | Cohen's f effect size from eta squared (input of anova_power). | pure |
| `cohens_h` | `(p1: float, p2: float) -> float` | Cohen's h: effect size for the difference of two proportions (arcsine transform). | pure |
| `corr_ci` | `(r: float, n: int, confidence: float = 0.95) -> (lower: float, upper: float)` | Fisher z confidence interval for a correlation coefficient. | pure |
| `epsilon_squared` | `(f: float, df_between: float, df_within: float) -> float` | Epsilon squared (adjusted R squared) effect size for a one-way ANOVA. | pure |
| `eta_squared` <br>*also eta_sq* | `(f: float, df_between: float, df_within: float) -> float` | Eta squared: share of the total variance explained by the factor in a one-way ANOVA. | pure |
| `glass_delta` | `(treatment: series, control: series) -> float` | Glass's delta: mean difference in units of the control group's standard deviation. | series |
| `hedges_g` | `(a: series, b: series) -> float` | Hedges' g: Cohen's d with the exact small-sample bias correction. | series |
| `hochberg` | `(ps: series) -> series` | Hochberg step-up adjusted p-values (FWER control for independent or positively dependent tests). | series |
| `holm` <br>*also holm_bonferroni* | `(ps: series) -> series` | Holm step-down adjusted p-values (uniformly more powerful than Bonferroni). | series |
| `holm_sidak` | `(ps: series) -> series` | Holm step-down adjusted p-values with Sidak weights. | series |
| `mean_ci_stats` | `(mean: float, sd: float, n: int, confidence: float = 0.95) -> (mean: float, lower: float, upper: float)` | t confidence interval for a mean from summary statistics. | pure |
| `mean_ci_t` <br>*also ci_mean* | `(xs: series, confidence: float = 0.95) -> (mean: float, lower: float, upper: float)` | Student t confidence interval for a mean (mean, lower, upper). | series |
| `mean_ci_z` | `(xs: series, sigma: float, confidence: float = 0.95) -> (mean: float, lower: float, upper: float)` | z confidence interval for a mean when the population standard deviation is known. | series |
| `mean_diff_ci` | `(a: series, b: series, confidence: float = 0.95, equal_var: bool = false) -> (diff: float, lower: float, upper: float)` | Confidence interval for the difference of two means a - b (Welch or pooled). | series |
| `odds_ratio_ci` | `(a: int, b: int, c: int, d: int, confidence: float = 0.95) -> (odds_ratio: float, lower: float, upper: float)` | Odds ratio of a 2x2 table with its Woolf (log-normal) confidence interval. | pure |
| `omega_squared` <br>*also omega_sq* | `(f: float, df_between: float, df_within: float) -> float` | Omega squared: less biased estimate of the variance share explained by the factor. | pure |
| `poisson_ci` | `(k: int, confidence: float = 0.95) -> (lower: float, upper: float)` | Exact (Garwood) confidence interval for a Poisson mean given k observed events. | pure |
| `prop_ci_agresti_coull` | `(k: int, n: int, confidence: float = 0.95) -> (lower: float, upper: float)` | Agresti-Coull confidence interval for a proportion (add z^2/2 successes). | pure |
| `prop_ci_clopper_pearson` <br>*also exact_binom_ci* | `(k: int, n: int, confidence: float = 0.95) -> (lower: float, upper: float)` | Clopper-Pearson (exact) confidence interval for a proportion. | pure |
| `prop_ci_jeffreys` | `(k: int, n: int, confidence: float = 0.95) -> (lower: float, upper: float)` | Jeffreys (Bayesian beta) confidence interval for a proportion. | pure |
| `prop_ci_wald` | `(k: int, n: int, confidence: float = 0.95) -> (lower: float, upper: float)` | Wald (normal approximation) confidence interval for a proportion. | pure |
| `prop_ci_wilson` <br>*also wilson_ci* | `(k: int, n: int, confidence: float = 0.95) -> (lower: float, upper: float)` | Wilson score confidence interval for a proportion. | pure |
| `prop_diff_ci` | `(x1: int, n1: int, x2: int, n2: int, confidence: float = 0.95, method: text = "newcombe") -> (diff: float, lower: float, upper: float)` | Confidence interval for the difference of two proportions p1 - p2. | pure |
| `prop_power_1samp` | `(p0: float, p1: float, n: float, alpha: float = 0.05, alternative: text = "two-sided") -> float` | Power of a one-sample proportion test (arcsine / Cohen's h approximation). | pure |
| `prop_power_2samp` | `(p1: float, p2: float, n1: float, alpha: float = 0.05, alternative: text = "two-sided", ratio: float = 1.0) -> float` | Power of a two-sample proportion test (Cohen's h approximation). | pure |
| `prop_samplesize_1samp` | `(p0: float, p1: float, power: float = 0.8, alpha: float = 0.05, alternative: text = "two-sided") -> float` | Sample size (fractional) for a one-sample proportion test to reach a target power. | pure |
| `prop_samplesize_2samp` | `(p1: float, p2: float, power: float = 0.8, alpha: float = 0.05, alternative: text = "two-sided", ratio: float = 1.0) -> float` | Per-group sample size (fractional) for a two-proportion test to reach a target power. | pure |
| `relative_risk` <br>*also risk_ratio* | `(a: int, b: int, c: int, d: int) -> float` | Relative risk (risk ratio) of a 2x2 table [[a, b], [c, d]]. | pure |
| `relative_risk_ci` | `(a: int, b: int, c: int, d: int, confidence: float = 0.95) -> (rr: float, lower: float, upper: float)` | Relative risk with its Katz log confidence interval. | pure |
| `samplesize_mean_ci` | `(sigma: float, margin: float, confidence: float = 0.95) -> float` | Observations needed to estimate a mean to within +- margin (known standard deviation). | pure |
| `samplesize_prop_ci` | `(p: float, margin: float, confidence: float = 0.95) -> float` | Observations needed to estimate a proportion to within +- margin (survey sample size). | pure |
| `sd_ci` | `(xs: series, confidence: float = 0.95) -> (sd: float, lower: float, upper: float)` | Chi-square confidence interval for a standard deviation. | series |
| `sidak` | `(ps: series) -> series` | Sidak-adjusted p-values: 1 - (1 - p)^m. | series |
| `ttest_power_1samp` <br>*also power_ttest_1samp* | `(d: float, n: float, alpha: float = 0.05, alternative: text = "two-sided") -> float` | Power of a one-sample (or paired) t test with effect size d and n observations. | pure |
| `ttest_power_2samp` <br>*also power_ttest_2samp* | `(d: float, n1: float, alpha: float = 0.05, alternative: text = "two-sided", ratio: float = 1.0) -> float` | Power of a two-sample (pooled) t test with effect size d and n1 observations in group 1. | pure |
| `ttest_samplesize_1samp` <br>*also samplesize_ttest_1samp* | `(d: float, power: float = 0.8, alpha: float = 0.05, alternative: text = "two-sided") -> float` | Sample size (fractional) for a one-sample or paired t test to reach a target power. | pure |
| `ttest_samplesize_2samp` <br>*also samplesize_ttest_2samp* | `(d: float, power: float = 0.8, alpha: float = 0.05, alternative: text = "two-sided", ratio: float = 1.0) -> float` | Per-group sample size (fractional) for a two-sample t test to reach a target power. | pure |
| `variance_ci` <br>*also chi_ci_variance* | `(xs: series, confidence: float = 0.95) -> (variance: float, lower: float, upper: float)` | Chi-square confidence interval for a variance (variance, lower, upper). | series |

### statistics/ewm

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `ema_std` | `(x: float, n: int) -> float` | Exponential moving standard deviation (alpha = 2/(n+1)). | stream |
| `ewm_corr` | `(x: float, y: float, alpha: float, adjust: bool = true) -> float` | Exponentially weighted correlation of x and y. | stream |
| `ewm_corr_span` | `(x: float, y: float, span: float, adjust: bool = true) -> float` | ewm_corr with alpha = 2 / (span + 1). | stream |
| `ewm_cov` | `(x: float, y: float, alpha: float, adjust: bool = true, bias: bool = false) -> float` | Exponentially weighted covariance of x and y. | stream |
| `ewm_cov_span` | `(x: float, y: float, span: float, adjust: bool = true, bias: bool = false) -> float` | ewm_cov with alpha = 2 / (span + 1). | stream |
| `ewm_mean` <br>*also ewma* | `(x: float, alpha: float, adjust: bool = true) -> float` | Exponentially weighted mean with smoothing factor alpha. | stream |
| `ewm_mean_span` | `(x: float, span: float, adjust: bool = true) -> float` | ewm_mean with alpha = 2 / (span + 1). | stream |
| `ewm_std` | `(x: float, alpha: float, adjust: bool = true, bias: bool = false) -> float` | Exponentially weighted standard deviation. | stream |
| `ewm_std_span` | `(x: float, span: float, adjust: bool = true, bias: bool = false) -> float` | ewm_std with alpha = 2 / (span + 1). | stream |
| `ewm_var` | `(x: float, alpha: float, adjust: bool = true, bias: bool = false) -> float` | Exponentially weighted variance. | stream |
| `ewm_var_span` | `(x: float, span: float, adjust: bool = true, bias: bool = false) -> float` | ewm_var with alpha = 2 / (span + 1). | stream |

### statistics/expanding

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `expanding_beta` | `(y: float, x: float, min_periods: int = 3) -> float` | Beta of y on x over all rows so far. | stream |
| `expanding_corr` | `(x: float, y: float, min_periods: int = 3) -> float` | Pearson correlation of x and y over all rows so far. | stream |
| `expanding_cov` | `(x: float, y: float, min_periods: int = 2) -> float` | Sample covariance of x and y over all rows so far. | stream |
| `expanding_kurt` | `(x: float, min_periods: int = 4, bias: bool = false) -> float` | Excess kurtosis of all values so far. | stream |
| `expanding_median` | `(x: float, min_periods: int = 1) -> float` | Median of all values so far. | stream |
| `expanding_pct_rank` | `(x: float, min_periods: int = 2) -> float` | Percentile rank (0..1] of the current value among all values so far. | stream |
| `expanding_quantile` | `(x: float, q: float, min_periods: int = 1) -> float` | q-quantile of all values so far. | stream |
| `expanding_skew` | `(x: float, min_periods: int = 3, bias: bool = false) -> float` | Skewness of all values so far. | stream |
| `expanding_zscore` | `(x: float, min_periods: int = 2) -> float` | Z-score of the current value against all values so far. | stream |

### statistics/inequality

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `atkinson` | `(xs: series, epsilon: float = 0.5) -> float` | Atkinson inequality index with aversion epsilon. | series |
| `concentration_ratio` <br>*also top_share* | `(xs: series, k: int = 4) -> float` | Share of the total held by the k largest values (CR_k). | series |
| `gini` <br>*also gini_coefficient* | `(xs: series, corrected: bool = false) -> float` | Gini coefficient of inequality (0 equal, 1 maximal). | series |
| `gini_mean_difference` | `(xs: series) -> float` | Mean absolute difference between all pairs (Gini mean difference). | series |
| `herfindahl_index` <br>*also hhi* | `(xs: series) -> float` | Herfindahl-Hirschman index: sum of squared shares. | series |
| `hoover_index` <br>*also robin_hood_index* | `(xs: series) -> float` | Hoover (Robin Hood) index: share to redistribute for equality. | series |
| `lorenz_curve` | `(xs: series) -> series` | Cumulative share of the total held by the poorest k of n, k = 0..n. | series |
| `palma_ratio` | `(xs: series) -> float` | Share of the top 10 percent divided by the share of the bottom 40 percent. | series |
| `quintile_share_ratio` <br>*also s80_s20* | `(xs: series) -> float` | S80/S20: top quintile share over bottom quintile share. | series |
| `theil_l` <br>*also mean_log_deviation* | `(xs: series) -> float` | Theil L (mean log deviation) inequality index. | series |
| `theil_t` <br>*also theil* | `(xs: series) -> float` | Theil T inequality index (entropy based). | series |

### statistics/outliers

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `dixon_q` | `(xs: series) -> float` | Dixon Q statistic: largest gap to a neighbour divided by the range. | series |
| `grubbs_statistic` | `(xs: series) -> float` | Grubbs statistic G = max \|x - mean\| / s. | series |
| `hampel_filter` | `(xs: series, half_window: int = 3, nsigma: float = 3.0) -> series` | Replace Hampel outliers with the local median. | series |
| `hampel_flags` | `(xs: series, half_window: int = 3, nsigma: float = 3.0) -> ints` | Hampel identifier: flag points far from their local median. | series |
| `iqr_outlier_count` | `(xs: series, k: float = 1.5) -> int` | Number of values outside the Tukey fences. | series |
| `iqr_outlier_flags` | `(xs: series, k: float = 1.5) -> ints` | 1 for values outside the Tukey fences, else 0. | series |
| `modified_zscore` | `(xs: series) -> series` | Iglewicz-Hoaglin modified z-score 0.6745 (x - median) / MAD. | series |
| `modified_zscore_flags` <br>*also mad_outlier_flags* | `(xs: series, threshold: float = 3.5) -> ints` | 1 where \|modified z-score\| exceeds the threshold, else 0. | series |
| `remove_outliers_iqr` | `(xs: series, k: float = 1.5) -> series` | Values inside the Tukey fences, original order kept. | series |
| `remove_outliers_zscore` | `(xs: series, threshold: float = 3.0) -> series` | Values within threshold standard deviations of the mean. | series |
| `tukey_fences` | `(xs: series, k: float = 1.5) -> (lower: float, upper: float)` | Tukey outlier fences Q1 - k IQR and Q3 + k IQR. | series |
| `zscore_outlier_flags` | `(xs: series, threshold: float = 3.0) -> ints` | 1 where \|z-score\| exceeds the threshold, else 0. | series |

### statistics/ranking

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bin_counts` | `(xs: series, bins: int = 10) -> ints` | Histogram counts for equal-width bins between min and max. | series |
| `bin_edges` | `(xs: series, bins: int = 10) -> series` | The bins + 1 edges of the equal-width histogram over [min, max]. | series |
| `count_duplicates` | `(xs: series) -> int` | Number of repeated observations (n minus distinct values). | series |
| `cume_dist` <br>*also ecdf_values* | `(xs: series) -> series` | Cumulative distribution position: share of values <= each value. | series |
| `ecdf` | `(xs: series, x: float) -> float` | Empirical CDF: share of values less than or equal to x. | series |
| `equal_width_bins` | `(xs: series, bins: int = 10) -> ints` | Bin index 0..bins-1 from equal-width intervals over [min, max]. | series |
| `ntile` | `(xs: series, tiles: int) -> ints` | SQL NTILE: split the sorted data into equal-count tiles numbered 1..tiles. | series |
| `percent_rank` | `(xs: series) -> series` | SQL percent_rank: (min rank - 1) / (n - 1), in [0, 1]. | series |
| `percentile_rank` | `(xs: series, x: float, kind: text = "rank") -> float` | Percentage of values below a score (0 to 100). | series |
| `percentile_ranks` | `(xs: series, kind: text = "rank") -> series` | Percentile rank of every value within its own series. | series |
| `quantile_bins` | `(xs: series, bins: int = 4) -> ints` | Bin index 0..bins-1 from empirical quantile edges. | series |
| `rank` | `(xs: series, method: text = "average", descending: bool = false) -> series` | Rank of each value (1 = smallest) with a choice of tie rule. | series |
| `rank_average` | `(xs: series) -> series` | Fractional ranks: tied values share the average rank. | series |
| `rank_dense` <br>*also dense_rank* | `(xs: series) -> series` | Dense ranks: ties share a rank and no numbers are skipped (1, 2, 2, 3). | series |
| `rank_gauss` <br>*also inverse_normal_transform, rank_inverse_normal* | `(xs: series) -> series` | Rank-based inverse normal transform (Blom scores). | series |
| `rank_max` | `(xs: series) -> series` | Ties get the highest rank of their group (1, 3, 3, 4). | series |
| `rank_min` <br>*also competition_rank* | `(xs: series) -> series` | Competition ranks: ties get the lowest rank (1, 2, 2, 4). | series |
| `rank_ordinal` <br>*also row_number, ordinal_rank* | `(xs: series) -> series` | Ordinal ranks: every value gets a unique rank, ties broken by position. | series |
| `rank_uniform` | `(xs: series) -> series` | Rank transform to uniform scores (r - 0.5) / n in (0, 1). | series |
| `van_der_waerden_scores` <br>*also normal_scores* | `(xs: series) -> series` | Van der Waerden normal scores Phi^-1(r / (n + 1)). | series |

### statistics/robust

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `biweight_location` | `(xs: series, c: float = 6.0) -> float` | Tukey biweight location (robust mean). | series |
| `biweight_midvariance` | `(xs: series, c: float = 9.0) -> float` | Biweight midvariance, a robust variance. | series |
| `biweight_scale` | `(xs: series, c: float = 9.0) -> float` | Biweight scale: square root of the biweight midvariance. | series |
| `bowley_skewness` | `(xs: series) -> float` | Bowley (quartile) skewness (Q3 + Q1 - 2 Q2) / (Q3 - Q1). | series |
| `clip_to_percentiles` | `(xs: series, lower: float = 1.0, upper: float = 99.0) -> series` | Clip values to the given lower and upper percentiles. | series |
| `expectile` | `(xs: series, tau: float = 0.5) -> float` | Expectile: asymmetric least-squares location. | series |
| `gastwirth` | `(xs: series) -> float` | Gastwirth location estimator 0.3 Q(1/3) + 0.4 Q(1/2) + 0.3 Q(2/3). | series |
| `hodges_lehmer` <br>*also pseudomedian* | `(xs: series) -> float` | Hodges-Lehmer estimator: median of all pairwise averages. | series |
| `huber_location` | `(xs: series, k: float = 1.5) -> float` | Huber M-estimator of location. | series |
| `interdecile_range` <br>*also idr* | `(xs: series) -> float` | 90th minus 10th percentile. | series |
| `iqr_scale` <br>*also iqr_stdev* | `(xs: series) -> float` | Standard deviation estimate IQR / 1.349 (robust). | series |
| `kelly_skewness` | `(xs: series) -> float` | Kelly (decile) skewness (D9 + D1 - 2 D5) / (D9 - D1). | series |
| `medcouple` | `(xs: series) -> float` | Medcouple: robust skewness in [-1, 1]. | series |
| `median_abs_deviation` <br>*also mad, median_absolute_deviation* | `(xs: series, scale: float = 1.0) -> float` | Median absolute deviation from the median (MAD). | series |
| `median_of_means` | `(xs: series, blocks: int = 5) -> float` | Median of the means of consecutive blocks. | series |
| `midhinge` | `(xs: series) -> float` | Average of the first and third quartile. | series |
| `moors_kurtosis` | `(xs: series) -> float` | Moors octile-based kurtosis ((E7-E5)+(E3-E1))/(E6-E2). | series |
| `pearson_median_skewness` | `(xs: series) -> float` | Pearson second skewness 3 (mean - median) / sd. | series |
| `percentile_range` | `(xs: series, lower: float, upper: float) -> float` | Difference between two percentiles. | series |
| `robust_stdev` <br>*also mad_stdev, scaled_mad* | `(xs: series) -> float` | Standard deviation estimate 1.4826 * MAD (robust). | series |
| `trim_values` | `(xs: series, proportion: float = 0.1) -> series` | Remove the lowest and highest share of the values, keeping original order. | series |
| `trimean` | `(xs: series) -> float` | Tukey trimean (Q1 + 2 median + Q3) / 4. | series |
| `winsorize` | `(xs: series, proportion: float = 0.05) -> series` | Clamp the lowest and highest tails to the nearest retained value. | series |

### statistics/rolling

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bars_since_high` | `(x: float, n: int) -> float` | Rows since the highest value of the last n (0 = current row). | stream |
| `bars_since_low` | `(x: float, n: int) -> float` | Rows since the lowest value of the last n (0 = current row). | stream |
| `linreg_forecast` <br>*also tsf* | `(x: float, n: int, ahead: float = 1) -> float` | Regression line extrapolated ahead rows past the current row. | stream |
| `rolling_all` | `(cond: bool, n: int) -> float` | 1 when cond was true on every one of the last n rows. | stream |
| `rolling_any` | `(cond: bool, n: int) -> float` | 1 when cond was true on at least one of the last n rows. | stream |
| `rolling_argmax` | `(x: float, n: int) -> float` | Position of the window maximum (0 = oldest row, n-1 = current). | stream |
| `rolling_argmin` | `(x: float, n: int) -> float` | Position of the window minimum (0 = oldest row, n-1 = current). | stream |
| `rolling_autocorr` | `(x: float, n: int, lag: int = 1) -> float` | Autocorrelation at a given lag over the last n rows. | stream |
| `rolling_beta` <br>*also rolling_hedge_ratio* | `(y: float, x: float, n: int) -> float` | Beta of y on x over the last n rows. | stream |
| `rolling_corr` <br>*also rolling_correlation* | `(x: float, y: float, n: int) -> float` | Pearson correlation of x and y over the last n rows. | stream |
| `rolling_count` | `(x: float, n: int) -> float` | Number of non-NaN values among the last n rows. | stream |
| `rolling_count_true` | `(cond: bool, n: int) -> float` | Number of true rows among the last n. | stream |
| `rolling_cov` <br>*also rolling_covariance* | `(x: float, y: float, n: int, ddof: int = 1) -> float` | Covariance of x and y over the last n rows. | stream |
| `rolling_cv` | `(x: float, n: int, ddof: int = 1) -> float` | Coefficient of variation (std / mean) of the last n values. | stream |
| `rolling_intercept` <br>*also linreg_intercept, ols_intercept* | `(x: float, n: int) -> float` | Intercept of the least-squares line (value at the oldest row of the window). | stream |
| `rolling_iqr` | `(x: float, n: int) -> float` | Interquartile range of the last n values. | stream |
| `rolling_kurt` | `(x: float, n: int, bias: bool = false) -> float` | Excess kurtosis of the last n values. | stream |
| `rolling_mad` | `(x: float, n: int) -> float` | Median absolute deviation of the last n values. | stream |
| `rolling_max` <br>*also highest_value* | `(x: float, n: int) -> float` | Maximum of the last n values. | stream |
| `rolling_mean` <br>*also rolling_avg* | `(x: float, n: int) -> float` | Arithmetic mean of the last n values. | stream |
| `rolling_mean_abs_dev` <br>*also rolling_avedev* | `(x: float, n: int) -> float` | Mean absolute deviation about the mean of the last n values. | stream |
| `rolling_median` | `(x: float, n: int) -> float` | Median of the last n values. | stream |
| `rolling_min` <br>*also lowest_value* | `(x: float, n: int) -> float` | Minimum of the last n values. | stream |
| `rolling_pct_rank` <br>*also rolling_percent_rank* | `(x: float, n: int) -> float` | Percentile rank (0..1] of the current value within the last n. | stream |
| `rolling_prod` | `(x: float, n: int) -> float` | Product of the last n values. | stream |
| `rolling_quantile` <br>*also rolling_percentile* | `(x: float, n: int, q: float) -> float` | q-quantile (0..1) of the last n values. | stream |
| `rolling_r2` <br>*also linreg_r2, rsquared* | `(x: float, n: int) -> float` | R-squared of the least-squares line through the last n values. | stream |
| `rolling_range` | `(x: float, n: int) -> float` | Highest minus lowest value of the last n. | stream |
| `rolling_rank` | `(x: float, n: int) -> float` | Rank of the current value within the last n (1 = lowest). | stream |
| `rolling_reg_stderr` <br>*also linreg_stderr* | `(x: float, n: int) -> float` | Standard error of the least-squares line through the last n values. | stream |
| `rolling_rms` | `(x: float, n: int) -> float` | Root mean square of the last n values. | stream |
| `rolling_skew` | `(x: float, n: int, bias: bool = false) -> float` | Skewness of the last n values. | stream |
| `rolling_slope` <br>*also linreg_slope, ols_slope* | `(x: float, n: int) -> float` | Least-squares slope of the last n values against time. | stream |
| `rolling_std` <br>*also rolling_stdev, moving_std* | `(x: float, n: int, ddof: int = 1) -> float` | Standard deviation of the last n values. | stream |
| `rolling_sum` <br>*also rolling_total* | `(x: float, n: int) -> float` | Sum of the last n values. | stream |
| `rolling_var` | `(x: float, n: int, ddof: int = 1) -> float` | Variance of the last n values. | stream |
| `rolling_zscore` <br>*also rolling_standardize* | `(x: float, n: int, ddof: int = 1) -> float` | Z-score of the current value against the last n values. | stream |

### statistics/tests

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `anderson_darling_norm` | `(xs: series) -> (a2: float, a2_adjusted: float, p: float)` | Anderson-Darling test of normality with estimated mean and variance. | series |
| `anova_oneway` <br>*also anova* | `(values: series, groups: ints) -> (f: float, p: float, df_between: float, df_within: float)` | One-way ANOVA: do the group means differ? values plus a group label per value. | series |
| `anova_oneway_cols` | `(data: matrix) -> (f: float, p: float, df_between: float, df_within: float)` | One-way ANOVA where every matrix column is one group. | series |
| `bartlett` | `(values: series, groups: ints) -> (t: float, p: float, df: float)` | Bartlett's test that several groups have equal variances (assumes normality). | series |
| `bartlett_cols` | `(data: matrix) -> (t: float, p: float, df: float)` | Bartlett's test with every matrix column as one group. | series |
| `binom_test` | `(k: int, n: int, p: float = 0.5, alternative: text = "two-sided") -> (proportion: float, p: float)` | Exact binomial test: is the success probability p given k successes in n trials? | pure |
| `box_pierce` | `(xs: series, lags: int, ddof: int = 0) -> (q: float, p: float)` | Box-Pierce test for autocorrelation (simpler, less accurate cousin of Ljung-Box). | series |
| `chisq_expected` | `(table: matrix) -> matrix` | Expected counts of a contingency table under independence. | series |
| `chisq_gof` <br>*also chisquare* | `(observed: series, expected: series, ddof: int = 0) -> (chi2: float, p: float, df: float)` | Chi-square goodness-of-fit test of observed counts against expected counts. | series |
| `chisq_gof_probs` | `(observed: series, probs: series, ddof: int = 0) -> (chi2: float, p: float, df: float)` | Chi-square test of observed counts against hypothesised probabilities. | series |
| `chisq_gof_uniform` | `(observed: series, ddof: int = 0) -> (chi2: float, p: float, df: float)` | Chi-square test that all categories are equally likely. | series |
| `chisq_independence` <br>*also chi2_contingency* | `(table: matrix, correction: bool = true) -> (chi2: float, p: float, df: float)` | Chi-square test of independence for a contingency table. | series |
| `chisq_var_test` | `(xs: series, sigma2: float, alternative: text = "two-sided") -> (chi2: float, p: float, df: float)` | Chi-square test that the population variance equals sigma2. | series |
| `dagostino_pearson` <br>*also normaltest* | `(xs: series) -> (k2: float, p: float)` | D'Agostino-Pearson omnibus test of normality (skewness and kurtosis combined). | series |
| `fisher_exact` | `(a: int, b: int, c: int, d: int, alternative: text = "two-sided") -> (odds_ratio: float, p: float)` | Fisher's exact test on the 2x2 table [[a, b], [c, d]]. | pure |
| `fisher_exact_table` | `(table: matrix, alternative: text = "two-sided") -> (odds_ratio: float, p: float)` | Fisher's exact test on a 2x2 matrix. | series |
| `friedman_test` <br>*also friedmanchisquare* | `(data: matrix) -> (chi2: float, p: float, df: float)` | Friedman test: do several treatments differ when every subject is measured under all of them? | series |
| `jarque_bera` | `(xs: series) -> (jb: float, p: float)` | Jarque-Bera test of normality from skewness and kurtosis. | series |
| `kolmogorov_sf` | `(x: float) -> float` | Survival function of the limiting Kolmogorov distribution. | pure |
| `kruskal_wallis` <br>*also kruskal* | `(values: series, groups: ints) -> (h: float, p: float, df: float)` | Kruskal-Wallis H test: do several groups come from the same distribution? | series |
| `kruskal_wallis_cols` | `(data: matrix) -> (h: float, p: float, df: float)` | Kruskal-Wallis test with every matrix column as one group. | series |
| `ks_2samp_test` <br>*also ks_2samp* | `(a: series, b: series, alternative: text = "two-sided", method: text = "auto") -> (d: float, p: float)` | Two-sample Kolmogorov-Smirnov test: do two samples come from the same distribution? | series |
| `ks_expon_test` | `(xs: series, scale: float = 1.0, alternative: text = "two-sided", method: text = "auto") -> (d: float, p: float)` | One-sample Kolmogorov-Smirnov test against an exponential distribution with the given mean. | series |
| `ks_norm_test` <br>*also kstest_norm* | `(xs: series, mu: float = 0.0, sigma: float = 1.0, alternative: text = "two-sided", method: text = "auto") -> (d: float, p: float)` | One-sample Kolmogorov-Smirnov test against a fully specified normal distribution. | series |
| `ks_uniform_test` | `(xs: series, lo: float = 0.0, hi: float = 1.0, alternative: text = "two-sided", method: text = "auto") -> (d: float, p: float)` | One-sample Kolmogorov-Smirnov test against a uniform distribution on [lo, hi]. | series |
| `ksone_sf` | `(d: float, n: int) -> float` | Exact one-sided Kolmogorov-Smirnov (Smirnov) survival function P(D+_n >= d). | pure |
| `kstwo_sf` | `(d: float, n: int) -> float` | Exact two-sided Kolmogorov-Smirnov survival function P(D_n >= d). | pure |
| `levene` | `(values: series, groups: ints, center: text = "median") -> (w: float, p: float, df1: float, df2: float)` | Levene / Brown-Forsythe test that several groups have equal variances. | series |
| `levene_cols` | `(data: matrix, center: text = "median") -> (w: float, p: float, df1: float, df2: float)` | Levene / Brown-Forsythe test with every matrix column as one group. | series |
| `ljung_box` | `(xs: series, lags: int, ddof: int = 0) -> (q: float, p: float)` | Ljung-Box test for autocorrelation in a series (white-noise test). | series |
| `mannwhitney_u` <br>*also ranksum_test* | `(a: series, b: series, alternative: text = "two-sided", method: text = "auto", use_continuity: bool = true) -> (u: float, p: float)` | Mann-Whitney U (Wilcoxon rank-sum) test: do two independent samples differ in location? | series |
| `mcnemar_test` | `(b: int, c: int, exact: bool = false) -> (statistic: float, p: float)` | McNemar test for paired yes/no outcomes from the two discordant counts. | pure |
| `prop_ztest_1samp` | `(successes: int, n: int, p0: float, alternative: text = "two-sided") -> (z: float, p: float)` | One-sample z test that a proportion equals p0 (variance under the null). | pure |
| `prop_ztest_2samp` | `(x1: int, n1: int, x2: int, n2: int, alternative: text = "two-sided", pooled: bool = true) -> (z: float, p: float)` | Two-sample z test that two proportions are equal. | pure |
| `runs_test` | `(xs: series) -> (z: float, p: float, runs: float)` | Wald-Wolfowitz runs test of randomness about the median. | series |
| `runs_test_cutoff` | `(xs: series, cutoff: float) -> (z: float, p: float, runs: float)` | Wald-Wolfowitz runs test of randomness about a chosen cutoff. | series |
| `shapiro_wilk` <br>*also shapiro* | `(xs: series) -> (w: float, p: float)` | Shapiro-Wilk test of normality. | series |
| `sign_test` | `(xs: series, median: float = 0.0, alternative: text = "two-sided") -> (positives: float, p: float)` | Sign test: is the median of xs equal to the given value? | series |
| `sign_test_paired` | `(a: series, b: series, alternative: text = "two-sided") -> (positives: float, p: float)` | Sign test on paired data: do the differences a - b tend to be positive? | series |
| `ttest_1samp` <br>*also ttest* | `(xs: series, mu: float = 0.0, alternative: text = "two-sided") -> (t: float, p: float, df: float)` | One-sample Student t test of the mean against mu. | series |
| `ttest_1samp_stats` | `(mean: float, sd: float, n: int, mu: float = 0.0, alternative: text = "two-sided") -> (t: float, p: float, df: float)` | One-sample t test from summary statistics (mean, standard deviation, n). | pure |
| `ttest_ind` | `(a: series, b: series, alternative: text = "two-sided") -> (t: float, p: float, df: float)` | Two-sample Student t test with pooled variance (equal variances assumed). | series |
| `ttest_ind_stats` | `(mean1: float, sd1: float, n1: int, mean2: float, sd2: float, n2: int, alternative: text = "two-sided") -> (t: float, p: float, df: float)` | Pooled two-sample t test from summary statistics. | pure |
| `ttest_paired` <br>*also ttest_rel* | `(a: series, b: series, alternative: text = "two-sided") -> (t: float, p: float, df: float)` | Paired-samples t test on the differences a - b. | series |
| `ttest_welch` <br>*also ttest_unequal* | `(a: series, b: series, alternative: text = "two-sided") -> (t: float, p: float, df: float)` | Welch's t test for two samples with unequal variances. | series |
| `ttest_welch_stats` | `(mean1: float, sd1: float, n1: int, mean2: float, sd2: float, n2: int, alternative: text = "two-sided") -> (t: float, p: float, df: float)` | Welch t test from summary statistics. | pure |
| `var_test` | `(a: series, b: series, ratio: float = 1.0, alternative: text = "two-sided") -> (f: float, p: float, df1: float, df2: float)` | F test that the ratio of two population variances equals ratio (default 1). | series |
| `wilcoxon_1samp` | `(xs: series, mu: float = 0.0, alternative: text = "two-sided", method: text = "auto", correction: bool = false) -> (statistic: float, p: float)` | Wilcoxon signed-rank test of the median against mu (nonparametric one-sample t test). | series |
| `wilcoxon_signed_rank` | `(a: series, b: series, alternative: text = "two-sided", method: text = "auto", correction: bool = false) -> (statistic: float, p: float)` | Wilcoxon signed-rank test on paired samples (nonparametric paired t test). | series |
| `ztest_1samp` | `(xs: series, mu: float, sigma: float, alternative: text = "two-sided") -> (z: float, p: float)` | One-sample z test of the mean with known standard deviation sigma. | series |
| `ztest_2samp` | `(a: series, b: series, sigma1: float, sigma2: float, alternative: text = "two-sided") -> (z: float, p: float)` | Two-sample z test of equal means with known standard deviations. | series |
| `ztest_mean` | `(mean: float, sigma: float, n: int, mu: float = 0.0, alternative: text = "two-sided") -> (z: float, p: float)` | One-sample z test of a mean from summary statistics (mean, sigma, n). | pure |

## text

### text/basics

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `byte_length` | `(s: text) -> int` | Number of bytes of a text in UTF-8. | pure |
| `text_length` <br>*also char_count, strlen* | `(s: text) -> int` | Number of characters in a text (Unicode code points, not bytes). | pure |

### text/case

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `capitalize` <br>*also sentence_case* | `(s: text) -> text` | Upper-case the first character and lower-case all others. | pure |
| `lower` <br>*also lowercase, to_lower* | `(s: text) -> text` | Convert a text to lower case (handles accents, Greek and Cyrillic). | pure |
| `swapcase` | `(s: text) -> text` | Swap the case of every letter: upper becomes lower and the reverse. | pure |
| `title_case` <br>*also proper_case* | `(s: text) -> text` | Capitalize the first letter of every word and lower-case the rest. | pure |
| `upper` <br>*also uppercase, to_upper* | `(s: text) -> text` | Convert a text to upper case (accents, Greek, Cyrillic; German sharp s becomes SS). | pure |

### text/cipher

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `atbash` | `(s: text) -> text` | Atbash cipher: A becomes Z, B becomes Y and so on (a mirror of the alphabet). | pure |
| `bytes_to_text` | `(values: ints) -> text` | Build a text from a list of byte values (0 to 255) read as UTF-8. | series |
| `caesar` <br>*also caesar_cipher* | `(s: text, shift: int) -> text` | Caesar cipher: shift every letter by shift places in the alphabet (digits and symbols stay). | pure |
| `luhn_valid` <br>*also luhn_check* | `(s: text) -> bool` | True if a number text passes the Luhn check used for card and ID numbers. | pure |
| `rot13` | `(s: text) -> text` | ROT13: shift every letter by 13 places; applying it twice gives back the original. | pure |
| `text_to_bytes` | `(s: text) -> ints` | The UTF-8 bytes of a text as a list of numbers from 0 to 255. | series |

### text/compare

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `char_code` <br>*also ord, unicode_code* | `(s: text) -> int` | Unicode code point of the first character (-1 for an empty or invalid text). | pure |
| `char_from_code` <br>*also chr* | `(n: int) -> text` | The character with the given Unicode code point (empty text if invalid). | pure |
| `compare_ignore_case` | `(a: text, b: text) -> int` | Like compare_text but ignoring upper/lower case. | pure |
| `compare_text` <br>*also strcmp* | `(a: text, b: text) -> int` | Compare two texts character by character: -1 if a is first, 0 if equal, 1 if a is later. | pure |
| `equals_ignore_case` | `(a: text, b: text) -> bool` | True if two texts are equal when upper/lower case is ignored. | pure |
| `escape_html` <br>*also html_escape* | `(s: text) -> text` | Escape & < > " and ' so the text can be put safely into HTML. | pure |
| `natural_compare` | `(a: text, b: text, ignore_case: bool = false) -> int` | Compare texts so that embedded numbers sort by value: file2 comes before file10. | pure |
| `unescape_html` <br>*also html_unescape* | `(s: text) -> text` | Decode HTML entities (&amp; &lt; &gt; &quot; &apos; &nbsp; and numeric &#65; &#x41;). | pure |

### text/csv_json

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `csv_field` <br>*also csv_quote* | `(s: text) -> text` | Quote a text as one CSV field when needed (commas, quotes, line breaks, or edge spaces). | pure |
| `csv_line` | `(fields: texts) -> text` | Join fields into one CSV line, quoting each field when needed. | series |
| `csv_parse_line` | `(line: text) -> texts` | Split one CSV line into its fields, honoring quotes and doubled quotes. | series |
| `json_quote` <br>*also json_escape, json_string* | `(s: text) -> text` | Make a text into a JSON string literal: quotes, backslashes and control characters escaped. | pure |

### text/distance

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `damerau_levenshtein` <br>*also damerau_distance* | `(a: text, b: text) -> int` | Damerau-Levenshtein distance: inserts, deletes, replacements and adjacent swaps, unrestricted. | pure |
| `hamming_distance` <br>*also hamming_text, text_hamming_distance* | `(a: text, b: text) -> int` | Number of positions at which two texts of equal length differ (-1 if the lengths differ). | pure |
| `levenshtein` <br>*also edit_distance* | `(a: text, b: text) -> int` | Edit distance: fewest single-character inserts, deletes and replacements turning a into b. | pure |
| `osa_distance` <br>*also osa* | `(a: text, b: text) -> int` | Optimal string alignment distance: Levenshtein plus swaps of adjacent characters. | pure |

### text/encoding

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `base64_decode` <br>*also from_base64, b64decode* | `(s: text) -> text` | Decode standard base64 into text (empty text if the input is malformed). | pure |
| `base64_encode` <br>*also to_base64, b64encode* | `(s: text) -> text` | Encode the UTF-8 bytes of a text as base64 (with = padding). | pure |
| `base64url_decode` | `(s: text) -> text` | Decode URL-safe base64 (padding optional) into text; empty if malformed. | pure |
| `base64url_encode` <br>*also base64_url_encode* | `(s: text) -> text` | Encode as URL-safe base64 (- and _ instead of + and /, no padding). | pure |
| `hex_decode` <br>*also hex_to_text* | `(s: text) -> text` | Decode hexadecimal digits into text (empty if malformed or of odd length). | pure |
| `hex_encode` <br>*also text_to_hex* | `(s: text) -> text` | Write the UTF-8 bytes of a text as lower-case hexadecimal digits. | pure |
| `url_decode` <br>*also urldecode, percent_decode* | `(s: text) -> text` | Decode %XX sequences of a URL component (a + stays a plus sign). | pure |
| `url_decode_form` | `(s: text) -> text` | Decode form-encoded text: %XX sequences and + as a space. | pure |
| `url_encode` <br>*also urlencode, percent_encode* | `(s: text) -> text` | Percent-encode a text for use in a URL (everything but letters, digits and - . _ ~). | pure |

### text/format

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `format_bytes` <br>*also human_bytes, format_size* | `(n: float, decimals: int = 1) -> text` | Format a byte count with binary units: B, KiB, MiB, GiB, TiB, PiB, EiB. | pure |
| `format_compact` <br>*also compact_number, abbreviate_number* | `(x: float, decimals: int = 1) -> text` | Abbreviate a number with K, M, B or T: 1234567 becomes 1.2M. | pure |
| `format_money` <br>*also format_currency* | `(x: float, decimals: int = 2, symbol: text = "$") -> text` | Format an amount with a currency symbol, thousands separators and decimals. | pure |
| `format_number` <br>*also group_digits* | `(x: float, decimals: int = 2) -> text` | Format a number with thousands separators and a fixed number of decimals. | pure |
| `format_number_sep` | `(x: float, decimals: int, thousands: text, point: text) -> text` | Format a number with your own thousands separator and decimal point. | pure |
| `format_percent` <br>*also percent_text* | `(x: float, decimals: int = 1) -> text` | Format a fraction as a percentage: 0.1234 becomes 12.3%. | pure |
| `format_scientific` <br>*also format_exponent* | `(x: float, decimals: int = 3) -> text` | Format a number in scientific notation with a clean exponent (1.235e4). | pure |
| `int_to_text` | `(n: int) -> text` | Convert a whole number to text. | pure |
| `to_text` <br>*also number_to_text* | `(x: float, decimals: int = -1) -> text` | Convert a number to text: shortest exact form, or a fixed number of decimals. | pure |

### text/fuzzy

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `closest_index` <br>*also fuzzy_index* | `(query: text, choices: texts) -> int` | Index (0-based) of the choice most similar to the query, ignoring case; -1 for an empty list. | series |
| `closest_match` <br>*also fuzzy_match* | `(query: text, choices: texts) -> text` | The choice most similar to the query, ignoring case (empty for an empty list). | series |
| `is_similar` <br>*also fuzzy_equal* | `(a: text, b: text, threshold: float = 0.8) -> bool` | True if similarity_ratio of the two texts is at least the threshold (default 0.8). | pure |

### text/glob

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `glob_match` <br>*also wildcard_match, fnmatch* | `(s: text, pattern: text) -> bool` | True if the whole text matches a wildcard pattern (* ? [abc] [a-z] [!x]). | pure |
| `glob_match_ignore_case` | `(s: text, pattern: text) -> bool` | Like glob_match but ignoring upper/lower case. | pure |
| `matches_any_glob` | `(s: text, patterns: texts) -> bool` | True if the text matches at least one of the wildcard patterns. | series |
| `sql_like` <br>*also text_like* | `(s: text, pattern: text) -> bool` | SQL LIKE match: % matches any run of characters and _ exactly one; case-insensitive. | pure |

### text/hash

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `adler32` | `(s: text) -> int` | Adler-32 checksum (as used by zlib) of the UTF-8 bytes. | pure |
| `crc32` <br>*also crc32_checksum* | `(s: text) -> int` | CRC-32 checksum (the zlib/gzip/PNG polynomial) of the UTF-8 bytes. | pure |
| `djb2` | `(s: text) -> int` | djb2 string hash (hash = hash * 33 + byte, starting at 5381), 32 bit. | pure |
| `fnv1a` <br>*also fnv1a_32* | `(s: text) -> int` | 32-bit FNV-1a hash of the UTF-8 bytes. | pure |
| `fnv1a_64` | `(s: text) -> int` | 64-bit FNV-1a hash of the UTF-8 bytes (returned as a signed 64-bit integer). | pure |
| `sha1` <br>*also sha1_hex* | `(s: text) -> text` | SHA-1 hash of the UTF-8 bytes as 40 lower-case hex digits. | pure |
| `sha256` <br>*also sha256_hex* | `(s: text) -> text` | SHA-256 hash of the UTF-8 bytes as 64 lower-case hex digits. | pure |

### text/lists

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `contains_flags` | `(xs: texts, sub: text) -> ints` | 1 for every text that contains sub and 0 for the others. | series |
| `filter_texts_containing` <br>*also grep_texts* | `(xs: texts, sub: text) -> texts` | Keep only the texts of a list that contain sub. | series |
| `lower_texts` | `(xs: texts) -> texts` | Lower-case every text of a list. | series |
| `replace_texts` | `(xs: texts, old_text: text, new_text: text) -> texts` | Replace old_text by new_text in every text of a list. | series |
| `starts_with_flags` | `(xs: texts, prefix: text) -> ints` | 1 for every text that starts with prefix and 0 for the others. | series |
| `text_lengths` | `(xs: texts) -> ints` | Number of characters of every text of a list. | series |
| `trim_texts` | `(xs: texts) -> texts` | Trim whitespace from both ends of every text of a list. | series |
| `upper_texts` | `(xs: texts) -> texts` | Upper-case every text of a list. | series |

### text/ngrams

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `ngrams` <br>*also char_ngrams* | `(s: text, n: int) -> texts` | All runs of n consecutive characters of a text. | series |
| `word_ngrams` | `(s: text, n: int) -> texts` | All runs of n consecutive words of a text, joined by single spaces. | series |

### text/numerals

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `number_to_words` <br>*also spell_number, number_in_words* | `(n: int) -> text` | Write a whole number in English words: 1234 becomes one thousand two hundred thirty-four. | pure |
| `ordinal` <br>*also ordinal_number* | `(n: int) -> text` | A whole number with its English ordinal suffix: 1st, 2nd, 3rd, 4th. | pure |
| `ordinal_suffix` | `(n: int) -> text` | The English ordinal suffix for a whole number: st, nd, rd or th. | pure |
| `ordinal_words` | `(n: int) -> text` | Write a whole number as an ordinal in English words: 21 becomes twenty-first. | pure |
| `words_to_number` <br>*also parse_number_words* | `(s: text) -> float` | Read an English number written in words: two thousand and five is 2005. | pure |

### text/pad

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `center` <br>*also centre* | `(s: text, width: int, fill: text = " ") -> text` | Center a text in the given width, padding both sides. | pure |
| `pad_left` <br>*also rjust, pad_start* | `(s: text, width: int, fill: text = " ") -> text` | Pad a text on the left to the given width (default fill: space). | pure |
| `pad_right` <br>*also pad_end, ljust* | `(s: text, width: int, fill: text = " ") -> text` | Pad a text on the right to the given width (default fill: space). | pure |
| `repeat_text` | `(s: text, n: int) -> text` | Repeat a text n times. | pure |
| `reverse_text` <br>*also reverse_string* | `(s: text) -> text` | Reverse the order of the characters of a text. | pure |
| `truncate_text` <br>*also shorten_text* | `(s: text, max_chars: int, ellipsis: text = "...") -> text` | Shorten a text to at most max_chars characters, ending with an ellipsis if it was cut. | pure |
| `zfill` | `(s: text, width: int) -> text` | Pad a number text with leading zeros to the given width (sign-aware). | pure |

### text/parse

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `extract_all_numbers` | `(s: text) -> series` | Every number found inside a text, in order. | series |
| `extract_number` | `(s: text) -> float` | The first number found inside a text (NaN if there is none). | pure |
| `is_integer_text` | `(s: text) -> bool` | True if the text is a whole number (optional sign and digits) that fits in 64 bits. | pure |
| `is_numeric` | `(s: text) -> bool` | True if the text is a finite decimal number (to_number would succeed and not give nan or inf). | pure |
| `parse_number` | `(s: text) -> float` | Tolerant number parser for currency signs, separators, percent signs and (1,234) negatives. | pure |
| `parse_number_eu` | `(s: text) -> float` | Like parse_number but European style: '.' groups thousands and ',' is the decimal point. | pure |
| `parse_numbers` | `(xs: texts) -> series` | Convert every text of a list to a number with the tolerant parse_number. | series |
| `parse_short_number` | `(s: text) -> float` | Parse numbers with a K, M, B or T suffix: 2.5M is 2500000. | pure |
| `to_int` <br>*also text_to_int* | `(s: text) -> int` | Parse a text as a whole number; the smallest 64-bit integer (-9223372036854775808) if invalid. | pure |
| `to_int_or` | `(s: text, fallback: int) -> int` | Parse a text as a whole number, returning fallback if it is not one. | pure |
| `to_number` <br>*also text_to_number* | `(s: text) -> float` | Parse a text as a decimal number; NaN if it is not exactly a number. | pure |
| `to_number_or` | `(s: text, fallback: float) -> float` | Parse a text as a number, returning fallback if it is not one. | pure |
| `to_numbers` | `(xs: texts) -> series` | Convert every text of a list to a number with to_number (NaN for invalid ones). | series |

### text/phonetic

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `metaphone_lite` | `(s: text) -> text` | Simplified Metaphone: a phonetic key of consonant sounds (Knight becomes NT, Phone becomes FN). | pure |
| `soundex` | `(s: text) -> text` | American Soundex code: first letter plus three digits that group similar-sounding consonants. | pure |
| `sounds_like` | `(a: text, b: text) -> bool` | True if two texts have the same Soundex code. | pure |

### text/predicates

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `is_alnum` | `(s: text) -> bool` | True if the text is non-empty and made only of letters and digits. | pure |
| `is_alpha` | `(s: text) -> bool` | True if the text is non-empty and every character is a letter. | pure |
| `is_anagram` | `(a: text, b: text) -> bool` | True if both texts use the same letters and digits, ignoring case, spaces and punctuation. | pure |
| `is_ascii` | `(s: text) -> bool` | True if every character is plain ASCII (code below 128). | pure |
| `is_blank` | `(s: text) -> bool` | True if the text is empty or consists only of whitespace. | pure |
| `is_digit` | `(s: text) -> bool` | True if the text is non-empty and every character is an ASCII digit 0-9. | pure |
| `is_empty_text` | `(s: text) -> bool` | True if the text has no characters at all. | pure |
| `is_hex_text` | `(s: text) -> bool` | True if the text is non-empty and only has hexadecimal digits (0-9, a-f, A-F). | pure |
| `is_identifier` | `(s: text) -> bool` | True if the text is a valid name: letters, digits and underscore, not starting with a digit. | pure |
| `is_lower` | `(s: text) -> bool` | True if the text has at least one letter and no upper-case letters. | pure |
| `is_palindrome_text` | `(s: text) -> bool` | True if the text reads the same backwards, ignoring case, spaces and punctuation. | pure |
| `is_punct` | `(s: text) -> bool` | True if the text is non-empty and made only of ASCII punctuation. | pure |
| `is_space` | `(s: text) -> bool` | True if the text is non-empty and only whitespace. | pure |
| `is_upper` | `(s: text) -> bool` | True if the text has at least one letter and no lower-case letters. | pure |
| `is_valid_utf8` | `(s: text) -> bool` | True if the text is well-formed UTF-8 (no stray bytes). | pure |

### text/regex

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `regex_count` | `(s: text, pattern: text) -> int` | Number of non-overlapping matches of the regular expression. | pure |
| `regex_escape` <br>*also escape_regex* | `(s: text) -> text` | Escape the special characters of a text so it can be used literally inside a regular expression. | pure |
| `regex_find` | `(s: text, pattern: text) -> text` | The first part of the text that matches the regular expression (empty if none). | pure |
| `regex_find_all` | `(s: text, pattern: text) -> texts` | Every non-overlapping match of the regular expression, in order. | series |
| `regex_find_index` | `(s: text, pattern: text) -> int` | Character position of the first regular-expression match, or -1. | pure |
| `regex_group` | `(s: text, pattern: text, n: int) -> text` | Capture group n of the first match (0 is the whole match, 1 the first parenthesis). | pure |
| `regex_groups` | `(s: text, pattern: text) -> texts` | All capture groups of the first match as a list. | series |
| `regex_match` <br>*also regex_fullmatch, matches_regex* | `(s: text, pattern: text) -> bool` | True if the whole text matches the regular expression. | pure |
| `regex_replace` <br>*also regex_sub* | `(s: text, pattern: text, replacement: text) -> text` | Replace every match of the regular expression; $1 .. $9 in the replacement insert groups. | pure |
| `regex_replace_first` | `(s: text, pattern: text, replacement: text) -> text` | Replace only the first match of the regular expression. | pure |
| `regex_search` <br>*also regex_test* | `(s: text, pattern: text) -> bool` | True if the regular expression matches anywhere in the text. | pure |
| `regex_split` | `(s: text, pattern: text) -> texts` | Split a text at every match of the regular expression. | series |
| `regex_valid` <br>*also is_valid_regex* | `(pattern: text) -> bool` | True if the regular expression can be compiled by the built-in engine. | pure |

### text/replace

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `delete_chars` | `(s: text, chars: text) -> text` | Remove every character that appears in chars. | pure |
| `keep_chars` | `(s: text, chars: text) -> text` | Keep only the characters that appear in chars and drop everything else. | pure |
| `only_alnum` | `(s: text) -> text` | Keep only letters and digits. | pure |
| `only_digits` | `(s: text) -> text` | Keep only the ASCII digits 0-9. | pure |
| `only_letters` | `(s: text) -> text` | Keep only letters (including accented letters). | pure |
| `remove_text` | `(s: text, sub: text) -> text` | Delete every occurrence of a substring. | pure |
| `replace_first` | `(s: text, old_text: text, new_text: text) -> text` | Replace only the first occurrence of old_text. | pure |
| `replace_last` | `(s: text, old_text: text, new_text: text) -> text` | Replace only the last occurrence of old_text. | pure |
| `replace_text` <br>*also replace, replace_all* | `(s: text, old_text: text, new_text: text) -> text` | Replace every occurrence of old_text with new_text. | pure |
| `translate_chars` | `(s: text, from_chars: text, to_chars: text) -> text` | Map each character in from_chars to the character at the same place in to_chars. | pure |

### text/search

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `contains_all_text` | `(s: text, subs: texts) -> bool` | True if the text contains every one of the substrings. | series |
| `contains_any_text` | `(s: text, subs: texts) -> bool` | True if the text contains at least one of the substrings. | series |
| `contains_ignore_case` | `(s: text, sub: text) -> bool` | True if the text contains the substring, ignoring upper/lower case. | pure |
| `contains_text` <br>*also contains* | `(s: text, sub: text) -> bool` | True if the text contains the substring (case-sensitive). | pure |
| `count_substring` | `(s: text, sub: text, overlap: bool = false) -> int` | Count how many times sub occurs in the text. | pure |
| `ends_with` <br>*also endswith* | `(s: text, suffix: text) -> bool` | True if the text ends with the suffix (case-sensitive). | pure |
| `find` <br>*also index_of* | `(s: text, sub: text) -> int` | Index of the first occurrence of sub, or -1 if it is absent. | pure |
| `find_from` | `(s: text, sub: text, start: int) -> int` | Index of the first occurrence of sub at or after position start, or -1. | pure |
| `rfind` <br>*also last_index_of* | `(s: text, sub: text) -> int` | Index of the last occurrence of sub, or -1 if it is absent. | pure |
| `starts_with` <br>*also startswith* | `(s: text, prefix: text) -> bool` | True if the text begins with the prefix (case-sensitive). | pure |

### text/similarity

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `common_prefix` | `(a: text, b: text) -> text` | The longest shared beginning of two texts. | pure |
| `common_suffix` | `(a: text, b: text) -> text` | The longest shared ending of two texts. | pure |
| `dice_coefficient` <br>*also bigram_similarity* | `(a: text, b: text) -> float` | Sorensen-Dice similarity of the character bigrams of two texts (0 to 1). | pure |
| `jaro` <br>*also jaro_similarity* | `(a: text, b: text) -> float` | Jaro similarity from 0 to 1, good for short strings such as names. | pure |
| `jaro_winkler` <br>*also jaro_winkler_similarity* | `(a: text, b: text, prefix_scale: float = 0.1) -> float` | Jaro-Winkler similarity from 0 to 1: Jaro boosted for a shared prefix of up to four characters. | pure |
| `lcs_length` <br>*also longest_common_subsequence_length* | `(a: text, b: text) -> int` | Length of the longest common subsequence: characters in the same order, not necessarily adjacent. | pure |
| `longest_common_substring` | `(a: text, b: text) -> text` | The longest run of characters that appears in both texts. | pure |
| `similarity_ratio` <br>*also text_similarity, fuzzy_ratio* | `(a: text, b: text) -> float` | Similarity from 0 to 1 based on the Levenshtein distance: 1 - distance / longer length. | pure |

### text/slice

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `char_at` | `(s: text, i: int) -> text` | The character at index i (0-based; negative counts from the end), or an empty text. | pure |
| `insert_text` | `(s: text, pos: int, ins: text) -> text` | Insert text at character position pos. | pure |
| `left_chars` <br>*also left_text* | `(s: text, n: int) -> text` | The first n characters. | pure |
| `mid_chars` | `(s: text, start: int, n: int) -> text` | n characters from position start, counting from 1 like the spreadsheet MID function. | pure |
| `right_chars` <br>*also right_text* | `(s: text, n: int) -> text` | The last n characters. | pure |
| `slice_text` | `(s: text, start: int, stop: int) -> text` | Characters from index start up to (not including) stop, like Python s[start:stop]. | pure |
| `substr` <br>*also substring* | `(s: text, start: int, n: int) -> text` | Up to n characters beginning at index start (0-based; negative start counts from the end). | pure |
| `text_after` | `(s: text, sep: text) -> text` | The part of the text after the first occurrence of sep (empty if sep is absent). | pure |
| `text_after_last` | `(s: text, sep: text) -> text` | The part of the text after the last occurrence of sep (empty if sep is absent). | pure |
| `text_before` | `(s: text, sep: text) -> text` | The part of the text before the first occurrence of sep (empty if sep is absent). | pure |
| `text_before_last` | `(s: text, sep: text) -> text` | The part of the text before the last occurrence of sep (empty if sep is absent). | pure |
| `text_between` | `(s: text, open_text: text, close_text: text) -> text` | The text between the first open_text and the next close_text (empty if either is missing). | pure |

### text/split

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `concat_text` <br>*also append_text* | `(a: text, b: text) -> text` | Join two texts end to end. | pure |
| `concat_texts` | `(xs: texts) -> text` | Join every text of a list into one text with nothing between. | series |
| `first_word` | `(s: text) -> text` | The first whitespace-separated word of a text. | pure |
| `join_texts` <br>*also join_with, implode* | `(xs: texts, sep: text) -> text` | Join a list of texts into one text with sep between the items. | series |
| `last_word` | `(s: text) -> text` | The last whitespace-separated word of a text. | pure |
| `line_count` | `(s: text) -> int` | Number of lines in a text. | pure |
| `lines` | `(s: text) -> texts` | Split a text into lines at \n, \r\n or \r. | series |
| `nth_field` | `(s: text, sep: text, n: int) -> text` | The n-th piece (0-based, negative from the end) when splitting at sep, or an empty text. | pure |
| `nth_word` | `(s: text, n: int) -> text` | The n-th word (0-based, negative from the end), or an empty text. | pure |
| `split_and_trim` | `(s: text, sep: text) -> texts` | Split at sep, trim every piece and drop the empty ones. | series |
| `split_chars` <br>*also chars* | `(s: text) -> texts` | Split a text into a list of its single characters. | series |
| `split_text` <br>*also split* | `(s: text, sep: text) -> texts` | Split a text into a list of pieces at every occurrence of sep. | series |
| `split_whitespace` <br>*also words* | `(s: text) -> texts` | Split a text into words separated by any run of whitespace. | series |
| `word_count` | `(s: text) -> int` | Number of whitespace-separated words. | pure |
| `wrap_text` | `(s: text, width: int) -> texts` | Break a text into lines of at most width characters at word boundaries. | series |

### text/style

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `camel_case` | `(s: text) -> text` | Convert text to camelCase: first word lower case, the others capitalized. | pure |
| `constant_case` <br>*also screaming_snake_case* | `(s: text) -> text` | Convert text to CONSTANT_CASE: upper-case words joined by underscores. | pure |
| `dot_case` | `(s: text) -> text` | Convert text to dot.case: lower-case words joined by dots. | pure |
| `kebab_case` | `(s: text) -> text` | Convert text to kebab-case: lower-case words joined by hyphens. | pure |
| `normalize_whitespace` <br>*also squeeze_whitespace* | `(s: text) -> text` | Trim a text and squeeze every run of whitespace into a single space. | pure |
| `pascal_case` <br>*also upper_camel_case* | `(s: text) -> text` | Convert text to PascalCase: every word capitalized and joined. | pure |
| `remove_accents` <br>*also strip_accents, unaccent* | `(s: text) -> text` | Replace accented letters with their plain ASCII letters (Latin scripts). | pure |
| `slugify` | `(s: text, sep: text = "-") -> text` | Make a URL- and file-name-safe slug: lower case ASCII letters and digits joined by sep. | pure |
| `snake_case` | `(s: text) -> text` | Convert text to snake_case: lower-case words joined by underscores. | pure |

### text/trim

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `lstrip_chars` | `(s: text, chars: text) -> text` | Remove any of the given characters from the start of a text. | pure |
| `ltrim` <br>*also lstrip, trim_start* | `(s: text) -> text` | Remove whitespace from the start of a text. | pure |
| `remove_prefix` | `(s: text, prefix: text) -> text` | Remove a prefix once if the text starts with it, else return the text unchanged. | pure |
| `remove_suffix` | `(s: text, suffix: text) -> text` | Remove a suffix once if the text ends with it, else return the text unchanged. | pure |
| `rstrip_chars` | `(s: text, chars: text) -> text` | Remove any of the given characters from the end of a text. | pure |
| `rtrim` <br>*also rstrip, trim_end* | `(s: text) -> text` | Remove whitespace from the end of a text. | pure |
| `strip_chars` | `(s: text, chars: text) -> text` | Remove any of the given characters from both ends of a text. | pure |
| `trim` <br>*also strip* | `(s: text) -> text` | Remove whitespace from both ends of a text. | pure |

## timeseries

### timeseries/ar

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `ar_burg` | `(x: series, order: int, demean: bool = true) -> series` | AR(p) coefficients by Burg's method (minimises forward plus backward prediction error). | series |
| `ar_burg_sigma2` | `(x: series, order: int, demean: bool = true) -> float` | Innovation variance of the Burg AR(p) fit. | series |
| `ar_forecast` | `(x: series, phi: series, intercept: float, steps: int) -> series` | Multi-step forecasts of an AR model from the end of the series. | series |
| `ar_information_criteria` | `(x: series, max_order: int, criterion: text = "aic") -> series` | Information criterion of the AR(0..max_order) models on a common sample. | series |
| `ar_is_stationary` | `(phi: series) -> bool` | Are all roots of 1 - phi_1 z - ... - phi_p z^p outside the unit circle? | series |
| `ar_ols` | `(x: series, order: int, intercept: bool = true) -> series` | AR(p) by conditional least squares: [intercept, phi_1..phi_p] (just the phi's without intercept). | series |
| `ar_ols_sigma2` | `(x: series, order: int, intercept: bool = true) -> float` | Residual variance of the least-squares AR(p) fit (divisor = rows used, the maximum-likelihood form). | series |
| `ar_order_select` | `(x: series, max_order: int, criterion: text = "aic") -> float` | AR order 0..max_order with the smallest information criterion. | series |
| `ar_residuals` | `(x: series, phi: series, intercept: float = 0.0) -> series` | One-step AR residuals x_t - intercept - sum phi_i x_{t-i}; NaN for the first p rows. | series |
| `ar_yule_walker` | `(x: series, order: int, method: text = "mle") -> series` | AR(p) coefficients from the Yule-Walker equations of the demeaned series. | series |
| `ar_yule_walker_sigma2` | `(x: series, order: int, method: text = "mle") -> float` | Innovation variance of the Yule-Walker AR(p) fit. | series |
| `ma_is_invertible` | `(theta: series) -> bool` | Are all roots of 1 + theta_1 z + ... + theta_q z^q outside the unit circle? | series |

### timeseries/arma

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `arima_css_fit` | `(x: series, p: int, d: int, q: int, include_mean: bool = true) -> series` | ARIMA(p, d, q) by conditional sum of squares on the d-times differenced series. | series |
| `arima_css_forecast` | `(x: series, p: int, d: int, q: int, steps: int, include_mean: bool = true) -> series` | Forecasts of the levels from an ARIMA(p, d, q) fitted by conditional sum of squares. | series |
| `arma_acf` | `(phi: series, theta: series, nlags: int) -> series` | Theoretical autocorrelations at lags 0..nlags of a stationary ARMA(p, q) process. | series |
| `arma_css_fit` | `(x: series, p: int, q: int, include_mean: bool = true) -> series` | ARMA(p, q) by minimising the conditional sum of squares: [mean, phi_1..phi_p, theta_1..theta_q]. | series |
| `arma_css_residuals` | `(x: series, phi: series, theta: series, mean: float = 0.0) -> series` | Innovations of an ARMA(p, q) model by the conditional recursion; NaN for the first p rows. | series |
| `arma_css_sigma2` | `(x: series, p: int, q: int, include_mean: bool = true) -> float` | Innovation variance CSS / (n - p) of the conditional-sum-of-squares ARMA fit. | series |
| `arma_forecast` | `(x: series, phi: series, theta: series, mean: float, steps: int) -> series` | Forecasts x_{n+1..n+steps} of an ARMA model with the given parameters. | series |
| `arma_impulse_response` | `(phi: series, theta: series, n: int) -> series` | MA(infinity) weights psi_0..psi_{n-1} of an ARMA(p, q) process. | series |

### timeseries/autocorrelation

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `acf` | `(x: series, nlags: int, adjusted: bool = false) -> series` | Sample autocorrelation function at lags 0..nlags. | series |
| `acf_std_errors` | `(x: series, nlags: int) -> series` | Bartlett standard errors of the sample autocorrelations at lags 0..nlags. | series |
| `acovf` | `(x: series, nlags: int, adjusted: bool = false, demean: bool = true) -> series` | Sample autocovariance at lags 0..nlags. | series |
| `ccf` | `(x: series, y: series, nlags: int, adjusted: bool = true) -> series` | Cross-correlation corr(x[t + k], y[t]) at lags 0..nlags. | series |
| `ccf_two_sided` | `(x: series, y: series, max_lag: int, adjusted: bool = true) -> series` | Cross-correlation at lags -max_lag..max_lag (2 max_lag + 1 values). | series |
| `levinson_durbin_ar` | `(acov: series, order: int) -> series` | AR coefficients of the Yule-Walker fit to autocovariances gamma(0..p) by Levinson-Durbin. | series |
| `levinson_durbin_sigma2` | `(acov: series, order: int) -> float` | Innovation variance of the order-p Levinson-Durbin AR fit. | series |
| `pacf` | `(x: series, nlags: int, method: text = "ywm") -> series` | Partial autocorrelation function at lags 0..nlags by Levinson-Durbin. | series |

### timeseries/cointegration

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `engle_granger_test` | `(y: series, x: series, regression: text = "c", max_lag: int = -1, autolag: text = "aic") -> (statistic: float, p_value: float, used_lag: float)` | Engle-Granger two-step cointegration test of y on one regressor x. | series |
| `granger_causality_test` | `(y: series, x: series, lags: int) -> (f: float, f_p_value: float, chi2: float, chi2_p_value: float)` | Granger causality test: do lagged values of x help predict y? | series |

### timeseries/decomposition

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `seasonal_adjust` | `(x: series, period: int, model: text = "additive") -> series` | Seasonally adjusted series: x minus (additive) or divided by (multiplicative) the seasonal factors. | series |
| `seasonal_decompose` | `(x: series, period: int, model: text = "additive", extrapolate: bool = false) -> (trend: series, seasonal: series, resid: series)` | Classical moving-average decomposition into trend, seasonal and residual series. | series |
| `seasonal_indices` | `(x: series, period: int, model: text = "additive") -> series` | The `period` seasonal factors (additive offsets or multiplicative ratios) of the classical fit. | series |
| `seasonal_strength` | `(x: series, period: int, seasonal: int = 7) -> float` | Strength of seasonality in [0, 1]: 1 - Var(resid) / Var(seasonal + resid) from an STL fit. | series |
| `stl_decompose` | `(x: series, period: int, seasonal: int = 7, trend: int = 0, low_pass: int = 0, robust: bool = false) -> (trend: series, seasonal: series, resid: series)` | STL decomposition (seasonal-trend by loess) with a slowly evolving seasonal pattern. | series |
| `trend_strength` | `(x: series, period: int, seasonal: int = 7) -> float` | Strength of trend in [0, 1]: 1 - Var(resid) / Var(trend + resid) from an STL fit. | series |

### timeseries/diagnostics

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `arch_lm_test` | `(resid: series, lags: int) -> (lm: float, lm_p_value: float, f: float, f_p_value: float)` | Engle's ARCH-LM test for conditional heteroskedasticity (volatility clustering) in residuals. | series |
| `breusch_godfrey_test` | `(x: matrix, y: series, lags: int, intercept: bool = true) -> (lm: float, lm_p_value: float, f: float, f_p_value: float)` | Breusch-Godfrey LM test for serial correlation up to order `lags` in OLS residuals. | series |

### timeseries/filter

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `baxter_king_filter` | `(x: series, low: float = 6.0, high: float = 32.0, k: int = 12) -> series` | Baxter-King band-pass filter: the part of the series with cycles between `low` and `high` rows. | series |
| `christiano_fitzgerald_filter` | `(x: series, low: float = 6.0, high: float = 32.0, drift: bool = true) -> (cycle: series, trend: series)` | Christiano-Fitzgerald band-pass filter: cycle between `low` and `high` rows, and the rest as trend. | series |
| `convolution_filter` | `(x: series, filt: series, sides: int = 2) -> series` | Linear convolution filter (moving-average weights) with NaN at the unusable edges. | series |
| `hp_filter` | `(x: series, lambda: float = 1600.0) -> (trend: series, cycle: series)` | Hodrick-Prescott filter: smooth trend and the cycle around it. | series |
| `recursive_filter` | `(x: series, ar_coeffs: series) -> series` | Recursive filter y[t] = x[t] + a1 y[t-1] + ... + ap y[t-p] with zero initial values. | series |
| `recursive_filter_init` | `(x: series, ar_coeffs: series, init: series) -> series` | Recursive filter with initial values init = [y[-1], y[-2], ..., y[-p]]. | series |
| `savgol_filter` | `(x: series, window: int, polyorder: int, deriv: int = 0, delta: float = 1.0) -> series` | Savitzky-Golay smoothing or derivative: local least-squares polynomial over a sliding odd window. | series |
| `whittaker_smooth` | `(y: series, lambda: float, order: int = 2) -> series` | Whittaker-Eilers penalised smoother: balances fit against the roughness of the order-th differences. | series |

### timeseries/forecast_accuracy

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `forecast_bias` | `(actual: series, forecast: series) -> float` | Mean forecast error f - a (positive: forecasts too high). | series |
| `mae` | `(actual: series, forecast: series) -> float` | Mean absolute error of forecasts. | series |
| `mape` | `(actual: series, forecast: series) -> float` | Mean absolute percentage error in percent (pairs with a zero actual are skipped). | series |
| `mase` | `(actual: series, forecast: series, train: series, m: int = 1) -> float` | Mean absolute scaled error against the in-sample (seasonal) naive forecast. | series |
| `mse` | `(actual: series, forecast: series) -> float` | Mean squared error of forecasts. | series |
| `pinball_loss` | `(actual: series, forecast: series, tau: float = 0.5) -> float` | Mean pinball (quantile) loss of quantile forecasts at level tau. | series |
| `rmse` | `(actual: series, forecast: series) -> float` | Root mean squared error of forecasts. | series |
| `smape` | `(actual: series, forecast: series) -> float` | Symmetric mean absolute percentage error in percent (0 to 200). | series |
| `theil_u1` | `(actual: series, forecast: series) -> float` | Theil's inequality coefficient U1 in [0, 1] (0 = perfect). | series |
| `theil_u2` | `(actual: series, forecast: series) -> float` | Theil's U2: forecast error relative to the naive no-change forecast (below 1 beats the random walk). | series |
| `tracking_signal` | `(actual: series, forecast: series) -> float` | Tracking signal: cumulative error sum (a - f) divided by the mean absolute error. | series |

### timeseries/long_memory

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `hurst_dfa` | `(x: series, min_window: int = 8) -> float` | Scaling exponent alpha of detrended fluctuation analysis (DFA-1) of a series of increments. | series |
| `hurst_rs` | `(x: series, min_window: int = 8) -> float` | Hurst exponent by rescaled-range (R/S) analysis of a series of increments. | series |
| `variance_ratio_test` | `(x: series, q: int) -> (vr: float, z: float, z_robust: float, p_value: float)` | Lo-MacKinlay variance ratio test of the random walk for a (log) price series at horizon q. | series |

### timeseries/mean_reversion

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `half_life_ou` | `(x: series) -> float` | Half-life of mean reversion in rows, -ln 2 / ln(phi), from the AR(1) coefficient of x_t on x_{t-1}. | series |
| `ou_fit` | `(x: series, dt: float = 1.0) -> (theta: float, mu: float, sigma: float, half_life: float)` | Ornstein-Uhlenbeck fit dX = theta (mu - X) dt + sigma dW by the exact AR(1) discretisation. | series |
| `rolling_half_life` | `(x: float, n: int = 100) -> float` | Rolling half-life of mean reversion (in rows) from an AR(1) regression over the last n changes. | stream |

### timeseries/outliers

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `esd_outlier_count` | `(x: series, max_outliers: int, alpha: float = 0.05) -> float` | Generalized ESD test (Rosner): number of outliers, up to max_outliers, in a roughly normal sample. | series |
| `grubbs_outlier_test` | `(x: series, alpha: float = 0.05, side: text = "two-sided") -> (g: float, critical_value: float, p_value: float, index: float)` | Grubbs test for a single outlier in an approximately normal sample. | series |

### timeseries/smoothing

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `holt_fit` | `(x: series, damped: bool = false) -> (alpha: float, beta: float, phi: float, sse: float)` | Least-squares smoothing parameters of Holt's method (alpha, beta, phi, SSE). | series |
| `holt_forecast` | `(x: series, alpha: float, beta: float, steps: int, phi: float = 1.0) -> series` | Forecasts of Holt's (damped) linear trend method. | series |
| `holt_smooth` | `(x: series, alpha: float, beta: float, phi: float = 1.0) -> (level: series, trend: series)` | Holt's linear trend method (damped when phi < 1): level and trend after each observation. | series |
| `holt_winters_fit` | `(x: series, period: int, seasonal: text = "add", damped: bool = false) -> (alpha: float, beta: float, gamma: float, phi: float, sse: float)` | Least-squares Holt-Winters parameters (alpha, beta, gamma, phi, SSE). | series |
| `holt_winters_forecast` | `(x: series, period: int, alpha: float, beta: float, gamma: float, steps: int, seasonal: text = "add", phi: float = 1.0) -> series` | Holt-Winters forecasts for the next steps rows. | series |
| `holt_winters_smooth` | `(x: series, period: int, alpha: float, beta: float, gamma: float, seasonal: text = "add", phi: float = 1.0) -> (level: series, trend: series, season: series)` | Holt-Winters (additive trend, additive or multiplicative season): level, trend, season per row. | series |
| `ses_fit` | `(x: series) -> (alpha: float, sse: float)` | Smoothing constant alpha minimising the one-step squared error of simple exponential smoothing. | series |
| `ses_forecast` | `(x: series, alpha: float, steps: int) -> series` | Flat forecasts equal to the last smoothed level. | series |
| `ses_smooth` | `(x: series, alpha: float) -> series` | Simple exponential smoothing level l_t = alpha x_t + (1 - alpha) l_{t-1}, starting at l_0 = x_0. | series |

### timeseries/state_space

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `local_level_filter` | `(x: series, sigma2_obs: float, sigma2_level: float) -> (level: series, variance: series)` | Kalman filter of the local level model (random walk plus noise): filtered level and its variance. | series |
| `local_level_fit` | `(x: series) -> (sigma2_obs: float, sigma2_level: float, loglik: float)` | Maximum-likelihood variances of the local level model. | series |
| `local_level_forecast` | `(x: series, sigma2_obs: float, sigma2_level: float, steps: int) -> (mean: series, variance: series)` | Forecast of y for the next `steps` rows from the local level model: flat mean and growing variance. | series |
| `local_level_loglik` | `(x: series, sigma2_obs: float, sigma2_level: float) -> float` | Gaussian log-likelihood of the local level model for given variances. | series |
| `local_level_running` | `(x: float, sigma2_obs: float, sigma2_level: float) -> float` | Online Kalman-filtered level of the local level model (a variable-gain exponential smoother). | stream |
| `local_level_smooth` | `(x: series, sigma2_obs: float, sigma2_level: float) -> (level: series, variance: series)` | Kalman smoother of the local level model: level estimate using the whole sample, and its variance. | series |
| `local_linear_trend_filter` | `(x: series, sigma2_obs: float, sigma2_level: float, sigma2_slope: float) -> (level: series, slope: series)` | Kalman filter of the local linear trend model: filtered level and slope (trend per row). | series |
| `local_linear_trend_fit` | `(x: series) -> (sigma2_obs: float, sigma2_level: float, sigma2_slope: float, loglik: float)` | Maximum-likelihood variances of the local linear trend model. | series |
| `local_linear_trend_forecast` | `(x: series, sigma2_obs: float, sigma2_level: float, sigma2_slope: float, steps: int) -> (mean: series, variance: series)` | Forecast of y for the next `steps` rows from the local linear trend model (mean and variance). | series |
| `local_linear_trend_loglik` | `(x: series, sigma2_obs: float, sigma2_level: float, sigma2_slope: float) -> float` | Gaussian log-likelihood of the local linear trend model for given variances. | series |
| `local_linear_trend_running` | `(x: float, sigma2_obs: float, sigma2_level: float, sigma2_slope: float) -> (level: float, slope: float)` | Online Kalman-filtered level and slope of the local linear trend model. | stream |
| `local_linear_trend_smooth` | `(x: series, sigma2_obs: float, sigma2_level: float, sigma2_slope: float) -> (level: series, slope: series)` | Kalman smoother of the local linear trend model: level and slope using the whole sample. | series |

### timeseries/structural_change

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `chow_test` | `(x: matrix, y: series, split: int, intercept: bool = true) -> (f: float, p_value: float, df1: float, df2: float)` | Chow test for a structural break in a linear regression at a known row. | series |
| `cusum_filter` | `(x: series, target: float, k: float) -> (upper: series, lower: series)` | Tabular (Page) CUSUM: upper and lower one-sided cumulative sums for detecting mean shifts. | series |
| `cusum_ols_test` | `(resid: series, ddof: int = 0) -> (statistic: float, p_value: float)` | OLS-CUSUM test of parameter stability on regression residuals. | series |

### timeseries/transform

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `detrend` | `(x: series, degree: int = 1) -> series` | Residuals of x after removing a least-squares polynomial trend in the row index. | series |
| `difference` | `(x: series, lag: int = 1, order: int = 1) -> series` | Lag difference (1 - B^lag)^order of a series; the first lag * order rows are NaN. | series |
| `lag_matrix` | `(x: series, maxlag: int, include_current: bool = false) -> matrix` | Matrix of lagged copies of a series: column j - 1 is x lagged by j (NaN where unavailable). | series |
| `seasonal_difference` | `(x: series, period: int, order: int = 1) -> series` | Seasonal difference x[t] - x[t - period] (repeated order times); leading rows are NaN. | series |
| `shift_series` | `(x: series, k: int) -> series` | Shift a series by k rows: out[t] = x[t - k] (k > 0 lags, k < 0 leads), vacated rows NaN. | series |
| `undifference` | `(d: series, initial: series, lag: int = 1) -> series` | Invert one lag-difference: rebuild the levels from differences and the first lag levels. | series |

### timeseries/unit_root

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `adf_test` | `(x: series, max_lag: int = -1, regression: text = "c", autolag: text = "aic") -> (statistic: float, p_value: float, used_lag: float, nobs: float)` | Augmented Dickey-Fuller unit-root test with automatic lag selection and MacKinnon p-values. | series |
| `kpss_test` | `(x: series, regression: text = "c", lags: int = -1) -> (statistic: float, p_value: float, lags: float)` | KPSS stationarity test (null: stationary around a constant or a linear trend). | series |
| `mackinnon_critical_values` | `(nobs: float, regression: text = "c", n_series: int = 1) -> (crit_1pct: float, crit_5pct: float, crit_10pct: float)` | MacKinnon (2010) finite-sample critical values of the Dickey-Fuller t statistic at 1%, 5%, 10%. | pure |
| `mackinnon_pvalue` | `(stat: float, regression: text = "c", n_series: int = 1) -> float` | MacKinnon (1994) approximate p-value of a Dickey-Fuller type t statistic. | pure |

### timeseries/volatility

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `garch11_fit` | `(r: series, demean: bool = true) -> (omega: float, alpha: float, beta: float, log_likelihood: float)` | Gaussian quasi-maximum-likelihood GARCH(1,1) fit: omega, alpha, beta and the log-likelihood. | series |
| `garch11_forecast` | `(r: series, omega: float, alpha: float, beta: float, steps: int) -> series` | Variance forecasts sigma2_{n+1..n+steps} of a GARCH(1,1) model. | series |
| `garch11_log_likelihood` | `(r: series, omega: float, alpha: float, beta: float) -> float` | Gaussian log-likelihood of a GARCH(1,1) model for zero-mean returns. | series |
| `garch11_running_variance` | `(r: float, omega: float, alpha: float, beta: float) -> float` | GARCH(1,1) conditional variance stream (uses earlier returns, starts at the long-run variance). | stream |
| `garch11_unconditional_variance` | `(omega: float, alpha: float, beta: float) -> float` | Long-run variance omega / (1 - alpha - beta) of a GARCH(1,1) model. | pure |
| `garch11_variance` | `(r: series, omega: float, alpha: float, beta: float) -> series` | Conditional variances of a GARCH(1,1) model sigma2_t = omega + alpha r_{t-1}^2 + beta sigma2_{t-1}. | series |
| `riskmetrics_variance` | `(r: series, lambda: float = 0.94) -> series` | RiskMetrics / EWMA variance lambda sigma2_{t-1} + (1 - lambda) r_t^2 of zero-mean returns. | series |

## trend

### trend/directional

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `adx` | `(high: float, low: float, close: float, n: int = 14) -> float` | Average directional index: Wilder-smoothed DX, trend strength 0 to 100. | stream |
| `adxr` | `(high: float, low: float, close: float, n: int = 14) -> float` | ADX rating: average of ADX and the ADX from n - 1 rows earlier. | stream |
| `dmi` | `(high: float, low: float, close: float, n: int = 14) -> (plus_di: float, minus_di: float, adx: float)` | Directional movement system in one call: (+DI, -DI, ADX). | stream |
| `dx` | `(high: float, low: float, close: float, n: int = 14) -> float` | Directional movement index DX: 100 \|+DI - -DI\| / (+DI + -DI). | stream |
| `minus_di` <br>*also di_minus* | `(high: float, low: float, close: float, n: int = 14) -> float` | Minus directional indicator -DI: smoothed downward movement over smoothed true range (0 to 100). | stream |
| `plus_di` <br>*also di_plus* | `(high: float, low: float, close: float, n: int = 14) -> float` | Plus directional indicator +DI: smoothed upward movement over smoothed true range (0 to 100). | stream |

### trend/moving_average

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `alma` | `(x: float, n: int, offset: float = 0.85, sigma: float = 6) -> float` | Arnaud Legoux moving average (Gaussian-weighted, shiftable). | stream |
| `butterworth2` | `(x: float, n: int) -> float` | Ehlers' 2-pole Butterworth low-pass filter. | stream |
| `butterworth3` | `(x: float, n: int) -> float` | Ehlers' 3-pole Butterworth low-pass filter. | stream |
| `dema` | `(x: float, n: int) -> float` | Double exponential moving average (less lag than an EMA). | stream |
| `dwma` | `(x: float, n: int) -> float` | Double weighted moving average: WMA of the WMA. | stream |
| `ehma` | `(x: float, n: int) -> float` | Hull moving average built from EMAs. | stream |
| `ema` <br>*also exponential_moving_average* | `(x: float, n: int) -> float` | Exponential moving average (alpha = 2/(n+1), SMA-seeded). | stream |
| `ema_alpha` | `(x: float, alpha: float) -> float` | Exponential average with an explicit smoothing factor alpha, started at the first value. | stream |
| `frama` | `(x: float, n: int) -> float` | Ehlers' fractal adaptive moving average (single series). | stream |
| `fwma` | `(x: float, n: int) -> float` | Fibonacci-weighted moving average. | stream |
| `gaussian_filter` | `(x: float, n: int, poles: int = 2) -> float` | Ehlers' Gaussian low-pass filter (1 to 4 poles). | stream |
| `hma` | `(x: float, n: int) -> float` | Hull moving average: smooth with very little lag. | stream |
| `hwma` | `(x: float, na: float = 0.2, nb: float = 0.1, nc: float = 0.1) -> float` | Holt-Winters moving average (level, velocity and acceleration). | stream |
| `kama` | `(x: float, n: int, fast: int = 2, slow: int = 30) -> float` | Kaufman adaptive moving average. | stream |
| `laguerre_filter` | `(x: float, gamma: float = 0.5) -> float` | Ehlers' Laguerre filter (four-element Laguerre polynomial smoother). | stream |
| `lsma` <br>*also linreg, linear_regression* | `(x: float, n: int, offset: int = 0) -> float` | Least-squares moving average (end point of the regression line). | stream |
| `ma_envelope` <br>*also envelope* | `(x: float, n: int, pct: float) -> (middle: float, upper: float, lower: float)` | SMA with fixed-percentage bands. | stream |
| `mcginley` | `(x: float, n: int) -> float` | McGinley Dynamic: a self-adjusting moving average. | stream |
| `midpoint` | `(x: float, n: int) -> float` | Middle of the highest and lowest value of the last n. | stream |
| `midprice` | `(high: float, low: float, n: int) -> float` | Middle of the highest high and lowest low of the last n. | stream |
| `pwma` | `(x: float, n: int) -> float` | Pascal-weighted moving average (binomial weights). | stream |
| `sinwma` | `(x: float, n: int) -> float` | Sine-weighted moving average. | stream |
| `sma` <br>*also simple_moving_average, ma* | `(x: float, n: int) -> float` | Simple moving average of the last n values. | stream |
| `smma` <br>*also rma, wilder_ma, wilders* | `(x: float, n: int) -> float` | Wilder's smoothed moving average (alpha = 1/n). | stream |
| `supersmoother` | `(x: float, n: int) -> float` | Ehlers' 2-pole SuperSmoother. | stream |
| `swma` | `(x: float) -> float` | Symmetrically weighted 4-bar moving average. | stream |
| `t3` | `(x: float, n: int, vfactor: float = 0.7) -> float` | Tillson T3 moving average. | stream |
| `tema` | `(x: float, n: int) -> float` | Triple exponential moving average. | stream |
| `trima` <br>*also tma* | `(x: float, n: int) -> float` | Triangular moving average (SMA of an SMA). | stream |
| `ultimate_smoother` | `(x: float, n: int) -> float` | Ehlers' Ultimate Smoother (zero lag in the passband). | stream |
| `vidya` | `(x: float, n: int, cmo_n: int = 9) -> float` | Chande's variable index dynamic average. | stream |
| `vwma` | `(x: float, volume: float, n: int) -> float` | Volume-weighted moving average. | stream |
| `wma` <br>*also weighted_moving_average* | `(x: float, n: int) -> float` | Linearly weighted moving average (weights 1..n, newest heaviest). | stream |
| `zlema` | `(x: float, n: int) -> float` | Zero-lag exponential moving average. | stream |

### trend/overlay

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `chandelier_exit` | `(high: float, low: float, close: float, n: int = 22, mult: float = 3.0) -> (long_exit: float, short_exit: float)` | Chandelier exit: highest high - mult * ATR and lowest low + mult * ATR. | stream |
| `ichimoku` <br>*also ichimoku_cloud* | `(high: float, low: float, tenkan: int = 9, kijun: int = 26, senkou_b: int = 52, displacement: int = 26) -> (tenkan: float, kijun: float, span_a: float, span_b: float)` | Ichimoku lines (tenkan, kijun, senkou span A and B) as drawn at the current row. | stream |
| `ichimoku_kijun` | `(high: float, low: float, tenkan: int = 9, kijun: int = 26, senkou_b: int = 52, displacement: int = 26) -> float` | Ichimoku base line (kijun-sen): midpoint of the kijun-row range. | stream |
| `ichimoku_span_a` | `(high: float, low: float, tenkan: int = 9, kijun: int = 26, senkou_b: int = 52, displacement: int = 26) -> float` | Ichimoku leading span A: (tenkan + kijun) / 2 shifted forward by displacement. | stream |
| `ichimoku_span_b` | `(high: float, low: float, tenkan: int = 9, kijun: int = 26, senkou_b: int = 52, displacement: int = 26) -> float` | Ichimoku leading span B: midpoint of the senkou_b-row range, shifted by displacement. | stream |
| `ichimoku_tenkan` | `(high: float, low: float, tenkan: int = 9, kijun: int = 26, senkou_b: int = 52, displacement: int = 26) -> float` | Ichimoku conversion line (tenkan-sen): midpoint of the tenkan-row range. | stream |
| `parabolic_sar` <br>*also psar, sar* | `(high: float, low: float, step: float = 0.02, max_step: float = 0.2) -> float` | Wilder's parabolic stop-and-reverse (SAR) trailing stop. | stream |
| `supertrend` | `(high: float, low: float, close: float, n: int = 10, mult: float = 3.0) -> (line: float, direction: float)` | Supertrend line and direction (+1 up, -1 down) from ATR bands. | stream |
| `supertrend_direction` | `(high: float, low: float, close: float, n: int = 10, mult: float = 3.0) -> float` | Supertrend direction: +1 uptrend, -1 downtrend. | stream |
| `supertrend_line` | `(high: float, low: float, close: float, n: int = 10, mult: float = 3.0) -> float` | Supertrend line only (the active ATR band). | stream |

### trend/regression

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `linreg_angle` | `(x: float, n: int = 14) -> float` | Angle in degrees of the n-row least-squares regression line: atan(slope). | stream |
| `linreg_channel` | `(x: float, n: int = 20, k: float = 2.0) -> (upper: float, middle: float, lower: float)` | Linear regression channel: fitted value +/- k residual standard deviations. | stream |

### trend/structure

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `swing_high` <br>*also pivot_high, fractal_high* | `(high: float, left: int = 2, right: int = 2) -> float` | Confirmed swing high: the high `right` rows ago if above its left rows and not below its right rows. | stream |
| `swing_low` <br>*also pivot_low, fractal_low* | `(low: float, left: int = 2, right: int = 2) -> float` | Confirmed swing low: the low `right` rows ago if below its left rows and not above its right rows. | stream |

### trend/trend_strength

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `efficiency_ratio` <br>*also er* | `(x: float, n: int = 10) -> float` | Kaufman efficiency ratio: net change over n rows / sum of absolute changes (0 to 1). | stream |
| `vhf` | `(x: float, n: int = 28) -> float` | Vertical horizontal filter: (highest - lowest) / sum of absolute changes over n rows. | stream |

## units

### units/convert

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `convert` | `(value: float, from_unit: text, to_unit: text) -> float` | Convert a value between units of the same dimension (length, mass, time, temperature, data, ...). | pure |
| `convert_text` | `(quantity: text, to_unit: text) -> float` | Parse a quantity such as "5 km" or "72 degF" and convert it to to_unit. | pure |
| `parse_quantity` | `(text: text) -> (value: float, unit: text)` | Split a quantity like "5 km" or "-3.2e2kg" into its number and unit text. | pure |
| `unit_dimension` | `(unit: text) -> text` | Dimension name of a unit ("length", "mass", "temperature", "data", ...), empty for an unknown unit. | pure |
| `unit_dimensions` | `() -> texts` | All dimension names known to the unit table. | pure |
| `unit_factor` | `(unit: text) -> float` | Multiplier that converts one unit to the SI base unit of its dimension (m, kg, s, Pa, J, W, ...). | pure |
| `units_of` | `(dimension: text) -> texts` | Canonical unit symbols of a dimension, e.g. "length" or "pressure" (empty for an unknown dimension). | pure |

### units/format

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `format_bytes_si` | `(n: float, decimals: int = 1) -> text` | Format a byte count with decimal prefixes: "1.5 GB" (powers of 1000). | pure |

### units/physics

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `db_from_ratio` | `(ratio: float, power: bool = false) -> float` | Decibels from a ratio: 20 log10 for amplitudes, 10 log10 for powers. | pure |
| `de_broglie_wavelength` | `(mass_kg: float, speed: float) -> float` | Non-relativistic de Broglie wavelength h / (m v) in metres. | pure |
| `doppler_frequency` | `(frequency: float, source_speed: float, observer_speed: float, wave_speed: float = 343.0) -> float` | Observed frequency f (c + v_observer) / (c - v_source); speeds positive when approaching. | pure |
| `escape_velocity` | `(mass_kg: float, radius_m: float) -> float` | Escape velocity sqrt(2 G M / r) in m/s from the surface of a body. | pure |
| `ideal_gas_pressure` | `(moles: float, temperature_k: float, volume_m3: float) -> float` | Pressure n R T / V of an ideal gas in pascal. | pure |
| `kinetic_energy` | `(mass: float, speed: float) -> float` | Kinetic energy m v^2 / 2 in joules (kg, m/s). | pure |
| `orbital_period` | `(semi_major_axis_m: float, central_mass_kg: float) -> float` | Orbital period 2 pi sqrt(a^3 / (G M)) in seconds (Kepler third law). | pure |
| `planck_energy` | `(frequency_hz: float) -> float` | Photon energy h f in joules. | pure |
| `potential_energy` | `(mass: float, height: float, g: float = 9.80665) -> float` | Gravitational potential energy m g h in joules (kg, m, m/s^2). | pure |
| `projectile_range` | `(speed: float, angle_deg: float, g: float = 9.80665, height0: float = 0.0) -> float` | Horizontal range of a projectile launched at a speed and angle above horizontal, until it lands. | pure |
| `ratio_from_db` | `(db: float, power: bool = false) -> float` | Ratio from decibels: 10^(dB / 20) for amplitudes, 10^(dB / 10) for powers. | pure |
| `reynolds_number` | `(density: float, velocity: float, length: float, viscosity: float) -> float` | Reynolds number rho v L / mu of a flow (dynamic viscosity in Pa s). | pure |
| `spl_db` | `(pressure_pa: float, reference_pa: float = 0.00002) -> float` | Sound pressure level 20 log10(p / p_ref) in dB for an RMS pressure in pascal. | pure |
| `stefan_boltzmann_power` | `(temperature_k: float, area_m2: float, emissivity: float = 1.0) -> float` | Radiated power epsilon sigma A T^4 in watts (Stefan-Boltzmann law). | pure |
| `steinhart_hart_coefficients` | `(r1: float, t1: float, r2: float, t2: float, r3: float, t3: float) -> (a: float, b: float, c: float)` | Steinhart-Hart (a, b, c) from three (resistance, temperature in kelvin) calibration points. | pure |
| `steinhart_hart_temperature` | `(resistance: float, a: float, b: float, c: float) -> float` | Thermistor temperature in kelvin from resistance with the Steinhart-Hart equation. | pure |

## volatility

### volatility/bands

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `bb_lower` <br>*also bollinger_lower* | `(x: float, n: int = 20, k: float = 2.0) -> float` | Lower Bollinger band: SMA(n) - k population standard deviations. | stream |
| `bb_upper` <br>*also bollinger_upper* | `(x: float, n: int = 20, k: float = 2.0) -> float` | Upper Bollinger band: SMA(n) + k population standard deviations. | stream |
| `bbands_width` <br>*also bb_width, bollinger_bandwidth* | `(x: float, n: int = 20, k: float = 2.0) -> float` | Bollinger bandwidth in percent: 100 * (upper - lower) / middle. | stream |
| `bollinger` <br>*also bbands, bollinger_bands* | `(x: float, n: int = 20, k: float = 2.0) -> (upper: float, middle: float, lower: float)` | Bollinger bands: SMA(n) +/- k population standard deviations. | stream |
| `donchian` <br>*also donchian_channel* | `(high: float, low: float, n: int = 20) -> (upper: float, middle: float, lower: float)` | Donchian channel: highest high, midpoint and lowest low of the last n rows. | stream |
| `keltner` <br>*also keltner_channel* | `(high: float, low: float, close: float, n: int = 20, atr_n: int = 10, mult: float = 2.0) -> (upper: float, middle: float, lower: float)` | Keltner channel: EMA(close, n) +/- mult * Wilder ATR(atr_n). | stream |
| `percent_b` <br>*also bb_percent_b, bollinger_percent_b* | `(x: float, n: int = 20, k: float = 2.0) -> float` | Bollinger %B: position of x between the lower (0) and upper (1) band. | stream |
| `squeeze_on` <br>*also squeeze* | `(high: float, low: float, close: float, n: int = 20, bb_k: float = 2.0, kc_mult: float = 1.5) -> float` | Squeeze flag: 1 when the Bollinger bands lie inside the Keltner channel, else 0. | stream |

### volatility/drawdown

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `rolling_ulcer_index` <br>*also rolling_ulcer* | `(x: float, n: int = 14) -> float` | Rolling Ulcer index: RMS of percent drawdowns from the n-row high. | stream |

### volatility/estimator

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `garman_klass` <br>*also garman_klass_volatility* | `(open: float, high: float, low: float, close: float, n: int, periods: float = 1.0) -> float` | Garman-Klass OHLC volatility over n rows, optionally annualised. | stream |
| `historical_volatility` <br>*also hist_vol, close_to_close_volatility* | `(x: float, n: int = 20, periods: float = 252.0) -> float` | Close-to-close volatility: sample sd of n log returns times sqrt(periods). | stream |
| `parkinson` <br>*also parkinson_volatility* | `(high: float, low: float, n: int, periods: float = 1.0) -> float` | Parkinson high-low volatility over n rows, optionally annualised. | stream |
| `realized_volatility` <br>*also realized_vol* | `(x: float, n: int = 20, periods: float = 252.0) -> float` | Realised volatility: root mean square of n log returns times sqrt(periods). | stream |
| `rogers_satchell` <br>*also rogers_satchell_volatility* | `(open: float, high: float, low: float, close: float, n: int, periods: float = 1.0) -> float` | Rogers-Satchell drift-independent OHLC volatility over n rows. | stream |
| `yang_zhang` <br>*also yang_zhang_volatility* | `(open: float, high: float, low: float, close: float, n: int, periods: float = 1.0) -> float` | Yang-Zhang volatility: overnight, open-to-close and Rogers-Satchell components. | stream |

### volatility/range

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `atr` <br>*also average_true_range* | `(high: float, low: float, close: float, n: int = 14) -> float` | Average true range with Wilder smoothing (TA-Lib seeding). | stream |
| `atr_sma` | `(high: float, low: float, close: float, n: int = 14) -> float` | Simple moving average of the true range (windowed ATR variant). | stream |
| `chaikin_volatility` | `(high: float, low: float, ema_n: int = 10, roc_n: int = 10) -> float` | Chaikin volatility: percent change of the EMA of the high-low range. | stream |
| `natr` <br>*also normalized_atr* | `(high: float, low: float, close: float, n: int = 14) -> float` | Normalised ATR: 100 * ATR(n) / close, volatility in percent of price. | stream |
| `true_range` <br>*also tr* | `(high: float, low: float, close: float) -> float` | True range of a bar: max(high, previous close) - min(low, previous close). | stream |

## volume

### volume/flow

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `ad_line` <br>*also accumulation_distribution, ad* | `(high: float, low: float, close: float, volume: float) -> float` | Accumulation/distribution line: running sum of money flow multiplier * volume. | stream |
| `chaikin_money_flow` <br>*also cmf* | `(high: float, low: float, close: float, volume: float, n: int = 20) -> float` | Chaikin money flow: sum(CLV * volume) / sum(volume) over n rows (-1 to 1). | stream |
| `chaikin_oscillator` | `(high: float, low: float, close: float, volume: float, fast: int = 3, slow: int = 10) -> float` | Chaikin oscillator: EMA(A/D line, fast) - EMA(A/D line, slow). | stream |
| `ease_of_movement` <br>*also emv* | `(high: float, low: float, volume: float, n: int = 14, scale: float = 10000.0) -> float` | Arms ease of movement: SMA(n) of midpoint move * range * scale / volume. | stream |
| `force_index` | `(close: float, volume: float, n: int = 13) -> float` | Elder force index: EMA(n) of (close - previous close) * volume. | stream |
| `klinger` | `(high: float, low: float, close: float, volume: float, fast: int = 34, slow: int = 55, signal: int = 13) -> (kvo: float, signal: float)` | Klinger volume oscillator and its EMA signal line. | stream |
| `mfi` | `(high: float, low: float, close: float, volume: float, n: int = 14) -> float` | Money flow index: volume-weighted RSI of the typical price (0 to 100). | stream |
| `nvi` | `(close: float, volume: float, start: float = 1000.0) -> float` | Negative volume index: changes with the close only on rows where volume fell. | stream |
| `obv` <br>*also on_balance_volume* | `(close: float, volume: float) -> float` | On-balance volume: running sum of +volume on up closes and -volume on down closes. | stream |
| `pvi` | `(close: float, volume: float, start: float = 1000.0) -> float` | Positive volume index: changes with the close only on rows where volume rose. | stream |
| `relative_volume` <br>*also rvol* | `(volume: float, n: int = 20) -> float` | Relative volume: volume / SMA(volume, n). | stream |
| `volume_oscillator` | `(volume: float, fast: int = 5, slow: int = 10) -> float` | Volume oscillator: 100 (EMA(volume, fast) - EMA(volume, slow)) / EMA(volume, slow). | stream |
| `volume_price_trend` <br>*also vpt, pvt* | `(close: float, volume: float) -> float` | Volume price trend: running sum of volume * percent change of the close. | stream |
| `williams_ad` <br>*also wad* | `(high: float, low: float, close: float) -> float` | Williams accumulation/distribution: cumulative close minus true low/high. | stream |

### volume/vwap

| Function | Signature | What it does | Kind |
|---|---|---|---|
| `rolling_vwap` | `(high: float, low: float, close: float, volume: float, n: int = 20) -> float` | VWAP of the typical price over the last n rows. | stream |
| `vwap` | `(high: float, low: float, close: float, volume: float) -> float` | Cumulative volume-weighted average price of the typical price from the first row. | stream |
| `vwap_anchored` <br>*also avwap* | `(high: float, low: float, close: float, volume: float, anchor: bool) -> float` | VWAP that restarts on every row where the anchor flag is true (e.g. a new session). | stream |
| `vwap_bands` | `(high: float, low: float, close: float, volume: float, k: float = 1.0) -> (upper: float, middle: float, lower: float)` | Cumulative VWAP with bands at +/- k volume-weighted standard deviations. | stream |
| `vwap_price` | `(price: float, volume: float) -> float` | Cumulative volume-weighted average of any price series (e.g. the close). | stream |

## constants

| Name | Value | What it is |
|---|---|---|
| `apery` | 1.20205690315959428539973816151144999  | Apery's constant, zeta(3). |
| `astronomical_unit` | 149597870700.0 m | Astronomical unit (exact). |
| `atomic_mass_unit` | 1.66053906660e-27 kg | Unified atomic mass unit. |
| `avogadro` | 6.02214076e23 1/mol | Avogadro constant (exact). |
| `bohr_radius` | 5.29177210903e-11 m | Bohr radius. |
| `boltzmann` | 1.380649e-23 J/K | Boltzmann constant (exact). |
| `calendar_days_per_year` | 365.0 days | Calendar days per year (crypto and 24/7 markets). |
| `catalan` | 0.915965594177219015054603514932384110  | Catalan's constant. |
| `e` | 2.71828182845904523536028747135266250  | Euler's number, the base of natural logarithms. |
| `earth_radius` | 6371008.8 m | Mean radius of the Earth. |
| `electron_mass` | 9.1093837015e-31 kg | Electron rest mass. |
| `elementary_charge` | 1.602176634e-19 C | Elementary charge (exact). |
| `euler_gamma` | 0.577215664901532860606512090082402431  | Euler-Mascheroni constant. |
| `faraday` | 96485.33212 C/mol | Faraday constant. |
| `fine_structure` | 7.2973525693e-3  | Fine-structure constant. |
| `funding_intervals_per_year_8h` | 1095.0 intervals | Eight-hour funding intervals per year (3 per day x 365). |
| `gas_constant` | 8.314462618 J/(mol K) | Molar gas constant. |
| `globex_minutes_per_day` | 1380.0 minutes | Minutes per CME Globex trading day (23 hours). |
| `gravitational_constant` | 6.67430e-11 m^3/(kg s^2) | Newtonian constant of gravitation. |
| `half_pi` | 1.57079632679489661923132169163975144  | A quarter turn in radians, pi / 2. |
| `hbar` | 1.054571817e-34 J s | Reduced Planck constant, h / 2 pi. |
| `int_invalid` | -9223372036854775808  | Marker (smallest 64-bit int) returned by integer functions for invalid input. |
| `inv_sqrt_2pi` | 0.398942280401432677939946059934381868  | 1 / sqrt(2 pi), the peak of the standard normal density. |
| `invalid_time` | -9223372036854775808 ns | Sentinel returned by time and clock functions when no valid result exists (INT64_MIN). |
| `light_year` | 9460730472580800.0 m | Light year (exact). |
| `ln10` | 2.30258509299404568401799145468436421  | Natural logarithm of 10. |
| `ln2` | 0.693147180559945309417232121458176568  | Natural logarithm of 2. |
| `log10e` | 0.434294481903251827651128918916605082  | Base-10 logarithm of e. |
| `log2e` | 1.44269504088896340735992468100189214  | Base-2 logarithm of e. |
| `months_per_year` | 12.0 months | Months per year for monthly annualization. |
| `neutron_mass` | 1.67492749804e-27 kg | Neutron rest mass. |
| `parsec` | 3.0856775814913673e16 m | Parsec. |
| `phi` | 1.61803398874989484820458683436563812  | The golden ratio, (1 + sqrt(5)) / 2. |
| `pi` | 3.14159265358979323846264338327950288  | Ratio of a circle's circumference to its diameter. |
| `planck` | 6.62607015e-34 J s | Planck constant (exact). |
| `proton_mass` | 1.67262192369e-27 kg | Proton rest mass. |
| `rydberg` | 10973731.568160 1/m | Rydberg constant. |
| `solar_mass` | 1.98847e30 kg | Mass of the Sun. |
| `speed_of_light` | 299792458.0 m/s | Speed of light in vacuum (exact). |
| `sqrt2` | 1.41421356237309504880168872420969808  | Square root of 2. |
| `sqrt3` | 1.73205080756887729352744634150587237  | Square root of 3. |
| `sqrt5` | 2.23606797749978969640917366873127624  | Square root of 5. |
| `sqrt_2pi` | 2.50662827463100050241576528481104525  | Square root of 2 pi, the normal density normaliser. |
| `standard_atmosphere` | 101325.0 Pa | One standard atmosphere (exact). |
| `standard_gravity` | 9.80665 m/s^2 | Standard acceleration of gravity (exact). |
| `stefan_boltzmann` | 5.670374419e-8 W/(m^2 K^4) | Stefan-Boltzmann constant. |
| `tau` | 6.28318530717958647692528676655900577  | Full turn in radians, 2 pi. |
| `trading_days_per_year` | 252.0 days | Trading days per year used for daily annualization (252). |
| `us_equity_minutes_per_day` | 390.0 minutes | Minutes in the US regular equity session (09:30-16:00). |
| `vacuum_permeability` | 1.25663706212e-6 N/A^2 | Magnetic constant (permeability of free space). |
| `vacuum_permittivity` | 8.8541878128e-12 F/m | Electric constant (permittivity of free space). |
| `weeks_per_year` | 52.0 weeks | Weeks per year for weekly annualization. |

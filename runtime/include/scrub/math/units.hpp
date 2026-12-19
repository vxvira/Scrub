// Unit conversion (table driven), quantity parsing, and physics / engineering formulas.
//
// Conventions (namespace scrub::math::units)
//  * Every unit has a dimension and a factor to the SI base unit of that dimension (metre, square metre, cubic metre, kilogram, second,
//    kelvin, m/s, m/s^2, newton, pascal, joule, watt, hertz, radian, byte, bit/s, L/100km, kg/m^3, N m, lux, gray, sievert, becquerel, coulomb,
//    ampere, volt, ohm, farad, henry, siemens, tesla, weber).  Temperature units also carry an offset.  Data sizes use the byte as base (decimal
//    kB = 1000 B and binary KiB = 1024 B are different units).  Fuel economy is nonlinear (L/100km <-> km/L, mpg) and has no factor.
//  * Unit symbols are case sensitive ("MB" is a megabyte, "Mbit" a megabit, "mm" millimetre, "Mohm" megaohm).  Lower-case English names
//    ("kilometers", "feet", "celsius") are accepted in any capitalisation.  "u" stands for micro in symbols (um, us, uA).
//  * Unknown units, units of different dimensions and NaN values give NaN (or an empty result); nothing throws.
//  * Physics formulas use SI units and the constants of constants.hpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "../core.hpp"
#include "bits.hpp"
#include "constants.hpp"
#include "text_format.hpp"

namespace scrub::math::units {

using scrub::f64;
using scrub::i64;
using scrub::Inf;
using scrub::NaN;

namespace detail {
struct U {
  const char* sym;
  const char* dim;
  f64 f;      // factor to the base unit (for inverse units: the constant k with base = k / value)
  f64 off;    // base = value * f + off   (temperature)
  int inv;    // 1: base = f / value
};
constexpr f64 kPi = 3.14159265358979323846;
constexpr f64 kGal = 0.003785411784, kMile = 1609.344, kLb = 0.45359237, kFt = 0.3048, kIn = 0.0254;
constexpr f64 kKiB = 1024.0, kMiB = 1048576.0, kGiB = 1073741824.0;
inline const std::vector<U>& table() {
  static const std::vector<U> t = {
      {"m", "length", 1, 0, 0}, {"km", "length", 1e3, 0, 0}, {"cm", "length", 1e-2, 0, 0}, {"mm", "length", 1e-3, 0, 0}, {"um", "length", 1e-6, 0, 0},
      {"nm", "length", 1e-9, 0, 0}, {"pm", "length", 1e-12, 0, 0}, {"in", "length", kIn, 0, 0}, {"ft", "length", kFt, 0, 0}, {"yd", "length", 0.9144, 0, 0},
      {"mi", "length", kMile, 0, 0}, {"nmi", "length", 1852.0, 0, 0}, {"angstrom", "length", 1e-10, 0, 0}, {"mil", "length", 2.54e-5, 0, 0},
      {"fathom", "length", 1.8288, 0, 0}, {"furlong", "length", 201.168, 0, 0}, {"au", "length", 149597870700.0, 0, 0}, {"ly", "length", 9460730472580800.0, 0, 0},
      {"pc", "length", 3.0856775814913673e16, 0, 0},
      {"m2", "area", 1, 0, 0}, {"km2", "area", 1e6, 0, 0}, {"cm2", "area", 1e-4, 0, 0}, {"mm2", "area", 1e-6, 0, 0}, {"ha", "area", 1e4, 0, 0},
      {"acre", "area", 4046.8564224, 0, 0}, {"in2", "area", kIn * kIn, 0, 0}, {"ft2", "area", kFt * kFt, 0, 0}, {"yd2", "area", 0.9144 * 0.9144, 0, 0},
      {"mi2", "area", kMile * kMile, 0, 0},
      {"m3", "volume", 1, 0, 0}, {"l", "volume", 1e-3, 0, 0}, {"ml", "volume", 1e-6, 0, 0}, {"cl", "volume", 1e-5, 0, 0}, {"dl", "volume", 1e-4, 0, 0},
      {"cm3", "volume", 1e-6, 0, 0}, {"mm3", "volume", 1e-9, 0, 0}, {"km3", "volume", 1e9, 0, 0}, {"gal", "volume", kGal, 0, 0}, {"qt", "volume", kGal / 4, 0, 0},
      {"pt", "volume", kGal / 8, 0, 0}, {"cup", "volume", kGal / 16, 0, 0}, {"floz", "volume", kGal / 128, 0, 0}, {"tbsp", "volume", kGal / 256, 0, 0},
      {"tsp", "volume", kGal / 768, 0, 0}, {"gal_imp", "volume", 0.00454609, 0, 0}, {"floz_imp", "volume", 0.00454609 / 160, 0, 0},
      {"bbl", "volume", kGal * 42, 0, 0}, {"ft3", "volume", kFt * kFt * kFt, 0, 0}, {"in3", "volume", kIn * kIn * kIn, 0, 0},
      {"yd3", "volume", 0.9144 * 0.9144 * 0.9144, 0, 0},
      {"kg", "mass", 1, 0, 0}, {"g", "mass", 1e-3, 0, 0}, {"mg", "mass", 1e-6, 0, 0}, {"ug", "mass", 1e-9, 0, 0}, {"t", "mass", 1e3, 0, 0}, {"lb", "mass", kLb, 0, 0},
      {"oz", "mass", kLb / 16, 0, 0}, {"st", "mass", kLb * 14, 0, 0}, {"ton_us", "mass", kLb * 2000, 0, 0}, {"ton_uk", "mass", kLb * 2240, 0, 0},
      {"gr", "mass", kLb / 7000, 0, 0}, {"ct", "mass", 2e-4, 0, 0},
      {"s", "time", 1, 0, 0}, {"ms", "time", 1e-3, 0, 0}, {"us", "time", 1e-6, 0, 0}, {"ns", "time", 1e-9, 0, 0}, {"min", "time", 60, 0, 0}, {"h", "time", 3600, 0, 0},
      {"d", "time", 86400, 0, 0}, {"wk", "time", 604800, 0, 0}, {"fortnight", "time", 1209600, 0, 0}, {"yr", "time", 31557600, 0, 0}, {"month", "time", 31557600.0 / 12, 0, 0},
      {"K", "temperature", 1, 0, 0}, {"degC", "temperature", 1, 273.15, 0}, {"degF", "temperature", 5.0 / 9.0, 459.67 * 5.0 / 9.0, 0}, {"degR", "temperature", 5.0 / 9.0, 0, 0},
      {"m/s", "speed", 1, 0, 0}, {"km/h", "speed", 1.0 / 3.6, 0, 0}, {"mph", "speed", 0.44704, 0, 0}, {"kn", "speed", 1852.0 / 3600.0, 0, 0}, {"ft/s", "speed", kFt, 0, 0},
      {"cm/s", "speed", 0.01, 0, 0}, {"km/s", "speed", 1e3, 0, 0}, {"mm/s", "speed", 1e-3, 0, 0},
      {"m/s2", "acceleration", 1, 0, 0}, {"g0", "acceleration", 9.80665, 0, 0}, {"ft/s2", "acceleration", kFt, 0, 0}, {"cm/s2", "acceleration", 0.01, 0, 0},
      {"N", "force", 1, 0, 0}, {"kN", "force", 1e3, 0, 0}, {"mN", "force", 1e-3, 0, 0}, {"dyn", "force", 1e-5, 0, 0}, {"lbf", "force", kLb * 9.80665, 0, 0},
      {"kgf", "force", 9.80665, 0, 0}, {"pdl", "force", kLb * kFt, 0, 0},
      {"Pa", "pressure", 1, 0, 0}, {"kPa", "pressure", 1e3, 0, 0}, {"MPa", "pressure", 1e6, 0, 0}, {"GPa", "pressure", 1e9, 0, 0}, {"hPa", "pressure", 100, 0, 0},
      {"bar", "pressure", 1e5, 0, 0}, {"mbar", "pressure", 100, 0, 0}, {"atm", "pressure", 101325.0, 0, 0}, {"psi", "pressure", kLb * 9.80665 / (kIn * kIn), 0, 0},
      {"ksi", "pressure", 1000 * kLb * 9.80665 / (kIn * kIn), 0, 0}, {"torr", "pressure", 101325.0 / 760.0, 0, 0}, {"mmHg", "pressure", 133.322387415, 0, 0},
      {"inHg", "pressure", 3386.388640341, 0, 0},
      {"J", "energy", 1, 0, 0}, {"kJ", "energy", 1e3, 0, 0}, {"MJ", "energy", 1e6, 0, 0}, {"GJ", "energy", 1e9, 0, 0}, {"mJ", "energy", 1e-3, 0, 0}, {"cal", "energy", 4.184, 0, 0},
      {"kcal", "energy", 4184.0, 0, 0}, {"Wh", "energy", 3600.0, 0, 0}, {"kWh", "energy", 3.6e6, 0, 0}, {"eV", "energy", 1.602176634e-19, 0, 0}, {"erg", "energy", 1e-7, 0, 0},
      {"BTU", "energy", 1055.05585262, 0, 0}, {"ftlbf", "energy", kLb * 9.80665 * kFt, 0, 0},
      {"W", "power", 1, 0, 0}, {"kW", "power", 1e3, 0, 0}, {"MW", "power", 1e6, 0, 0}, {"GW", "power", 1e9, 0, 0}, {"mW", "power", 1e-3, 0, 0},
      {"hp", "power", 33000.0 * kFt * kLb * 9.80665 / 60.0, 0, 0}, {"hp_metric", "power", 735.49875, 0, 0}, {"BTU/h", "power", 1055.05585262 / 3600.0, 0, 0},
      {"Hz", "frequency", 1, 0, 0}, {"mHz", "frequency", 1e-3, 0, 0}, {"kHz", "frequency", 1e3, 0, 0}, {"MHz", "frequency", 1e6, 0, 0}, {"GHz", "frequency", 1e9, 0, 0},
      {"THz", "frequency", 1e12, 0, 0}, {"rpm", "frequency", 1.0 / 60.0, 0, 0},
      {"rad", "angle", 1, 0, 0}, {"deg", "angle", kPi / 180.0, 0, 0}, {"grad", "angle", kPi / 200.0, 0, 0}, {"arcmin", "angle", kPi / 10800.0, 0, 0},
      {"arcsec", "angle", kPi / 648000.0, 0, 0}, {"turn", "angle", 2 * kPi, 0, 0},
      {"B", "data", 1, 0, 0}, {"kB", "data", 1e3, 0, 0}, {"MB", "data", 1e6, 0, 0}, {"GB", "data", 1e9, 0, 0}, {"TB", "data", 1e12, 0, 0}, {"PB", "data", 1e15, 0, 0},
      {"EB", "data", 1e18, 0, 0}, {"KiB", "data", kKiB, 0, 0}, {"MiB", "data", kMiB, 0, 0}, {"GiB", "data", kGiB, 0, 0}, {"TiB", "data", kGiB * kKiB, 0, 0},
      {"PiB", "data", kGiB * kMiB, 0, 0}, {"EiB", "data", kGiB * kGiB, 0, 0}, {"bit", "data", 0.125, 0, 0}, {"kbit", "data", 125.0, 0, 0}, {"Mbit", "data", 125000.0, 0, 0},
      {"Gbit", "data", 1.25e8, 0, 0}, {"Tbit", "data", 1.25e11, 0, 0}, {"Kibit", "data", kKiB / 8, 0, 0}, {"Mibit", "data", kMiB / 8, 0, 0}, {"Gibit", "data", kGiB / 8, 0, 0},
      {"bit/s", "data_rate", 1, 0, 0}, {"kbit/s", "data_rate", 1e3, 0, 0}, {"Mbit/s", "data_rate", 1e6, 0, 0}, {"Gbit/s", "data_rate", 1e9, 0, 0}, {"Tbit/s", "data_rate", 1e12, 0, 0},
      {"B/s", "data_rate", 8, 0, 0}, {"kB/s", "data_rate", 8e3, 0, 0}, {"MB/s", "data_rate", 8e6, 0, 0}, {"GB/s", "data_rate", 8e9, 0, 0}, {"KiB/s", "data_rate", 8 * kKiB, 0, 0},
      {"MiB/s", "data_rate", 8 * kMiB, 0, 0}, {"GiB/s", "data_rate", 8 * kGiB, 0, 0},
      {"L/100km", "fuel_economy", 1, 0, 0}, {"km/L", "fuel_economy", 100.0, 0, 1}, {"mpg", "fuel_economy", 100.0 * kGal * 1e6 / kMile, 0, 1},
      {"mpg_imp", "fuel_economy", 100.0 * 0.00454609 * 1e6 / kMile, 0, 1},
      {"kg/m3", "density", 1, 0, 0}, {"g/cm3", "density", 1000, 0, 0}, {"g/ml", "density", 1000, 0, 0}, {"kg/l", "density", 1000, 0, 0}, {"g/l", "density", 1, 0, 0},
      {"lb/ft3", "density", kLb / (kFt * kFt * kFt), 0, 0}, {"lb/in3", "density", kLb / (kIn * kIn * kIn), 0, 0}, {"lb/gal", "density", kLb / kGal, 0, 0},
      {"Nm", "torque", 1, 0, 0}, {"kgfm", "torque", 9.80665, 0, 0}, {"lbfft", "torque", kLb * 9.80665 * kFt, 0, 0}, {"lbfin", "torque", kLb * 9.80665 * kIn, 0, 0},
      {"dyncm", "torque", 1e-7, 0, 0},
      {"lx", "illuminance", 1, 0, 0}, {"klx", "illuminance", 1e3, 0, 0}, {"fc", "illuminance", 1.0 / (kFt * kFt), 0, 0}, {"phot", "illuminance", 1e4, 0, 0},
      {"Gy", "absorbed_dose", 1, 0, 0}, {"mGy", "absorbed_dose", 1e-3, 0, 0}, {"rad_dose", "absorbed_dose", 0.01, 0, 0},
      {"Sv", "dose_equivalent", 1, 0, 0}, {"mSv", "dose_equivalent", 1e-3, 0, 0}, {"uSv", "dose_equivalent", 1e-6, 0, 0}, {"rem", "dose_equivalent", 0.01, 0, 0},
      {"Bq", "radioactivity", 1, 0, 0}, {"kBq", "radioactivity", 1e3, 0, 0}, {"MBq", "radioactivity", 1e6, 0, 0}, {"GBq", "radioactivity", 1e9, 0, 0}, {"Ci", "radioactivity", 3.7e10, 0, 0},
      {"mCi", "radioactivity", 3.7e7, 0, 0}, {"uCi", "radioactivity", 3.7e4, 0, 0},
      {"C", "charge", 1, 0, 0}, {"mC", "charge", 1e-3, 0, 0}, {"uC", "charge", 1e-6, 0, 0}, {"nC", "charge", 1e-9, 0, 0}, {"Ah", "charge", 3600, 0, 0}, {"mAh", "charge", 3.6, 0, 0},
      {"A", "current", 1, 0, 0}, {"mA", "current", 1e-3, 0, 0}, {"uA", "current", 1e-6, 0, 0}, {"kA", "current", 1e3, 0, 0},
      {"V", "voltage", 1, 0, 0}, {"mV", "voltage", 1e-3, 0, 0}, {"uV", "voltage", 1e-6, 0, 0}, {"kV", "voltage", 1e3, 0, 0}, {"MV", "voltage", 1e6, 0, 0},
      {"ohm", "resistance", 1, 0, 0}, {"mohm", "resistance", 1e-3, 0, 0}, {"kohm", "resistance", 1e3, 0, 0}, {"Mohm", "resistance", 1e6, 0, 0},
      {"F", "capacitance", 1, 0, 0}, {"mF", "capacitance", 1e-3, 0, 0}, {"uF", "capacitance", 1e-6, 0, 0}, {"nF", "capacitance", 1e-9, 0, 0}, {"pF", "capacitance", 1e-12, 0, 0},
      {"H", "inductance", 1, 0, 0}, {"mH", "inductance", 1e-3, 0, 0}, {"uH", "inductance", 1e-6, 0, 0}, {"nH", "inductance", 1e-9, 0, 0},
      {"S", "conductance", 1, 0, 0}, {"mS", "conductance", 1e-3, 0, 0},
      {"T", "magnetic_flux_density", 1, 0, 0}, {"mT", "magnetic_flux_density", 1e-3, 0, 0}, {"uT", "magnetic_flux_density", 1e-6, 0, 0}, {"nT", "magnetic_flux_density", 1e-9, 0, 0},
      {"G", "magnetic_flux_density", 1e-4, 0, 0},
      {"Wb", "magnetic_flux", 1, 0, 0}, {"mWb", "magnetic_flux", 1e-3, 0, 0}, {"uWb", "magnetic_flux", 1e-6, 0, 0}, {"Mx", "magnetic_flux", 1e-8, 0, 0},
  };
  return t;
}
struct Alias {
  const char* name;
  const char* sym;
};
inline const std::vector<Alias>& aliases() {
  static const std::vector<Alias> a = {
      {"L", "l"}, {"mL", "ml"}, {"cL", "cl"}, {"dL", "dl"}, {"\xc2\xb5m", "um"}, {"\xc2\xb5s", "us"}, {"\xc2\xb5g", "ug"}, {"\xc2\xb5" "A", "uA"}, {"\xc2\xb5" "F", "uF"},
      {"\xc2\xb5" "V", "uV"}, {"\xc2\xb5" "T", "uT"}, {"\xc2\xb0" "C", "degC"}, {"\xc2\xb0" "F", "degF"}, {"\xc2\xb0R", "degR"}, {"\xce\xa9", "ohm"}, {"kilo-ohm", "kohm"},
      {"sec", "s"}, {"hr", "h"}, {"hour", "h"}, {"day", "d"}, {"week", "wk"}, {"year", "yr"}, {"yrs", "yr"}, {"l/100km", "L/100km"}, {"mpg_us", "mpg"}, {"kph", "km/h"},
      {"kmh", "km/h"}, {"knot", "kn"}, {"knots", "kn"}, {"kt", "kn"}, {"g_force", "g0"}, {"Gal", "cm/s2"}, {"m/s^2", "m/s2"}, {"m^2", "m2"}, {"m^3", "m3"}, {"km^2", "km2"},
      {"cm^2", "cm2"}, {"cm^3", "cm3"}, {"sqm", "m2"}, {"N*m", "Nm"}, {"N.m", "Nm"}, {"N m", "Nm"}, {"lbf*ft", "lbfft"}, {"lbf*in", "lbfin"}, {"ft-lbf", "ftlbf"},
      {"ft*lbf", "ftlbf"}, {"BTU/hr", "BTU/h"}, {"btu", "BTU"}, {"Btu", "BTU"}, {"bps", "bit/s"}, {"kbps", "kbit/s"}, {"Mbps", "Mbit/s"}, {"Gbps", "Gbit/s"},
      {"degrees", "deg"}, {"degree", "deg"}, {"radian", "rad"}, {"radians", "rad"}, {"revolution", "turn"}, {"rev", "turn"}, {"celsius", "degC"}, {"fahrenheit", "degF"},
      {"kelvin", "K"}, {"rankine", "degR"}, {"meter", "m"}, {"meters", "m"}, {"metre", "m"}, {"metres", "m"}, {"kilometer", "km"}, {"kilometers", "km"}, {"kilometre", "km"},
      {"kilometres", "km"}, {"centimeter", "cm"}, {"centimeters", "cm"}, {"millimeter", "mm"}, {"millimeters", "mm"}, {"inch", "in"}, {"inches", "in"}, {"foot", "ft"},
      {"feet", "ft"}, {"yard", "yd"}, {"yards", "yd"}, {"mile", "mi"}, {"miles", "mi"}, {"nautical_mile", "nmi"}, {"nautical_miles", "nmi"}, {"gram", "g"}, {"grams", "g"},
      {"kilogram", "kg"}, {"kilograms", "kg"}, {"milligram", "mg"}, {"milligrams", "mg"}, {"tonne", "t"}, {"tonnes", "t"}, {"pound", "lb"}, {"pounds", "lb"}, {"lbs", "lb"},
      {"ounce", "oz"}, {"ounces", "oz"}, {"stone", "st"}, {"second", "s"}, {"seconds", "s"}, {"minute", "min"}, {"minutes", "min"}, {"hours", "h"}, {"days", "d"}, {"weeks", "wk"},
      {"years", "yr"}, {"months", "month"}, {"millisecond", "ms"}, {"milliseconds", "ms"}, {"liter", "l"}, {"liters", "l"}, {"litre", "l"}, {"litres", "l"},
      {"milliliter", "ml"}, {"milliliters", "ml"}, {"gallon", "gal"}, {"gallons", "gal"}, {"quart", "qt"}, {"quarts", "qt"}, {"pint", "pt"}, {"pints", "pt"}, {"cups", "cup"},
      {"tablespoon", "tbsp"}, {"teaspoon", "tsp"}, {"barrel", "bbl"}, {"hectare", "ha"}, {"acres", "acre"}, {"newton", "N"}, {"newtons", "N"}, {"pascal", "Pa"}, {"pascals", "Pa"},
      {"joule", "J"}, {"joules", "J"}, {"calorie", "cal"}, {"calories", "cal"}, {"kilocalorie", "kcal"}, {"watt", "W"}, {"watts", "W"}, {"kilowatt", "kW"}, {"horsepower", "hp"},
      {"hertz", "Hz"}, {"byte", "B"}, {"bytes", "B"}, {"bits", "bit"}, {"kilobyte", "kB"}, {"megabyte", "MB"}, {"gigabyte", "GB"}, {"terabyte", "TB"}, {"kibibyte", "KiB"},
      {"mebibyte", "MiB"}, {"gibibyte", "GiB"}, {"ampere", "A"}, {"amp", "A"}, {"amps", "A"}, {"volt", "V"}, {"volts", "V"}, {"coulomb", "C"}, {"farad", "F"}, {"henry", "H"},
      {"siemens", "S"}, {"tesla", "T"}, {"gauss", "G"}, {"weber", "Wb"}, {"lux", "lx"}, {"gray", "Gy"}, {"sievert", "Sv"}, {"becquerel", "Bq"}, {"curie", "Ci"}, {"ohms", "ohm"},
      {"atmosphere", "atm"}, {"atmospheres", "atm"}, {"light_year", "ly"}, {"parsec", "pc"}, {"astronomical_unit", "au"}, {"carat", "ct"}, {"grain", "gr"},
  };
  return a;
}
inline std::string lower(std::string_view s) {
  std::string k;
  for (const char c : s) k.push_back(static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c));
  return k;
}
inline std::string_view trim(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
  return s;
}
inline const U* find_sym(std::string_view s) {
  for (const U& u : table())
    if (s == u.sym) return &u;
  return nullptr;
}
inline const U* find(std::string_view raw) {
  const std::string_view s = trim(raw);
  if (s.empty()) return nullptr;
  if (const U* u = find_sym(s)) return u;
  for (const Alias& a : aliases())
    if (s == a.name) return find_sym(a.sym);
  const std::string lo = lower(s);
  for (const Alias& a : aliases()) {  // English words are accepted in any capitalisation
    const std::string name = a.name;
    if (name.size() >= 3 && lower(name) == lo && std::all_of(name.begin(), name.end(), [](char c) { return (c >= 'a' && c <= 'z') || c == '_' || c == '-'; })) return find_sym(a.sym);
  }
  return nullptr;
}
// temperature through degrees Celsius (keeps 32 degF -> 0 degC exact)
inline f64 to_celsius(f64 v, const U& u) {
  const std::string_view s = u.sym;
  if (s == "degC") return v;
  if (s == "K") return v - 273.15;
  if (s == "degF") return (v - 32.0) * 5.0 / 9.0;
  return (v - 491.67) * 5.0 / 9.0;  // degR
}
inline f64 from_celsius(f64 c, const U& u) {
  const std::string_view s = u.sym;
  if (s == "degC") return c;
  if (s == "K") return c + 273.15;
  if (s == "degF") return c * 9.0 / 5.0 + 32.0;
  return c * 9.0 / 5.0 + 491.67;  // degR
}
}  // namespace detail

// value in unit from_unit expressed in unit to_unit (NaN for unknown units, different dimensions or NaN input)
inline f64 convert(f64 value, std::string_view from_unit, std::string_view to_unit) {
  const detail::U* a = detail::find(from_unit);
  const detail::U* b = detail::find(to_unit);
  if (!a || !b || std::string_view(a->dim) != std::string_view(b->dim) || value != value) return NaN;
  if (std::string_view(a->dim) == "temperature") return detail::from_celsius(detail::to_celsius(value, *a), *b);
  const f64 base = a->inv ? a->f / value : value * a->f;
  return b->inv ? b->f / base : base / b->f;
}
// factor that converts the unit to the SI base unit of its dimension (NaN for unknown or nonlinear units: temperature with offset, fuel economy)
inline f64 unit_factor(std::string_view unit) {
  const detail::U* u = detail::find(unit);
  if (!u || u->inv || u->off != 0.0) return NaN;
  return u->f;
}
// dimension name of a unit ("length", "mass", "temperature", ...), empty for an unknown unit
inline std::string unit_dimension(std::string_view unit) {
  const detail::U* u = detail::find(unit);
  return u ? std::string(u->dim) : std::string();
}
// canonical unit symbols of a dimension, in table order (empty for an unknown dimension)
inline std::vector<std::string> units_of(std::string_view dimension) {
  std::vector<std::string> out;
  const std::string d = detail::lower(detail::trim(dimension));
  for (const detail::U& u : detail::table())
    if (d == u.dim) out.push_back(u.sym);
  return out;
}
// all dimension names
inline std::vector<std::string> unit_dimensions() {
  std::vector<std::string> out;
  for (const detail::U& u : detail::table())
    if (std::find(out.begin(), out.end(), std::string(u.dim)) == out.end()) out.push_back(u.dim);
  return out;
}
// split "5 km", "-3.2e2kg", "12 degC" into (number, unit text); (NaN, "") when no number starts the text
inline std::tuple<f64, std::string> parse_quantity(std::string_view text) {
  std::string_view s = detail::trim(text);
  std::size_t i = 0;
  if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
  const std::size_t d0 = i;
  while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
  std::size_t nd = i - d0;
  if (i < s.size() && s[i] == '.') {
    ++i;
    const std::size_t f0 = i;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
    nd += i - f0;
  }
  if (nd == 0) return {NaN, std::string()};
  if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
    std::size_t j = i + 1;
    if (j < s.size() && (s[j] == '+' || s[j] == '-')) ++j;
    const std::size_t e0 = j;
    while (j < s.size() && s[j] >= '0' && s[j] <= '9') ++j;
    if (j > e0) i = j;
  }
  const std::string num(s.substr(0, i));
  const f64 v = std::strtod(num.c_str(), nullptr);
  return {v, std::string(detail::trim(s.substr(i)))};
}
// parse "5 km" and convert to to_unit
inline f64 convert_text(std::string_view quantity, std::string_view to_unit) {
  const auto [v, u] = parse_quantity(quantity);
  if (v != v || u.empty()) return NaN;
  return convert(v, u, to_unit);
}
// decimal (SI) byte formatting "1.5 GB": powers of 1000, decimals digits (use format_bytes for binary KiB / MiB / GiB)
inline std::string format_bytes_si(f64 n, i64 decimals = 1) {
  using namespace scrub::math::detail::text;
  if (!scrub::is_finite(n)) return nonfinite(n);
  if (decimals < 0 || decimals > 30) return {};
  static const char* const units[] = {"B", "kB", "MB", "GB", "TB", "PB", "EB"};
  const f64 a = std::fabs(n);
  std::size_t u = 0;
  f64 v = a;
  while (u < 6 && v >= 1000.0) { v /= 1000.0; ++u; }
  std::string f = u == 0 ? fixed(v, 0) : fixed(v, static_cast<int>(decimals));
  if (n < 0 && f.find_first_not_of("0.") != std::string::npos) f = "-" + f;
  return f + " " + units[u];
}

// ===============================================================================================================
// Sensors, decibels and physics formulas (SI units)
// ===============================================================================================================
// temperature in kelvin from a thermistor resistance: 1 / T = a + b ln R + c (ln R)^3
inline f64 steinhart_hart_temperature(f64 resistance, f64 a, f64 b, f64 c) {
  if (!(resistance > 0.0)) return NaN;
  const f64 l = std::log(resistance);
  return 1.0 / (a + b * l + c * l * l * l);
}
// Steinhart-Hart coefficients (a, b, c) from three (resistance, temperature in kelvin) calibration points
inline std::tuple<f64, f64, f64> steinhart_hart_coefficients(f64 r1, f64 t1, f64 r2, f64 t2, f64 r3, f64 t3) {
  if (!(r1 > 0.0 && r2 > 0.0 && r3 > 0.0 && t1 > 0.0 && t2 > 0.0 && t3 > 0.0)) return {NaN, NaN, NaN};
  const f64 L1 = std::log(r1), L2 = std::log(r2), L3 = std::log(r3), y1 = 1.0 / t1, y2 = 1.0 / t2, y3 = 1.0 / t3;
  const f64 g2 = (y2 - y1) / (L2 - L1), g3 = (y3 - y1) / (L3 - L1);
  const f64 c = (g3 - g2) / (L3 - L2) / (L1 + L2 + L3);
  const f64 b = g2 - c * (L1 * L1 + L1 * L2 + L2 * L2);
  const f64 a = y1 - (b + c * L1 * L1) * L1;
  return {a, b, c};
}
// decibels from a ratio: 20 log10 (amplitude) or 10 log10 (power = true); 0 gives -inf, negative gives NaN
inline f64 db_from_ratio(f64 ratio, bool power = false) {
  if (!(ratio >= 0.0)) return NaN;
  return (power ? 10.0 : 20.0) * std::log10(ratio);
}
// ratio from decibels: 10^(dB / 20) (amplitude) or 10^(dB / 10) (power = true)
inline f64 ratio_from_db(f64 db, bool power = false) { return std::pow(10.0, db / (power ? 10.0 : 20.0)); }
// sound pressure level 20 log10(p / p_ref) in dB for an RMS pressure in pascal (reference 20 micropascal by default)
inline f64 spl_db(f64 pressure_pa, f64 reference_pa = 2e-5) {
  if (!(pressure_pa >= 0.0) || !(reference_pa > 0.0)) return NaN;
  return 20.0 * std::log10(pressure_pa / reference_pa);
}
inline f64 kinetic_energy(f64 mass, f64 speed) { return mass >= 0.0 ? 0.5 * mass * speed * speed : NaN; }
inline f64 potential_energy(f64 mass, f64 height, f64 g = scrub::math::constants::standard_gravity) { return mass * g * height; }
// horizontal range of a projectile launched at speed (m/s) and angle (degrees above horizontal) from height0 above the ground, until it lands
inline f64 projectile_range(f64 speed, f64 angle_deg, f64 g = scrub::math::constants::standard_gravity, f64 height0 = 0.0) {
  if (!(speed >= 0.0) || !(g > 0.0) || !(height0 >= 0.0) || angle_deg != angle_deg) return NaN;
  const f64 th = angle_deg * detail::kPi / 180.0, vx = speed * std::cos(th), vy = speed * std::sin(th);
  const f64 disc = vy * vy + 2.0 * g * height0;
  return vx * (vy + std::sqrt(disc)) / g;
}
// pressure of n moles of ideal gas at temperature (K) in volume (m^3): n R T / V
inline f64 ideal_gas_pressure(f64 moles, f64 temperature_k, f64 volume_m3) {
  if (!(volume_m3 > 0.0) || !(moles >= 0.0) || !(temperature_k >= 0.0)) return NaN;
  return moles * scrub::math::constants::gas_constant * temperature_k / volume_m3;
}
// escape velocity sqrt(2 G M / r) in m/s for a body of mass (kg) and radius (m)
inline f64 escape_velocity(f64 mass_kg, f64 radius_m) {
  if (!(mass_kg >= 0.0) || !(radius_m > 0.0)) return NaN;
  return std::sqrt(2.0 * scrub::math::constants::gravitational_constant * mass_kg / radius_m);
}
// orbital period 2 pi sqrt(a^3 / (G M)) in seconds for semi-major axis a (m) around a central mass (kg)
inline f64 orbital_period(f64 semi_major_axis_m, f64 central_mass_kg) {
  if (!(semi_major_axis_m > 0.0) || !(central_mass_kg > 0.0)) return NaN;
  return 2.0 * detail::kPi * std::sqrt(semi_major_axis_m * semi_major_axis_m * semi_major_axis_m / (scrub::math::constants::gravitational_constant * central_mass_kg));
}
// Reynolds number rho v L / mu
inline f64 reynolds_number(f64 density, f64 velocity, f64 length, f64 viscosity) {
  if (!(viscosity > 0.0) || !(density >= 0.0) || !(length >= 0.0)) return NaN;
  return density * velocity * length / viscosity;
}
// radiated power epsilon sigma A T^4 in watts (Stefan-Boltzmann law); emissivity 0..1
inline f64 stefan_boltzmann_power(f64 temperature_k, f64 area_m2, f64 emissivity = 1.0) {
  if (!(temperature_k >= 0.0) || !(area_m2 >= 0.0) || !(emissivity >= 0.0 && emissivity <= 1.0)) return NaN;
  return emissivity * scrub::math::constants::stefan_boltzmann * area_m2 * std::pow(temperature_k, 4.0);
}
// photon energy h f in joules
inline f64 planck_energy(f64 frequency_hz) { return frequency_hz >= 0.0 ? scrub::math::constants::planck * frequency_hz : NaN; }
// non-relativistic de Broglie wavelength h / (m v) in metres
inline f64 de_broglie_wavelength(f64 mass_kg, f64 speed) {
  if (!(mass_kg > 0.0) || !(speed > 0.0)) return NaN;
  return scrub::math::constants::planck / (mass_kg * speed);
}
// observed frequency f (v_wave + v_observer) / (v_wave - v_source); velocities positive when moving toward the other party (default: sound at 343 m/s)
inline f64 doppler_frequency(f64 frequency, f64 source_speed, f64 observer_speed, f64 wave_speed = 343.0) {
  if (!(wave_speed > 0.0) || !(source_speed < wave_speed) || !(wave_speed + observer_speed > 0.0)) return NaN;
  return frequency * (wave_speed + observer_speed) / (wave_speed - source_speed);
}

}  // namespace scrub::math::units

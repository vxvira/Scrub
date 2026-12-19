// Tiny test harness: TEST(name) { CHECK(cond); CHECK_NEAR(actual, expected, rel_tol); }  int main(){ return scrub_test::run_all(); }
#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace scrub_test {
struct Case { const char* name; void (*fn)(); };
inline std::vector<Case>& cases() { static std::vector<Case> c; return c; }
inline int& failures() { static int f = 0; return f; }
inline int& checks() { static int c = 0; return c; }
struct Reg { Reg(const char* n, void (*f)()) { cases().push_back({n, f}); } };

inline bool near(double a, double b, double rel, double abs_tol = 1e-300) {
  if (std::isnan(a) && std::isnan(b)) return true;
  if (std::isinf(a) || std::isinf(b)) return a == b;
  double d = std::fabs(a - b);
  return d <= abs_tol || d <= rel * std::fmax(std::fabs(a), std::fabs(b));
}
inline int run_all() {
  for (auto& c : cases()) {
    int before = failures();
    c.fn();
    std::printf("%s %s\n", failures() == before ? "ok  " : "FAIL", c.name);
  }
  std::printf("%d checks, %d failures\n", checks(), failures());
  return failures() == 0 ? 0 : 1;
}
}  // namespace scrub_test

#define TEST(name) static void test_##name(); static scrub_test::Reg reg_##name(#name, &test_##name); static void test_##name()
#define CHECK(cond) do { ++scrub_test::checks(); if (!(cond)) { ++scrub_test::failures(); std::printf("  %s:%d CHECK(%s)\n", __FILE__, __LINE__, #cond); } } while (0)
// relative tolerance; also passes when both are NaN or both are the same infinity
#define CHECK_NEAR(actual, expected, tol) do { ++scrub_test::checks(); double a_ = (actual), e_ = (expected); if (!scrub_test::near(a_, e_, (tol), 1e-300)) { ++scrub_test::failures(); std::printf("  %s:%d %s = %.17g, expected %.17g (tol %g)\n", __FILE__, __LINE__, #actual, a_, e_, (double)(tol)); } } while (0)
// absolute tolerance for values near zero
#define CHECK_ABS(actual, expected, tol) do { ++scrub_test::checks(); double a_ = (actual), e_ = (expected); if (!(std::fabs(a_ - e_) <= (tol) || (std::isnan(a_) && std::isnan(e_)))) { ++scrub_test::failures(); std::printf("  %s:%d %s = %.17g, expected %.17g (abs tol %g)\n", __FILE__, __LINE__, #actual, a_, e_, (double)(tol)); } } while (0)
#define CHECK_NAN(actual) do { ++scrub_test::checks(); double a_ = (actual); if (!std::isnan(a_)) { ++scrub_test::failures(); std::printf("  %s:%d %s = %.17g, expected NaN\n", __FILE__, __LINE__, #actual, a_); } } while (0)

#ifndef SCRUB_NO_MAIN
int main() { return scrub_test::run_all(); }
#endif

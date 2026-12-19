// Generated from the MATH-1 spec; expected values come from Python (math/numpy/scipy/brute force). Do not hand-edit values.
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <scrub/core.hpp>
#include <scrub/math/bits.hpp>
#include <scrub/math/numtheory.hpp>
#include "check.hpp"

namespace {
using i64 = std::int64_t;
[[maybe_unused]] void cv_(const std::vector<double>& a, const std::vector<double>& e, double tol, int line) {
  ++scrub_test::checks();
  bool ok = a.size() == e.size();
  for (std::size_t i = 0; ok && i < a.size(); ++i)
    ok = scrub_test::near(a[i], e[i], tol, std::fabs(e[i]) < 1e-12 ? 1e-12 : 1e-300);
  if (!ok) { ++scrub_test::failures(); std::printf("  line %d: series mismatch (size %zu vs %zu)\n", line, a.size(), e.size()); }
}
template <class T> [[maybe_unused]] void ce_(const std::vector<T>& a, const std::vector<T>& e, int line) {
  ++scrub_test::checks();
  if (a != e) { ++scrub_test::failures(); std::printf("  line %d: vector mismatch (size %zu vs %zu)\n", line, a.size(), e.size()); }
}
}  // namespace
#define CV(actual, expected, tol) cv_((actual), (expected), (tol), __LINE__)
#define CE(actual, expected) ce_((actual), (expected), __LINE__)
#define CZ(actual, tol) CHECK_ABS((actual), 0.0, (tol))


TEST(gcd) {
  CHECK(scrub::math::gcd(std::int64_t{12}, std::int64_t{18}) == std::int64_t{6});
  CHECK(scrub::math::gcd(std::int64_t{17}, std::int64_t{5}) == std::int64_t{1});
  CHECK(scrub::math::gcd(std::int64_t{0}, std::int64_t{9}) == std::int64_t{9});
  CHECK(scrub::math::gcd(std::int64_t{0}, std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::gcd(std::int64_t{-12}, std::int64_t{18}) == std::int64_t{6});
  CHECK(scrub::math::gcd(std::int64_t{1099511627776}, std::int64_t{103079215104}) == std::int64_t{34359738368});
  CHECK(scrub::math::gcd(scrub::math::int_invalid, std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(lcm) {
  CHECK(scrub::math::lcm(std::int64_t{4}, std::int64_t{6}) == std::int64_t{12});
  CHECK(scrub::math::lcm(std::int64_t{21}, std::int64_t{6}) == std::int64_t{42});
  CHECK(scrub::math::lcm(std::int64_t{0}, std::int64_t{5}) == std::int64_t{0});
  CHECK(scrub::math::lcm(std::int64_t{-4}, std::int64_t{6}) == std::int64_t{12});
  CHECK(scrub::math::lcm(std::int64_t{3037000500}, std::int64_t{3037000501}) == scrub::math::int_invalid);
  CHECK(scrub::math::lcm(std::int64_t{1000000007}, std::int64_t{998244353}) == std::int64_t{998244359987710471});
}
TEST(gcd_list) {
  CHECK(scrub::math::gcd_list(std::vector<std::int64_t>{std::int64_t{12}, std::int64_t{18}, std::int64_t{24}}) == std::int64_t{6});
  CHECK(scrub::math::gcd_list(std::vector<std::int64_t>{std::int64_t{7}}) == std::int64_t{7});
  CHECK(scrub::math::gcd_list(std::vector<std::int64_t>{std::int64_t{0}, std::int64_t{0}, std::int64_t{5}}) == std::int64_t{5});
  CHECK(scrub::math::gcd_list(std::vector<std::int64_t>{}) == scrub::math::int_invalid);
}
TEST(lcm_list) {
  CHECK(scrub::math::lcm_list(std::vector<std::int64_t>{std::int64_t{2}, std::int64_t{3}, std::int64_t{4}}) == std::int64_t{12});
  CHECK(scrub::math::lcm_list(std::vector<std::int64_t>{std::int64_t{5}}) == std::int64_t{5});
  CHECK(scrub::math::lcm_list(std::vector<std::int64_t>{std::int64_t{1}, std::int64_t{2}, std::int64_t{3}, std::int64_t{4}, std::int64_t{5}, std::int64_t{6}, std::int64_t{7}, std::int64_t{8}, std::int64_t{9}, std::int64_t{10}}) == std::int64_t{2520});
  CHECK(scrub::math::lcm_list(std::vector<std::int64_t>{}) == scrub::math::int_invalid);
}
TEST(lcm_range) {
  CHECK(scrub::math::lcm_range(std::int64_t{10}) == std::int64_t{2520});
  CHECK(scrub::math::lcm_range(std::int64_t{20}) == std::int64_t{232792560});
  CHECK(scrub::math::lcm_range(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::lcm_range(std::int64_t{0}) == scrub::math::int_invalid);
  CHECK(scrub::math::lcm_range(std::int64_t{50}) == scrub::math::int_invalid);
}
TEST(extended_gcd) {
  {
    auto t_ = scrub::math::extended_gcd(std::int64_t{240}, std::int64_t{46});
    CHECK(std::get<0>(t_) == std::int64_t{2});
    CHECK(std::get<1>(t_) == std::int64_t{-9});
    CHECK(std::get<2>(t_) == std::int64_t{47});
  }
  {
    auto t_ = scrub::math::extended_gcd(std::int64_t{17}, std::int64_t{5});
    CHECK(std::get<0>(t_) == std::int64_t{1});
    CHECK(std::get<1>(t_) == std::int64_t{-2});
    CHECK(std::get<2>(t_) == std::int64_t{7});
  }
  {
    auto t_ = scrub::math::extended_gcd(std::int64_t{35}, std::int64_t{15});
    CHECK(std::get<0>(t_) == std::int64_t{5});
    CHECK(std::get<1>(t_) == std::int64_t{1});
    CHECK(std::get<2>(t_) == std::int64_t{-2});
  }
  {
    auto t_ = scrub::math::extended_gcd(std::int64_t{0}, std::int64_t{7});
    CHECK(std::get<0>(t_) == std::int64_t{7});
    CHECK(std::get<1>(t_) == std::int64_t{0});
    CHECK(std::get<2>(t_) == std::int64_t{1});
  }
}
TEST(is_coprime) {
  CHECK(scrub::math::is_coprime(std::int64_t{8}, std::int64_t{15}) == true);
  CHECK(scrub::math::is_coprime(std::int64_t{12}, std::int64_t{18}) == false);
  CHECK(scrub::math::is_coprime(std::int64_t{1}, std::int64_t{1}) == true);
  CHECK(scrub::math::is_coprime(std::int64_t{0}, std::int64_t{1}) == true);
  CHECK(scrub::math::is_coprime(std::int64_t{0}, std::int64_t{5}) == false);
}
TEST(is_even) {
  CHECK(scrub::math::is_even(std::int64_t{4}) == true);
  CHECK(scrub::math::is_even(std::int64_t{7}) == false);
  CHECK(scrub::math::is_even(std::int64_t{0}) == true);
  CHECK(scrub::math::is_even(std::int64_t{-6}) == true);
  CHECK(scrub::math::is_even(std::int64_t{-3}) == false);
}
TEST(is_odd) {
  CHECK(scrub::math::is_odd(std::int64_t{7}) == true);
  CHECK(scrub::math::is_odd(std::int64_t{4}) == false);
  CHECK(scrub::math::is_odd(std::int64_t{0}) == false);
  CHECK(scrub::math::is_odd(std::int64_t{-3}) == true);
  CHECK(scrub::math::is_odd(std::int64_t{-6}) == false);
}
TEST(is_prime) {
  CHECK(scrub::math::is_prime(std::int64_t{97}) == true);
  CHECK(scrub::math::is_prime(std::int64_t{91}) == false);
  CHECK(scrub::math::is_prime(std::int64_t{1}) == false);
  CHECK(scrub::math::is_prime(std::int64_t{2}) == true);
  CHECK(scrub::math::is_prime(std::int64_t{-7}) == false);
  CHECK(scrub::math::is_prime(std::int64_t{2305843009213693951}) == true);
  CHECK(scrub::math::is_prime(std::int64_t{561}) == false);
  CHECK(scrub::math::is_prime(std::int64_t{3215031751}) == false);
  CHECK(scrub::math::is_prime(std::int64_t{9223372036854775783}) == true);
  CHECK(scrub::math::is_prime(std::int64_t{9223372036854775807}) == false);
}
TEST(next_prime) {
  CHECK(scrub::math::next_prime(std::int64_t{10}) == std::int64_t{11});
  CHECK(scrub::math::next_prime(std::int64_t{13}) == std::int64_t{17});
  CHECK(scrub::math::next_prime(std::int64_t{0}) == std::int64_t{2});
  CHECK(scrub::math::next_prime(std::int64_t{-5}) == std::int64_t{2});
  CHECK(scrub::math::next_prime(std::int64_t{1000000000}) == std::int64_t{1000000007});
  CHECK(scrub::math::next_prime(std::int64_t{2305843009213693952}) == std::int64_t{2305843009213693967});
  CHECK(scrub::math::next_prime(std::int64_t{9223372036854775783}) == scrub::math::int_invalid);
}
TEST(prev_prime) {
  CHECK(scrub::math::prev_prime(std::int64_t{10}) == std::int64_t{7});
  CHECK(scrub::math::prev_prime(std::int64_t{11}) == std::int64_t{7});
  CHECK(scrub::math::prev_prime(std::int64_t{3}) == std::int64_t{2});
  CHECK(scrub::math::prev_prime(std::int64_t{1000000000}) == std::int64_t{999999937});
  CHECK(scrub::math::prev_prime(std::int64_t{2}) == scrub::math::int_invalid);
  CHECK(scrub::math::prev_prime(std::int64_t{-4}) == scrub::math::int_invalid);
}
TEST(prime_pi) {
  CHECK(scrub::math::prime_pi(std::int64_t{100}) == std::int64_t{25});
  CHECK(scrub::math::prime_pi(std::int64_t{10}) == std::int64_t{4});
  CHECK(scrub::math::prime_pi(std::int64_t{1}) == std::int64_t{0});
  CHECK(scrub::math::prime_pi(std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::prime_pi(std::int64_t{1000}) == std::int64_t{168});
  CHECK(scrub::math::prime_pi(std::int64_t{1000000}) == std::int64_t{78498});
  CHECK(scrub::math::prime_pi(std::int64_t{1000000000}) == std::int64_t{50847534});
}
TEST(nth_prime) {
  CHECK(scrub::math::nth_prime(std::int64_t{1}) == std::int64_t{2});
  CHECK(scrub::math::nth_prime(std::int64_t{10}) == std::int64_t{29});
  CHECK(scrub::math::nth_prime(std::int64_t{100}) == std::int64_t{541});
  CHECK(scrub::math::nth_prime(std::int64_t{1000}) == std::int64_t{7919});
  CHECK(scrub::math::nth_prime(std::int64_t{10000}) == std::int64_t{104729});
  CHECK(scrub::math::nth_prime(std::int64_t{1000000}) == std::int64_t{15485863});
  CHECK(scrub::math::nth_prime(std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(primes_up_to) {
  CE((scrub::math::primes_up_to(std::int64_t{30})), (std::vector<std::int64_t>{std::int64_t{2}, std::int64_t{3}, std::int64_t{5}, std::int64_t{7}, std::int64_t{11}, std::int64_t{13}, std::int64_t{17}, std::int64_t{19}, std::int64_t{23}, std::int64_t{29}}));
  CE((scrub::math::primes_up_to(std::int64_t{2})), (std::vector<std::int64_t>{std::int64_t{2}}));
  CE((scrub::math::primes_up_to(std::int64_t{1})), (std::vector<std::int64_t>{}));
  CE((scrub::math::primes_up_to(std::int64_t{100})), (std::vector<std::int64_t>{std::int64_t{2}, std::int64_t{3}, std::int64_t{5}, std::int64_t{7}, std::int64_t{11}, std::int64_t{13}, std::int64_t{17}, std::int64_t{19}, std::int64_t{23}, std::int64_t{29}, std::int64_t{31}, std::int64_t{37}, std::int64_t{41}, std::int64_t{43}, std::int64_t{47}, std::int64_t{53}, std::int64_t{59}, std::int64_t{61}, std::int64_t{67}, std::int64_t{71}, std::int64_t{73}, std::int64_t{79}, std::int64_t{83}, std::int64_t{89}, std::int64_t{97}}));
  CE((scrub::math::primes_up_to(std::int64_t{1000})), (std::vector<std::int64_t>{std::int64_t{2}, std::int64_t{3}, std::int64_t{5}, std::int64_t{7}, std::int64_t{11}, std::int64_t{13}, std::int64_t{17}, std::int64_t{19}, std::int64_t{23}, std::int64_t{29}, std::int64_t{31}, std::int64_t{37}, std::int64_t{41}, std::int64_t{43}, std::int64_t{47}, std::int64_t{53}, std::int64_t{59}, std::int64_t{61}, std::int64_t{67}, std::int64_t{71}, std::int64_t{73}, std::int64_t{79}, std::int64_t{83}, std::int64_t{89}, std::int64_t{97}, std::int64_t{101}, std::int64_t{103}, std::int64_t{107}, std::int64_t{109}, std::int64_t{113}, std::int64_t{127}, std::int64_t{131}, std::int64_t{137}, std::int64_t{139}, std::int64_t{149}, std::int64_t{151}, std::int64_t{157}, std::int64_t{163}, std::int64_t{167}, std::int64_t{173}, std::int64_t{179}, std::int64_t{181}, std::int64_t{191}, std::int64_t{193}, std::int64_t{197}, std::int64_t{199}, std::int64_t{211}, std::int64_t{223}, std::int64_t{227}, std::int64_t{229}, std::int64_t{233}, std::int64_t{239}, std::int64_t{241}, std::int64_t{251}, std::int64_t{257}, std::int64_t{263}, std::int64_t{269}, std::int64_t{271}, std::int64_t{277}, std::int64_t{281}, std::int64_t{283}, std::int64_t{293}, std::int64_t{307}, std::int64_t{311}, std::int64_t{313}, std::int64_t{317}, std::int64_t{331}, std::int64_t{337}, std::int64_t{347}, std::int64_t{349}, std::int64_t{353}, std::int64_t{359}, std::int64_t{367}, std::int64_t{373}, std::int64_t{379}, std::int64_t{383}, std::int64_t{389}, std::int64_t{397}, std::int64_t{401}, std::int64_t{409}, std::int64_t{419}, std::int64_t{421}, std::int64_t{431}, std::int64_t{433}, std::int64_t{439}, std::int64_t{443}, std::int64_t{449}, std::int64_t{457}, std::int64_t{461}, std::int64_t{463}, std::int64_t{467}, std::int64_t{479}, std::int64_t{487}, std::int64_t{491}, std::int64_t{499}, std::int64_t{503}, std::int64_t{509}, std::int64_t{521}, std::int64_t{523}, std::int64_t{541}, std::int64_t{547}, std::int64_t{557}, std::int64_t{563}, std::int64_t{569}, std::int64_t{571}, std::int64_t{577}, std::int64_t{587}, std::int64_t{593}, std::int64_t{599}, std::int64_t{601}, std::int64_t{607}, std::int64_t{613}, std::int64_t{617}, std::int64_t{619}, std::int64_t{631}, std::int64_t{641}, std::int64_t{643}, std::int64_t{647}, std::int64_t{653}, std::int64_t{659}, std::int64_t{661}, std::int64_t{673}, std::int64_t{677}, std::int64_t{683}, std::int64_t{691}, std::int64_t{701}, std::int64_t{709}, std::int64_t{719}, std::int64_t{727}, std::int64_t{733}, std::int64_t{739}, std::int64_t{743}, std::int64_t{751}, std::int64_t{757}, std::int64_t{761}, std::int64_t{769}, std::int64_t{773}, std::int64_t{787}, std::int64_t{797}, std::int64_t{809}, std::int64_t{811}, std::int64_t{821}, std::int64_t{823}, std::int64_t{827}, std::int64_t{829}, std::int64_t{839}, std::int64_t{853}, std::int64_t{857}, std::int64_t{859}, std::int64_t{863}, std::int64_t{877}, std::int64_t{881}, std::int64_t{883}, std::int64_t{887}, std::int64_t{907}, std::int64_t{911}, std::int64_t{919}, std::int64_t{929}, std::int64_t{937}, std::int64_t{941}, std::int64_t{947}, std::int64_t{953}, std::int64_t{967}, std::int64_t{971}, std::int64_t{977}, std::int64_t{983}, std::int64_t{991}, std::int64_t{997}}));
}
TEST(primes_between) {
  CE((scrub::math::primes_between(std::int64_t{10}, std::int64_t{30})), (std::vector<std::int64_t>{std::int64_t{11}, std::int64_t{13}, std::int64_t{17}, std::int64_t{19}, std::int64_t{23}, std::int64_t{29}}));
  CE((scrub::math::primes_between(std::int64_t{1}, std::int64_t{10})), (std::vector<std::int64_t>{std::int64_t{2}, std::int64_t{3}, std::int64_t{5}, std::int64_t{7}}));
  CE((scrub::math::primes_between(std::int64_t{100}, std::int64_t{100})), (std::vector<std::int64_t>{}));
  CE((scrub::math::primes_between(std::int64_t{1000000000}, std::int64_t{1000000100})), (std::vector<std::int64_t>{std::int64_t{1000000007}, std::int64_t{1000000009}, std::int64_t{1000000021}, std::int64_t{1000000033}, std::int64_t{1000000087}, std::int64_t{1000000093}, std::int64_t{1000000097}}));
  CE((scrub::math::primes_between(std::int64_t{30}, std::int64_t{10})), (std::vector<std::int64_t>{}));
}
TEST(smallest_prime_factor) {
  CHECK(scrub::math::smallest_prime_factor(std::int64_t{91}) == std::int64_t{7});
  CHECK(scrub::math::smallest_prime_factor(std::int64_t{97}) == std::int64_t{97});
  CHECK(scrub::math::smallest_prime_factor(std::int64_t{1048576}) == std::int64_t{2});
  CHECK(scrub::math::smallest_prime_factor(std::int64_t{600851475143}) == std::int64_t{71});
  CHECK(scrub::math::smallest_prime_factor(std::int64_t{1}) == scrub::math::int_invalid);
}
TEST(largest_prime_factor) {
  CHECK(scrub::math::largest_prime_factor(std::int64_t{600851475143}) == std::int64_t{6857});
  CHECK(scrub::math::largest_prime_factor(std::int64_t{91}) == std::int64_t{13});
  CHECK(scrub::math::largest_prime_factor(std::int64_t{13195}) == std::int64_t{29});
  CHECK(scrub::math::largest_prime_factor(std::int64_t{1099511627776}) == std::int64_t{2});
  CHECK(scrub::math::largest_prime_factor(std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(prime_factor_count) {
  CHECK(scrub::math::prime_factor_count(std::int64_t{12}) == std::int64_t{3});
  CHECK(scrub::math::prime_factor_count(std::int64_t{1}) == std::int64_t{0});
  CHECK(scrub::math::prime_factor_count(std::int64_t{97}) == std::int64_t{1});
  CHECK(scrub::math::prime_factor_count(std::int64_t{248832}) == std::int64_t{15});
  CHECK(scrub::math::prime_factor_count(std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(distinct_prime_factor_count) {
  CHECK(scrub::math::distinct_prime_factor_count(std::int64_t{12}) == std::int64_t{2});
  CHECK(scrub::math::distinct_prime_factor_count(std::int64_t{1}) == std::int64_t{0});
  CHECK(scrub::math::distinct_prime_factor_count(std::int64_t{30}) == std::int64_t{3});
  CHECK(scrub::math::distinct_prime_factor_count(std::int64_t{248832}) == std::int64_t{2});
  CHECK(scrub::math::distinct_prime_factor_count(std::int64_t{-3}) == scrub::math::int_invalid);
}
TEST(prime_factors) {
  CE((scrub::math::prime_factors(std::int64_t{360})), (std::vector<std::int64_t>{std::int64_t{2}, std::int64_t{2}, std::int64_t{2}, std::int64_t{3}, std::int64_t{3}, std::int64_t{5}}));
  CE((scrub::math::prime_factors(std::int64_t{97})), (std::vector<std::int64_t>{std::int64_t{97}}));
  CE((scrub::math::prime_factors(std::int64_t{1})), (std::vector<std::int64_t>{}));
  CE((scrub::math::prime_factors(std::int64_t{600851475143})), (std::vector<std::int64_t>{std::int64_t{71}, std::int64_t{839}, std::int64_t{1471}, std::int64_t{6857}}));
  CE((scrub::math::prime_factors(std::int64_t{998244359987710471})), (std::vector<std::int64_t>{std::int64_t{998244353}, std::int64_t{1000000007}}));
  CE((scrub::math::prime_factors(std::int64_t{9223372036854775807})), (std::vector<std::int64_t>{std::int64_t{7}, std::int64_t{7}, std::int64_t{73}, std::int64_t{127}, std::int64_t{337}, std::int64_t{92737}, std::int64_t{649657}}));
}
TEST(distinct_prime_factors) {
  CE((scrub::math::distinct_prime_factors(std::int64_t{360})), (std::vector<std::int64_t>{std::int64_t{2}, std::int64_t{3}, std::int64_t{5}}));
  CE((scrub::math::distinct_prime_factors(std::int64_t{97})), (std::vector<std::int64_t>{std::int64_t{97}}));
  CE((scrub::math::distinct_prime_factors(std::int64_t{1})), (std::vector<std::int64_t>{}));
  CE((scrub::math::distinct_prime_factors(std::int64_t{1048576})), (std::vector<std::int64_t>{std::int64_t{2}}));
}
TEST(radical) {
  CHECK(scrub::math::radical(std::int64_t{360}) == std::int64_t{30});
  CHECK(scrub::math::radical(std::int64_t{97}) == std::int64_t{97});
  CHECK(scrub::math::radical(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::radical(std::int64_t{1048576}) == std::int64_t{2});
  CHECK(scrub::math::radical(std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(is_squarefree) {
  CHECK(scrub::math::is_squarefree(std::int64_t{30}) == true);
  CHECK(scrub::math::is_squarefree(std::int64_t{12}) == false);
  CHECK(scrub::math::is_squarefree(std::int64_t{1}) == true);
  CHECK(scrub::math::is_squarefree(std::int64_t{49}) == false);
  CHECK(scrub::math::is_squarefree(std::int64_t{0}) == false);
}
TEST(is_semiprime) {
  CHECK(scrub::math::is_semiprime(std::int64_t{15}) == true);
  CHECK(scrub::math::is_semiprime(std::int64_t{4}) == true);
  CHECK(scrub::math::is_semiprime(std::int64_t{30}) == false);
  CHECK(scrub::math::is_semiprime(std::int64_t{97}) == false);
  CHECK(scrub::math::is_semiprime(std::int64_t{1}) == false);
  CHECK(scrub::math::is_semiprime(std::int64_t{998244359987710471}) == true);
}
TEST(is_prime_power) {
  CHECK(scrub::math::is_prime_power(std::int64_t{8}) == true);
  CHECK(scrub::math::is_prime_power(std::int64_t{9}) == true);
  CHECK(scrub::math::is_prime_power(std::int64_t{7}) == true);
  CHECK(scrub::math::is_prime_power(std::int64_t{6}) == false);
  CHECK(scrub::math::is_prime_power(std::int64_t{1}) == false);
  CHECK(scrub::math::is_prime_power(std::int64_t{205891132094649}) == true);
}
TEST(is_smooth) {
  CHECK(scrub::math::is_smooth(std::int64_t{360}, std::int64_t{5}) == true);
  CHECK(scrub::math::is_smooth(std::int64_t{14}, std::int64_t{5}) == false);
  CHECK(scrub::math::is_smooth(std::int64_t{1}, std::int64_t{2}) == true);
  CHECK(scrub::math::is_smooth(std::int64_t{1099511627776}, std::int64_t{2}) == true);
  CHECK(scrub::math::is_smooth(std::int64_t{97}, std::int64_t{50}) == false);
}
TEST(is_twin_prime) {
  CHECK(scrub::math::is_twin_prime(std::int64_t{11}) == true);
  CHECK(scrub::math::is_twin_prime(std::int64_t{13}) == true);
  CHECK(scrub::math::is_twin_prime(std::int64_t{23}) == false);
  CHECK(scrub::math::is_twin_prime(std::int64_t{7}) == true);
  CHECK(scrub::math::is_twin_prime(std::int64_t{2}) == false);
}
TEST(is_sophie_germain) {
  CHECK(scrub::math::is_sophie_germain(std::int64_t{11}) == true);
  CHECK(scrub::math::is_sophie_germain(std::int64_t{23}) == true);
  CHECK(scrub::math::is_sophie_germain(std::int64_t{7}) == false);
  CHECK(scrub::math::is_sophie_germain(std::int64_t{41}) == true);
  CHECK(scrub::math::is_sophie_germain(std::int64_t{1}) == false);
}
TEST(is_safe_prime) {
  CHECK(scrub::math::is_safe_prime(std::int64_t{23}) == true);
  CHECK(scrub::math::is_safe_prime(std::int64_t{47}) == true);
  CHECK(scrub::math::is_safe_prime(std::int64_t{13}) == false);
  CHECK(scrub::math::is_safe_prime(std::int64_t{7}) == true);
  CHECK(scrub::math::is_safe_prime(std::int64_t{11}) == true);
}
TEST(primorial) {
  CHECK(scrub::math::primorial(std::int64_t{10}) == std::int64_t{210});
  CHECK(scrub::math::primorial(std::int64_t{13}) == std::int64_t{30030});
  CHECK(scrub::math::primorial(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::primorial(std::int64_t{30}) == std::int64_t{6469693230});
  CHECK(scrub::math::primorial(std::int64_t{100}) == scrub::math::int_invalid);
}
TEST(carmichael_number_test) {
  CHECK(scrub::math::is_carmichael_number(std::int64_t{561}) == true);
  CHECK(scrub::math::is_carmichael_number(std::int64_t{1105}) == true);
  CHECK(scrub::math::is_carmichael_number(std::int64_t{1729}) == true);
  CHECK(scrub::math::is_carmichael_number(std::int64_t{91}) == false);
  CHECK(scrub::math::is_carmichael_number(std::int64_t{97}) == false);
  CHECK(scrub::math::is_carmichael_number(std::int64_t{6601}) == true);
}
TEST(divisors) {
  CE((scrub::math::divisors(std::int64_t{28})), (std::vector<std::int64_t>{std::int64_t{1}, std::int64_t{2}, std::int64_t{4}, std::int64_t{7}, std::int64_t{14}, std::int64_t{28}}));
  CE((scrub::math::divisors(std::int64_t{1})), (std::vector<std::int64_t>{std::int64_t{1}}));
  CE((scrub::math::divisors(std::int64_t{97})), (std::vector<std::int64_t>{std::int64_t{1}, std::int64_t{97}}));
  CE((scrub::math::divisors(std::int64_t{360})), (std::vector<std::int64_t>{std::int64_t{1}, std::int64_t{2}, std::int64_t{3}, std::int64_t{4}, std::int64_t{5}, std::int64_t{6}, std::int64_t{8}, std::int64_t{9}, std::int64_t{10}, std::int64_t{12}, std::int64_t{15}, std::int64_t{18}, std::int64_t{20}, std::int64_t{24}, std::int64_t{30}, std::int64_t{36}, std::int64_t{40}, std::int64_t{45}, std::int64_t{60}, std::int64_t{72}, std::int64_t{90}, std::int64_t{120}, std::int64_t{180}, std::int64_t{360}}));
  CE((scrub::math::divisors(std::int64_t{0})), (std::vector<std::int64_t>{}));
}
TEST(divisor_count) {
  CHECK(scrub::math::divisor_count(std::int64_t{360}) == std::int64_t{24});
  CHECK(scrub::math::divisor_count(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::divisor_count(std::int64_t{97}) == std::int64_t{2});
  CHECK(scrub::math::divisor_count(std::int64_t{1024}) == std::int64_t{11});
  CHECK(scrub::math::divisor_count(std::int64_t{735134400}) == std::int64_t{1344});
  CHECK(scrub::math::divisor_count(std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(divisor_sum) {
  CHECK(scrub::math::divisor_sum(std::int64_t{28}) == std::int64_t{56});
  CHECK(scrub::math::divisor_sum(std::int64_t{12}) == std::int64_t{28});
  CHECK(scrub::math::divisor_sum(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::divisor_sum(std::int64_t{97}) == std::int64_t{98});
  CHECK(scrub::math::divisor_sum(std::int64_t{360}) == std::int64_t{1170});
  CHECK(scrub::math::divisor_sum(std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(divisor_sigma) {
  CHECK(scrub::math::divisor_sigma(std::int64_t{12}, std::int64_t{0}) == std::int64_t{6});
  CHECK(scrub::math::divisor_sigma(std::int64_t{12}, std::int64_t{1}) == std::int64_t{28});
  CHECK(scrub::math::divisor_sigma(std::int64_t{12}, std::int64_t{2}) == std::int64_t{210});
  CHECK(scrub::math::divisor_sigma(std::int64_t{28}, std::int64_t{3}) == std::int64_t{25112});
  CHECK(scrub::math::divisor_sigma(std::int64_t{1}, std::int64_t{5}) == std::int64_t{1});
  CHECK(scrub::math::divisor_sigma(std::int64_t{0}, std::int64_t{1}) == scrub::math::int_invalid);
}
TEST(aliquot_sum) {
  CHECK(scrub::math::aliquot_sum(std::int64_t{12}) == std::int64_t{16});
  CHECK(scrub::math::aliquot_sum(std::int64_t{28}) == std::int64_t{28});
  CHECK(scrub::math::aliquot_sum(std::int64_t{1}) == std::int64_t{0});
  CHECK(scrub::math::aliquot_sum(std::int64_t{97}) == std::int64_t{1});
  CHECK(scrub::math::aliquot_sum(std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(euler_phi) {
  CHECK(scrub::math::euler_phi(std::int64_t{10}) == std::int64_t{4});
  CHECK(scrub::math::euler_phi(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::euler_phi(std::int64_t{97}) == std::int64_t{96});
  CHECK(scrub::math::euler_phi(std::int64_t{36}) == std::int64_t{12});
  CHECK(scrub::math::euler_phi(std::int64_t{1000}) == std::int64_t{400});
  CHECK(scrub::math::euler_phi(std::int64_t{600851475143}) == std::int64_t{591194251200});
  CHECK(scrub::math::euler_phi(std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(mobius) {
  CHECK(scrub::math::mobius(std::int64_t{30}) == std::int64_t{-1});
  CHECK(scrub::math::mobius(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::mobius(std::int64_t{6}) == std::int64_t{1});
  CHECK(scrub::math::mobius(std::int64_t{12}) == std::int64_t{0});
  CHECK(scrub::math::mobius(std::int64_t{97}) == std::int64_t{-1});
  CHECK(scrub::math::mobius(std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(carmichael_lambda) {
  CHECK(scrub::math::carmichael_lambda(std::int64_t{8}) == std::int64_t{2});
  CHECK(scrub::math::carmichael_lambda(std::int64_t{15}) == std::int64_t{4});
  CHECK(scrub::math::carmichael_lambda(std::int64_t{561}) == std::int64_t{80});
  CHECK(scrub::math::carmichael_lambda(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::carmichael_lambda(std::int64_t{97}) == std::int64_t{96});
  CHECK(scrub::math::carmichael_lambda(std::int64_t{100}) == std::int64_t{20});
}
TEST(is_perfect) {
  CHECK(scrub::math::is_perfect(std::int64_t{6}) == true);
  CHECK(scrub::math::is_perfect(std::int64_t{28}) == true);
  CHECK(scrub::math::is_perfect(std::int64_t{496}) == true);
  CHECK(scrub::math::is_perfect(std::int64_t{12}) == false);
  CHECK(scrub::math::is_perfect(std::int64_t{1}) == false);
  CHECK(scrub::math::is_perfect(std::int64_t{8128}) == true);
}
TEST(is_abundant) {
  CHECK(scrub::math::is_abundant(std::int64_t{12}) == true);
  CHECK(scrub::math::is_abundant(std::int64_t{18}) == true);
  CHECK(scrub::math::is_abundant(std::int64_t{28}) == false);
  CHECK(scrub::math::is_abundant(std::int64_t{10}) == false);
  CHECK(scrub::math::is_abundant(std::int64_t{945}) == true);
}
TEST(is_deficient) {
  CHECK(scrub::math::is_deficient(std::int64_t{8}) == true);
  CHECK(scrub::math::is_deficient(std::int64_t{12}) == false);
  CHECK(scrub::math::is_deficient(std::int64_t{28}) == false);
  CHECK(scrub::math::is_deficient(std::int64_t{97}) == true);
  CHECK(scrub::math::is_deficient(std::int64_t{1}) == true);
}
TEST(is_amicable) {
  CHECK(scrub::math::is_amicable(std::int64_t{220}) == true);
  CHECK(scrub::math::is_amicable(std::int64_t{284}) == true);
  CHECK(scrub::math::is_amicable(std::int64_t{6}) == false);
  CHECK(scrub::math::is_amicable(std::int64_t{1184}) == true);
  CHECK(scrub::math::is_amicable(std::int64_t{100}) == false);
}
TEST(isqrt) {
  CHECK(scrub::math::isqrt(std::int64_t{99}) == std::int64_t{9});
  CHECK(scrub::math::isqrt(std::int64_t{100}) == std::int64_t{10});
  CHECK(scrub::math::isqrt(std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::isqrt(std::int64_t{4611686018427387904}) == std::int64_t{2147483648});
  CHECK(scrub::math::isqrt(std::int64_t{9223372036854775807}) == std::int64_t{3037000499});
  CHECK(scrub::math::isqrt(std::int64_t{-1}) == scrub::math::int_invalid);
}
TEST(icbrt) {
  CHECK(scrub::math::icbrt(std::int64_t{27}) == std::int64_t{3});
  CHECK(scrub::math::icbrt(std::int64_t{26}) == std::int64_t{2});
  CHECK(scrub::math::icbrt(std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::icbrt(std::int64_t{-28}) == std::int64_t{-3});
  CHECK(scrub::math::icbrt(std::int64_t{9223372036854775807}) == std::int64_t{2097151});
  CHECK(scrub::math::icbrt(std::int64_t{1000000000000}) == std::int64_t{10000});
}
TEST(is_square) {
  CHECK(scrub::math::is_square(std::int64_t{49}) == true);
  CHECK(scrub::math::is_square(std::int64_t{50}) == false);
  CHECK(scrub::math::is_square(std::int64_t{0}) == true);
  CHECK(scrub::math::is_square(std::int64_t{-4}) == false);
  CHECK(scrub::math::is_square(std::int64_t{1}) == true);
  CHECK(scrub::math::is_square(std::int64_t{4611686014132420609}) == true);
}
TEST(is_cube) {
  CHECK(scrub::math::is_cube(std::int64_t{27}) == true);
  CHECK(scrub::math::is_cube(std::int64_t{-27}) == true);
  CHECK(scrub::math::is_cube(std::int64_t{28}) == false);
  CHECK(scrub::math::is_cube(std::int64_t{0}) == true);
  CHECK(scrub::math::is_cube(std::int64_t{1000000000000}) == true);
}
TEST(is_power_of) {
  CHECK(scrub::math::is_power_of(std::int64_t{81}, std::int64_t{3}) == true);
  CHECK(scrub::math::is_power_of(std::int64_t{82}, std::int64_t{3}) == false);
  CHECK(scrub::math::is_power_of(std::int64_t{1}, std::int64_t{7}) == true);
  CHECK(scrub::math::is_power_of(std::int64_t{1024}, std::int64_t{2}) == true);
  CHECK(scrub::math::is_power_of(std::int64_t{0}, std::int64_t{2}) == false);
  CHECK(scrub::math::is_power_of(std::int64_t{1000}, std::int64_t{10}) == true);
  CHECK(scrub::math::is_power_of(std::int64_t{5}, std::int64_t{1}) == false);
}
TEST(is_perfect_power) {
  CHECK(scrub::math::is_perfect_power(std::int64_t{64}) == true);
  CHECK(scrub::math::is_perfect_power(std::int64_t{72}) == false);
  CHECK(scrub::math::is_perfect_power(std::int64_t{1}) == false);
  CHECK(scrub::math::is_perfect_power(std::int64_t{1099511627776}) == true);
  CHECK(scrub::math::is_perfect_power(std::int64_t{437893890380859375}) == true);
  CHECK(scrub::math::is_perfect_power(std::int64_t{97}) == false);
}
TEST(perfect_power_decompose) {
  {
    auto t_ = scrub::math::perfect_power_decompose(std::int64_t{64});
    CHECK(std::get<0>(t_) == std::int64_t{2});
    CHECK(std::get<1>(t_) == std::int64_t{6});
  }
  {
    auto t_ = scrub::math::perfect_power_decompose(std::int64_t{72});
    CHECK(std::get<0>(t_) == std::int64_t{72});
    CHECK(std::get<1>(t_) == std::int64_t{1});
  }
  {
    auto t_ = scrub::math::perfect_power_decompose(std::int64_t{81});
    CHECK(std::get<0>(t_) == std::int64_t{3});
    CHECK(std::get<1>(t_) == std::int64_t{4});
  }
  {
    auto t_ = scrub::math::perfect_power_decompose(std::int64_t{1099511627776});
    CHECK(std::get<0>(t_) == std::int64_t{2});
    CHECK(std::get<1>(t_) == std::int64_t{40});
  }
  {
    auto t_ = scrub::math::perfect_power_decompose(std::int64_t{97});
    CHECK(std::get<0>(t_) == std::int64_t{97});
    CHECK(std::get<1>(t_) == std::int64_t{1});
  }
  {
    auto t_ = scrub::math::perfect_power_decompose(std::int64_t{1});
    CHECK(std::get<0>(t_) == std::int64_t{1});
    CHECK(std::get<1>(t_) == std::int64_t{1});
  }
}
TEST(is_sum_of_two_squares) {
  CHECK(scrub::math::is_sum_of_two_squares(std::int64_t{25}) == true);
  CHECK(scrub::math::is_sum_of_two_squares(std::int64_t{5}) == true);
  CHECK(scrub::math::is_sum_of_two_squares(std::int64_t{3}) == false);
  CHECK(scrub::math::is_sum_of_two_squares(std::int64_t{21}) == false);
  CHECK(scrub::math::is_sum_of_two_squares(std::int64_t{0}) == true);
  CHECK(scrub::math::is_sum_of_two_squares(std::int64_t{2000000014}) == false);
}
TEST(sum_of_two_squares) {
  {
    auto t_ = scrub::math::sum_of_two_squares(std::int64_t{13});
    CHECK(std::get<0>(t_) == std::int64_t{2});
    CHECK(std::get<1>(t_) == std::int64_t{3});
  }
  {
    auto t_ = scrub::math::sum_of_two_squares(std::int64_t{5});
    CHECK(std::get<0>(t_) == std::int64_t{1});
    CHECK(std::get<1>(t_) == std::int64_t{2});
  }
  {
    auto t_ = scrub::math::sum_of_two_squares(std::int64_t{2});
    CHECK(std::get<0>(t_) == std::int64_t{1});
    CHECK(std::get<1>(t_) == std::int64_t{1});
  }
  {
    auto t_ = scrub::math::sum_of_two_squares(std::int64_t{26});
    CHECK(std::get<0>(t_) == std::int64_t{1});
    CHECK(std::get<1>(t_) == std::int64_t{5});
  }
  {
    auto t_ = scrub::math::sum_of_two_squares(std::int64_t{1000000009});
    CHECK(std::get<0>(t_) == std::int64_t{3747});
    CHECK(std::get<1>(t_) == std::int64_t{31400});
  }
  {
    auto t_ = scrub::math::sum_of_two_squares(std::int64_t{0});
    CHECK(std::get<0>(t_) == std::int64_t{0});
    CHECK(std::get<1>(t_) == std::int64_t{0});
  }
  {
    auto t_ = scrub::math::sum_of_two_squares(std::int64_t{3});
    CHECK(std::get<0>(t_) == scrub::math::int_invalid);
    CHECK(std::get<1>(t_) == scrub::math::int_invalid);
  }
}
TEST(is_sum_of_three_squares) {
  CHECK(scrub::math::is_sum_of_three_squares(std::int64_t{6}) == true);
  CHECK(scrub::math::is_sum_of_three_squares(std::int64_t{7}) == false);
  CHECK(scrub::math::is_sum_of_three_squares(std::int64_t{28}) == false);
  CHECK(scrub::math::is_sum_of_three_squares(std::int64_t{30}) == true);
  CHECK(scrub::math::is_sum_of_three_squares(std::int64_t{0}) == true);
  CHECK(scrub::math::is_sum_of_three_squares(std::int64_t{-1}) == false);
}
TEST(mod_pow) {
  CHECK(scrub::math::mod_pow(std::int64_t{2}, std::int64_t{10}, std::int64_t{1000}) == std::int64_t{24});
  CHECK(scrub::math::mod_pow(std::int64_t{3}, std::int64_t{200}, std::int64_t{13}) == std::int64_t{9});
  CHECK(scrub::math::mod_pow(std::int64_t{-2}, std::int64_t{3}, std::int64_t{7}) == std::int64_t{6});
  CHECK(scrub::math::mod_pow(std::int64_t{7}, std::int64_t{0}, std::int64_t{5}) == std::int64_t{1});
  CHECK(scrub::math::mod_pow(std::int64_t{5}, std::int64_t{3}, std::int64_t{1}) == std::int64_t{0});
  CHECK(scrub::math::mod_pow(std::int64_t{123456789}, std::int64_t{987654321}, std::int64_t{1000000007}) == std::int64_t{652541198});
  CHECK(scrub::math::mod_pow(std::int64_t{2}, std::int64_t{4611686018427387904}, std::int64_t{2305843009213693951}) == std::int64_t{16});
  CHECK(scrub::math::mod_pow(std::int64_t{2}, std::int64_t{-1}, std::int64_t{5}) == scrub::math::int_invalid);
  CHECK(scrub::math::mod_pow(std::int64_t{2}, std::int64_t{3}, std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(mod_inverse) {
  CHECK(scrub::math::mod_inverse(std::int64_t{3}, std::int64_t{11}) == std::int64_t{4});
  CHECK(scrub::math::mod_inverse(std::int64_t{7}, std::int64_t{26}) == std::int64_t{15});
  CHECK(scrub::math::mod_inverse(std::int64_t{10}, std::int64_t{17}) == std::int64_t{12});
  CHECK(scrub::math::mod_inverse(std::int64_t{-3}, std::int64_t{11}) == std::int64_t{7});
  CHECK(scrub::math::mod_inverse(std::int64_t{4}, std::int64_t{8}) == scrub::math::int_invalid);
  CHECK(scrub::math::mod_inverse(std::int64_t{1}, std::int64_t{1}) == std::int64_t{0});
  CHECK(scrub::math::mod_inverse(std::int64_t{123456789}, std::int64_t{1000000007}) == std::int64_t{18633540});
  CHECK(scrub::math::mod_inverse(std::int64_t{5}, std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(jacobi) {
  CHECK(scrub::math::jacobi(std::int64_t{2}, std::int64_t{15}) == std::int64_t{1});
  CHECK(scrub::math::jacobi(std::int64_t{5}, std::int64_t{21}) == std::int64_t{1});
  CHECK(scrub::math::jacobi(std::int64_t{7}, std::int64_t{9}) == std::int64_t{1});
  CHECK(scrub::math::jacobi(std::int64_t{-1}, std::int64_t{7}) == std::int64_t{-1});
  CHECK(scrub::math::jacobi(std::int64_t{0}, std::int64_t{5}) == std::int64_t{0});
  CHECK(scrub::math::jacobi(std::int64_t{3}, std::int64_t{4}) == scrub::math::int_invalid);
}
TEST(legendre) {
  CHECK(scrub::math::legendre(std::int64_t{2}, std::int64_t{7}) == std::int64_t{1});
  CHECK(scrub::math::legendre(std::int64_t{3}, std::int64_t{7}) == std::int64_t{-1});
  CHECK(scrub::math::legendre(std::int64_t{5}, std::int64_t{11}) == std::int64_t{1});
  CHECK(scrub::math::legendre(std::int64_t{14}, std::int64_t{7}) == std::int64_t{0});
  CHECK(scrub::math::legendre(std::int64_t{-1}, std::int64_t{13}) == std::int64_t{1});
  CHECK(scrub::math::legendre(std::int64_t{2}, std::int64_t{9}) == scrub::math::int_invalid);
}
TEST(is_quadratic_residue) {
  CHECK(scrub::math::is_quadratic_residue(std::int64_t{2}, std::int64_t{7}) == true);
  CHECK(scrub::math::is_quadratic_residue(std::int64_t{3}, std::int64_t{7}) == false);
  CHECK(scrub::math::is_quadratic_residue(std::int64_t{4}, std::int64_t{15}) == true);
  CHECK(scrub::math::is_quadratic_residue(std::int64_t{3}, std::int64_t{8}) == false);
  CHECK(scrub::math::is_quadratic_residue(std::int64_t{1}, std::int64_t{8}) == true);
  CHECK(scrub::math::is_quadratic_residue(std::int64_t{0}, std::int64_t{9}) == true);
  CHECK(scrub::math::is_quadratic_residue(std::int64_t{-1}, std::int64_t{13}) == true);
  CHECK(scrub::math::is_quadratic_residue(std::int64_t{5}, std::int64_t{1}) == true);
}
TEST(mod_sqrt) {
  CHECK(scrub::math::mod_sqrt(std::int64_t{2}, std::int64_t{7}) == std::int64_t{3});
  CHECK(scrub::math::mod_sqrt(std::int64_t{10}, std::int64_t{13}) == std::int64_t{6});
  CHECK(scrub::math::mod_sqrt(std::int64_t{4}, std::int64_t{17}) == std::int64_t{2});
  CHECK(scrub::math::mod_sqrt(std::int64_t{0}, std::int64_t{11}) == std::int64_t{0});
  CHECK(scrub::math::mod_sqrt(std::int64_t{2}, std::int64_t{1000000007}) == std::int64_t{59713600});
  CHECK(scrub::math::mod_sqrt(std::int64_t{3}, std::int64_t{7}) == scrub::math::int_invalid);
  CHECK(scrub::math::mod_sqrt(std::int64_t{2}, std::int64_t{9}) == scrub::math::int_invalid);
}
TEST(multiplicative_order) {
  CHECK(scrub::math::multiplicative_order(std::int64_t{2}, std::int64_t{7}) == std::int64_t{3});
  CHECK(scrub::math::multiplicative_order(std::int64_t{3}, std::int64_t{7}) == std::int64_t{6});
  CHECK(scrub::math::multiplicative_order(std::int64_t{10}, std::int64_t{7}) == std::int64_t{6});
  CHECK(scrub::math::multiplicative_order(std::int64_t{2}, std::int64_t{1000000007}) == std::int64_t{500000003});
  CHECK(scrub::math::multiplicative_order(std::int64_t{5}, std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::multiplicative_order(std::int64_t{2}, std::int64_t{8}) == scrub::math::int_invalid);
}
TEST(primitive_root) {
  CHECK(scrub::math::primitive_root(std::int64_t{7}) == std::int64_t{3});
  CHECK(scrub::math::primitive_root(std::int64_t{11}) == std::int64_t{2});
  CHECK(scrub::math::primitive_root(std::int64_t{13}) == std::int64_t{2});
  CHECK(scrub::math::primitive_root(std::int64_t{9}) == std::int64_t{2});
  CHECK(scrub::math::primitive_root(std::int64_t{14}) == std::int64_t{3});
  CHECK(scrub::math::primitive_root(std::int64_t{2}) == std::int64_t{1});
  CHECK(scrub::math::primitive_root(std::int64_t{4}) == std::int64_t{3});
  CHECK(scrub::math::primitive_root(std::int64_t{998244353}) == std::int64_t{3});
  CHECK(scrub::math::primitive_root(std::int64_t{8}) == scrub::math::int_invalid);
  CHECK(scrub::math::primitive_root(std::int64_t{15}) == scrub::math::int_invalid);
}
TEST(chinese_remainder) {
  CHECK(scrub::math::chinese_remainder(std::int64_t{2}, std::int64_t{3}, std::int64_t{3}, std::int64_t{5}) == std::int64_t{8});
  CHECK(scrub::math::chinese_remainder(std::int64_t{1}, std::int64_t{4}, std::int64_t{3}, std::int64_t{6}) == std::int64_t{9});
  CHECK(scrub::math::chinese_remainder(std::int64_t{0}, std::int64_t{2}, std::int64_t{1}, std::int64_t{4}) == scrub::math::int_invalid);
  CHECK(scrub::math::chinese_remainder(std::int64_t{5}, std::int64_t{7}, std::int64_t{3}, std::int64_t{11}) == std::int64_t{47});
  CHECK(scrub::math::chinese_remainder(std::int64_t{2}, std::int64_t{1000000007}, std::int64_t{5}, std::int64_t{998244353}) == std::int64_t{983498021884486107});
  CHECK(scrub::math::chinese_remainder(std::int64_t{1}, std::int64_t{4}, std::int64_t{2}, std::int64_t{6}) == scrub::math::int_invalid);
}
TEST(crt) {
  CHECK(scrub::math::crt(std::vector<std::int64_t>{std::int64_t{2}, std::int64_t{3}, std::int64_t{2}}, std::vector<std::int64_t>{std::int64_t{3}, std::int64_t{5}, std::int64_t{7}}) == std::int64_t{23});
  CHECK(scrub::math::crt(std::vector<std::int64_t>{std::int64_t{1}}, std::vector<std::int64_t>{std::int64_t{5}}) == std::int64_t{1});
  CHECK(scrub::math::crt(std::vector<std::int64_t>{std::int64_t{0}, std::int64_t{0}}, std::vector<std::int64_t>{std::int64_t{4}, std::int64_t{6}}) == std::int64_t{0});
  CHECK(scrub::math::crt(std::vector<std::int64_t>{std::int64_t{1}, std::int64_t{2}}, std::vector<std::int64_t>{std::int64_t{3}}) == scrub::math::int_invalid);
  CHECK(scrub::math::crt(std::vector<std::int64_t>{std::int64_t{1}, std::int64_t{2}}, std::vector<std::int64_t>{std::int64_t{4}, std::int64_t{6}}) == scrub::math::int_invalid);
}
TEST(digit_sum) {
  CHECK(scrub::math::digit_sum(std::int64_t{9875}, std::int64_t{10}) == std::int64_t{29});
  CHECK(scrub::math::digit_sum(std::int64_t{255}, std::int64_t{16}) == std::int64_t{30});
  CHECK(scrub::math::digit_sum(std::int64_t{0}, std::int64_t{10}) == std::int64_t{0});
  CHECK(scrub::math::digit_sum(std::int64_t{-123}, std::int64_t{10}) == std::int64_t{6});
  CHECK(scrub::math::digit_sum(std::int64_t{1023}, std::int64_t{2}) == std::int64_t{10});
  CHECK(scrub::math::digit_sum(std::int64_t{5}, std::int64_t{1}) == scrub::math::int_invalid);
}
TEST(digital_root) {
  CHECK(scrub::math::digital_root(std::int64_t{9875}) == std::int64_t{2});
  CHECK(scrub::math::digital_root(std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::digital_root(std::int64_t{9}) == std::int64_t{9});
  CHECK(scrub::math::digital_root(std::int64_t{-38}) == std::int64_t{2});
  CHECK(scrub::math::digital_root(std::int64_t{1234567890123}) == std::int64_t{6});
}
TEST(digit_count) {
  CHECK(scrub::math::digit_count(std::int64_t{1000}, std::int64_t{10}) == std::int64_t{4});
  CHECK(scrub::math::digit_count(std::int64_t{999}, std::int64_t{10}) == std::int64_t{3});
  CHECK(scrub::math::digit_count(std::int64_t{0}, std::int64_t{10}) == std::int64_t{1});
  CHECK(scrub::math::digit_count(std::int64_t{255}, std::int64_t{2}) == std::int64_t{8});
  CHECK(scrub::math::digit_count(std::int64_t{-12345}, std::int64_t{10}) == std::int64_t{5});
  CHECK(scrub::math::digit_count(std::int64_t{5}, std::int64_t{1}) == scrub::math::int_invalid);
}
TEST(reverse_digits) {
  CHECK(scrub::math::reverse_digits(std::int64_t{12345}) == std::int64_t{54321});
  CHECK(scrub::math::reverse_digits(std::int64_t{1200}) == std::int64_t{21});
  CHECK(scrub::math::reverse_digits(std::int64_t{-908}) == std::int64_t{-809});
  CHECK(scrub::math::reverse_digits(std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::reverse_digits(std::int64_t{9223372036854775807}) == std::int64_t{7085774586302733229});
  CHECK(scrub::math::reverse_digits(std::int64_t{1999999999999999999}) == scrub::math::int_invalid);
}
TEST(is_palindrome) {
  CHECK(scrub::math::is_palindrome(std::int64_t{12321}, std::int64_t{10}) == true);
  CHECK(scrub::math::is_palindrome(std::int64_t{12345}, std::int64_t{10}) == false);
  CHECK(scrub::math::is_palindrome(std::int64_t{5}, std::int64_t{2}) == true);
  CHECK(scrub::math::is_palindrome(std::int64_t{0}, std::int64_t{10}) == true);
  CHECK(scrub::math::is_palindrome(std::int64_t{-121}, std::int64_t{10}) == false);
  CHECK(scrub::math::is_palindrome(std::int64_t{585}, std::int64_t{2}) == true);
  CHECK(scrub::math::is_palindrome(std::int64_t{7}, std::int64_t{37}) == false);
}
TEST(to_base) {
  CHECK(std::string(scrub::math::to_base(std::int64_t{255}, std::int64_t{16})) == std::string("ff"));
  CHECK(std::string(scrub::math::to_base(std::int64_t{5}, std::int64_t{2})) == std::string("101"));
  CHECK(std::string(scrub::math::to_base(std::int64_t{0}, std::int64_t{2})) == std::string("0"));
  CHECK(std::string(scrub::math::to_base(std::int64_t{-255}, std::int64_t{16})) == std::string("-ff"));
  CHECK(std::string(scrub::math::to_base(std::int64_t{123456789}, std::int64_t{36})) == std::string("21i3v9"));
  CHECK(std::string(scrub::math::to_base(std::int64_t{8}, std::int64_t{8})) == std::string("10"));
  CHECK(std::string(scrub::math::to_base(std::int64_t{10}, std::int64_t{1})) == std::string(""));
}
TEST(from_base) {
  CHECK(scrub::math::from_base(std::string_view("ff"), std::int64_t{16}) == std::int64_t{255});
  CHECK(scrub::math::from_base(std::string_view("101"), std::int64_t{2}) == std::int64_t{5});
  CHECK(scrub::math::from_base(std::string_view("-7F"), std::int64_t{16}) == std::int64_t{-127});
  CHECK(scrub::math::from_base(std::string_view("zz"), std::int64_t{36}) == std::int64_t{1295});
  CHECK(scrub::math::from_base(std::string_view("12"), std::int64_t{2}) == scrub::math::int_invalid);
  CHECK(scrub::math::from_base(std::string_view(""), std::int64_t{10}) == scrub::math::int_invalid);
  CHECK(scrub::math::from_base(std::string_view("0"), std::int64_t{2}) == std::int64_t{0});
  CHECK(scrub::math::from_base(std::string_view("777"), std::int64_t{8}) == std::int64_t{511});
  CHECK(scrub::math::from_base(std::string_view("-"), std::int64_t{10}) == scrub::math::int_invalid);
}
TEST(to_roman) {
  CHECK(std::string(scrub::math::to_roman(std::int64_t{1994})) == std::string("MCMXCIV"));
  CHECK(std::string(scrub::math::to_roman(std::int64_t{4})) == std::string("IV"));
  CHECK(std::string(scrub::math::to_roman(std::int64_t{3999})) == std::string("MMMCMXCIX"));
  CHECK(std::string(scrub::math::to_roman(std::int64_t{1})) == std::string("I"));
  CHECK(std::string(scrub::math::to_roman(std::int64_t{0})) == std::string(""));
  CHECK(std::string(scrub::math::to_roman(std::int64_t{4000})) == std::string(""));
  CHECK(std::string(scrub::math::to_roman(std::int64_t{2024})) == std::string("MMXXIV"));
}
TEST(from_roman) {
  CHECK(scrub::math::from_roman(std::string_view("MCMXCIV")) == std::int64_t{1994});
  CHECK(scrub::math::from_roman(std::string_view("IV")) == std::int64_t{4});
  CHECK(scrub::math::from_roman(std::string_view("III")) == std::int64_t{3});
  CHECK(scrub::math::from_roman(std::string_view("MMMCMXCIX")) == std::int64_t{3999});
  CHECK(scrub::math::from_roman(std::string_view("IIII")) == scrub::math::int_invalid);
  CHECK(scrub::math::from_roman(std::string_view("IC")) == scrub::math::int_invalid);
  CHECK(scrub::math::from_roman(std::string_view("")) == scrub::math::int_invalid);
  CHECK(scrub::math::from_roman(std::string_view("ABC")) == scrub::math::int_invalid);
  CHECK(scrub::math::from_roman(std::string_view("XLII")) == std::int64_t{42});
}
TEST(is_happy) {
  CHECK(scrub::math::is_happy(std::int64_t{7}) == true);
  CHECK(scrub::math::is_happy(std::int64_t{19}) == true);
  CHECK(scrub::math::is_happy(std::int64_t{4}) == false);
  CHECK(scrub::math::is_happy(std::int64_t{1}) == true);
  CHECK(scrub::math::is_happy(std::int64_t{0}) == false);
  CHECK(scrub::math::is_happy(std::int64_t{100}) == true);
  CHECK(scrub::math::is_happy(std::int64_t{1000}) == true);
}
TEST(is_harshad) {
  CHECK(scrub::math::is_harshad(std::int64_t{18}) == true);
  CHECK(scrub::math::is_harshad(std::int64_t{19}) == false);
  CHECK(scrub::math::is_harshad(std::int64_t{21}) == true);
  CHECK(scrub::math::is_harshad(std::int64_t{1729}) == true);
  CHECK(scrub::math::is_harshad(std::int64_t{0}) == false);
}
TEST(is_narcissistic) {
  CHECK(scrub::math::is_narcissistic(std::int64_t{153}) == true);
  CHECK(scrub::math::is_narcissistic(std::int64_t{9474}) == true);
  CHECK(scrub::math::is_narcissistic(std::int64_t{154}) == false);
  CHECK(scrub::math::is_narcissistic(std::int64_t{5}) == true);
  CHECK(scrub::math::is_narcissistic(std::int64_t{0}) == true);
  CHECK(scrub::math::is_narcissistic(std::int64_t{548834}) == true);
}
TEST(collatz_steps) {
  CHECK(scrub::math::collatz_steps(std::int64_t{27}) == std::int64_t{111});
  CHECK(scrub::math::collatz_steps(std::int64_t{1}) == std::int64_t{0});
  CHECK(scrub::math::collatz_steps(std::int64_t{6}) == std::int64_t{8});
  CHECK(scrub::math::collatz_steps(std::int64_t{97}) == std::int64_t{118});
  CHECK(scrub::math::collatz_steps(std::int64_t{837799}) == std::int64_t{524});
  CHECK(scrub::math::collatz_steps(std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(collatz_peak) {
  CHECK(scrub::math::collatz_peak(std::int64_t{27}) == std::int64_t{9232});
  CHECK(scrub::math::collatz_peak(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::collatz_peak(std::int64_t{7}) == std::int64_t{52});
  CHECK(scrub::math::collatz_peak(std::int64_t{97}) == std::int64_t{9232});
  CHECK(scrub::math::collatz_peak(std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(fibonacci) {
  CHECK(scrub::math::fibonacci(std::int64_t{10}) == std::int64_t{55});
  CHECK(scrub::math::fibonacci(std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::fibonacci(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::fibonacci(std::int64_t{50}) == std::int64_t{12586269025});
  CHECK(scrub::math::fibonacci(std::int64_t{92}) == std::int64_t{7540113804746346429});
  CHECK(scrub::math::fibonacci(std::int64_t{-6}) == std::int64_t{-8});
  CHECK(scrub::math::fibonacci(std::int64_t{-7}) == std::int64_t{13});
  CHECK(scrub::math::fibonacci(std::int64_t{93}) == scrub::math::int_invalid);
}
TEST(fibonacci_f) {
  CHECK_NEAR(scrub::math::fibonacci_f(std::int64_t{10}), 55.0, 1e-13);
  CHECK_NEAR(scrub::math::fibonacci_f(std::int64_t{78}), 8944394323791464.0, 1e-13);
  CHECK_NEAR(scrub::math::fibonacci_f(std::int64_t{100}), 3.542248481792619e+20, 1e-13);
  CHECK_NEAR(scrub::math::fibonacci_f(std::int64_t{500}), 1.3942322456169787e+104, 1e-13);
  CHECK_NEAR(scrub::math::fibonacci_f(std::int64_t{1476}), 1.3069892237633993e+308, 1e-13);
  CHECK_NEAR(scrub::math::fibonacci_f(std::int64_t{1477}), scrub::Inf, 1e-13);
  CHECK_NAN(scrub::math::fibonacci_f(std::int64_t{-1}));
}
TEST(lucas) {
  CHECK(scrub::math::lucas(std::int64_t{10}) == std::int64_t{123});
  CHECK(scrub::math::lucas(std::int64_t{0}) == std::int64_t{2});
  CHECK(scrub::math::lucas(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::lucas(std::int64_t{90}) == std::int64_t{6440026026380244498});
  CHECK(scrub::math::lucas(std::int64_t{-3}) == std::int64_t{-4});
  CHECK(scrub::math::lucas(std::int64_t{91}) == scrub::math::int_invalid);
}
TEST(tribonacci) {
  CHECK(scrub::math::tribonacci(std::int64_t{10}) == std::int64_t{81});
  CHECK(scrub::math::tribonacci(std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::tribonacci(std::int64_t{2}) == std::int64_t{1});
  CHECK(scrub::math::tribonacci(std::int64_t{3}) == std::int64_t{1});
  CHECK(scrub::math::tribonacci(std::int64_t{30}) == std::int64_t{15902591});
  CHECK(scrub::math::tribonacci(std::int64_t{-1}) == scrub::math::int_invalid);
}
TEST(pell) {
  CHECK(scrub::math::pell(std::int64_t{10}) == std::int64_t{2378});
  CHECK(scrub::math::pell(std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::pell(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::pell(std::int64_t{20}) == std::int64_t{15994428});
  CHECK(scrub::math::pell(std::int64_t{-1}) == scrub::math::int_invalid);
}
TEST(jacobsthal) {
  CHECK(scrub::math::jacobsthal(std::int64_t{10}) == std::int64_t{341});
  CHECK(scrub::math::jacobsthal(std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::jacobsthal(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::jacobsthal(std::int64_t{5}) == std::int64_t{11});
  CHECK(scrub::math::jacobsthal(std::int64_t{-1}) == scrub::math::int_invalid);
}
TEST(padovan) {
  CHECK(scrub::math::padovan(std::int64_t{10}) == std::int64_t{12});
  CHECK(scrub::math::padovan(std::int64_t{0}) == std::int64_t{1});
  CHECK(scrub::math::padovan(std::int64_t{3}) == std::int64_t{2});
  CHECK(scrub::math::padovan(std::int64_t{30}) == std::int64_t{3329});
  CHECK(scrub::math::padovan(std::int64_t{-1}) == scrub::math::int_invalid);
}
TEST(bernoulli_number) {
  CHECK_NEAR(scrub::math::bernoulli_number(std::int64_t{0}), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::bernoulli_number(std::int64_t{1}), (-0.5), 1e-12);
  CHECK_NEAR(scrub::math::bernoulli_number(std::int64_t{2}), 0.16666666666666666, 1e-12);
  CHECK_NEAR(scrub::math::bernoulli_number(std::int64_t{4}), (-0.03333333333333333), 1e-12);
  CHECK_NEAR(scrub::math::bernoulli_number(std::int64_t{12}), (-0.2531135531135531), 1e-12);
  CHECK_NEAR(scrub::math::bernoulli_number(std::int64_t{20}), (-529.1242424242424), 1e-12);
  CHECK_NEAR(scrub::math::bernoulli_number(std::int64_t{60}), (-2.1399949257225335e+34), 1e-12);
  CHECK_NEAR(scrub::math::bernoulli_number(std::int64_t{80}), (-2.001558323324837e+55), 1e-12);
  CHECK_NEAR(scrub::math::bernoulli_number(std::int64_t{100}), (-2.8382249570693707e+78), 1e-12);
  CZ(scrub::math::bernoulli_number(std::int64_t{3}), 1e-12);
  CHECK_NAN(scrub::math::bernoulli_number(std::int64_t{-1}));
}
TEST(partition_count) {
  CHECK(scrub::math::partition_count(std::int64_t{5}) == std::int64_t{7});
  CHECK(scrub::math::partition_count(std::int64_t{0}) == std::int64_t{1});
  CHECK(scrub::math::partition_count(std::int64_t{10}) == std::int64_t{42});
  CHECK(scrub::math::partition_count(std::int64_t{100}) == std::int64_t{190569292});
  CHECK(scrub::math::partition_count(std::int64_t{200}) == std::int64_t{3972999029388});
  CHECK(scrub::math::partition_count(std::int64_t{405}) == std::int64_t{9147679068859117602});
  CHECK(scrub::math::partition_count(std::int64_t{406}) == scrub::math::int_invalid);
  CHECK(scrub::math::partition_count(std::int64_t{-1}) == scrub::math::int_invalid);
}
TEST(partitions_distinct) {
  CHECK(scrub::math::partitions_distinct(std::int64_t{6}) == std::int64_t{4});
  CHECK(scrub::math::partitions_distinct(std::int64_t{0}) == std::int64_t{1});
  CHECK(scrub::math::partitions_distinct(std::int64_t{10}) == std::int64_t{10});
  CHECK(scrub::math::partitions_distinct(std::int64_t{50}) == std::int64_t{3658});
  CHECK(scrub::math::partitions_distinct(std::int64_t{100}) == std::int64_t{444793});
  CHECK(scrub::math::partitions_distinct(std::int64_t{-1}) == scrub::math::int_invalid);
}
TEST(polygonal_number) {
  CHECK(scrub::math::polygonal_number(std::int64_t{5}, std::int64_t{3}) == std::int64_t{15});
  CHECK(scrub::math::polygonal_number(std::int64_t{5}, std::int64_t{4}) == std::int64_t{25});
  CHECK(scrub::math::polygonal_number(std::int64_t{5}, std::int64_t{5}) == std::int64_t{35});
  CHECK(scrub::math::polygonal_number(std::int64_t{5}, std::int64_t{6}) == std::int64_t{45});
  CHECK(scrub::math::polygonal_number(std::int64_t{10}, std::int64_t{8}) == std::int64_t{280});
  CHECK(scrub::math::polygonal_number(std::int64_t{-2}, std::int64_t{5}) == std::int64_t{7});
  CHECK(scrub::math::polygonal_number(std::int64_t{0}, std::int64_t{7}) == std::int64_t{0});
  CHECK(scrub::math::polygonal_number(std::int64_t{10}, std::int64_t{2}) == scrub::math::int_invalid);
}
TEST(triangular) {
  CHECK(scrub::math::triangular(std::int64_t{10}) == std::int64_t{55});
  CHECK(scrub::math::triangular(std::int64_t{100}) == std::int64_t{5050});
  CHECK(scrub::math::triangular(std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::triangular(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::triangular(std::int64_t{4294967295}) == std::int64_t{9223372034707292160});
}
TEST(pentagonal) {
  CHECK(scrub::math::pentagonal(std::int64_t{5}) == std::int64_t{35});
  CHECK(scrub::math::pentagonal(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::pentagonal(std::int64_t{-2}) == std::int64_t{7});
  CHECK(scrub::math::pentagonal(std::int64_t{100}) == std::int64_t{14950});
}
TEST(hexagonal) {
  CHECK(scrub::math::hexagonal(std::int64_t{5}) == std::int64_t{45});
  CHECK(scrub::math::hexagonal(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::hexagonal(std::int64_t{100}) == std::int64_t{19900});
}
TEST(heptagonal) {
  CHECK(scrub::math::heptagonal(std::int64_t{5}) == std::int64_t{55});
  CHECK(scrub::math::heptagonal(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::heptagonal(std::int64_t{100}) == std::int64_t{24850});
}
TEST(octagonal) {
  CHECK(scrub::math::octagonal(std::int64_t{5}) == std::int64_t{65});
  CHECK(scrub::math::octagonal(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::octagonal(std::int64_t{100}) == std::int64_t{29800});
}
TEST(pronic) {
  CHECK(scrub::math::pronic(std::int64_t{5}) == std::int64_t{30});
  CHECK(scrub::math::pronic(std::int64_t{1}) == std::int64_t{2});
  CHECK(scrub::math::pronic(std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::pronic(std::int64_t{1000}) == std::int64_t{1001000});
}
TEST(tetrahedral) {
  CHECK(scrub::math::tetrahedral(std::int64_t{5}) == std::int64_t{35});
  CHECK(scrub::math::tetrahedral(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::tetrahedral(std::int64_t{100}) == std::int64_t{171700});
  CHECK(scrub::math::tetrahedral(std::int64_t{0}) == std::int64_t{0});
}
TEST(square_pyramidal) {
  CHECK(scrub::math::square_pyramidal(std::int64_t{5}) == std::int64_t{55});
  CHECK(scrub::math::square_pyramidal(std::int64_t{1}) == std::int64_t{1});
  CHECK(scrub::math::square_pyramidal(std::int64_t{100}) == std::int64_t{338350});
  CHECK(scrub::math::square_pyramidal(std::int64_t{0}) == std::int64_t{0});
}
TEST(is_polygonal) {
  CHECK(scrub::math::is_polygonal(std::int64_t{15}, std::int64_t{3}) == true);
  CHECK(scrub::math::is_polygonal(std::int64_t{15}, std::int64_t{6}) == true);
  CHECK(scrub::math::is_polygonal(std::int64_t{15}, std::int64_t{5}) == false);
  CHECK(scrub::math::is_polygonal(std::int64_t{12}, std::int64_t{5}) == true);
  CHECK(scrub::math::is_polygonal(std::int64_t{16}, std::int64_t{4}) == true);
  CHECK(scrub::math::is_polygonal(std::int64_t{0}, std::int64_t{3}) == false);
  CHECK(scrub::math::is_polygonal(std::int64_t{1}, std::int64_t{9}) == true);
}
TEST(is_triangular) {
  CHECK(scrub::math::is_triangular(std::int64_t{28}) == true);
  CHECK(scrub::math::is_triangular(std::int64_t{27}) == false);
  CHECK(scrub::math::is_triangular(std::int64_t{1}) == true);
  CHECK(scrub::math::is_triangular(std::int64_t{0}) == false);
  CHECK(scrub::math::is_triangular(std::int64_t{5050}) == true);
  CHECK(scrub::math::is_triangular(std::int64_t{4611686016981624750}) == true);
  CHECK(scrub::math::is_triangular(std::int64_t{4611686016981624751}) == false);
}
TEST(is_pentagonal) {
  CHECK(scrub::math::is_pentagonal(std::int64_t{22}) == true);
  CHECK(scrub::math::is_pentagonal(std::int64_t{23}) == false);
  CHECK(scrub::math::is_pentagonal(std::int64_t{1}) == true);
  CHECK(scrub::math::is_pentagonal(std::int64_t{145}) == true);
  CHECK(scrub::math::is_pentagonal(std::int64_t{0}) == false);
}
TEST(is_hexagonal) {
  CHECK(scrub::math::is_hexagonal(std::int64_t{28}) == true);
  CHECK(scrub::math::is_hexagonal(std::int64_t{27}) == false);
  CHECK(scrub::math::is_hexagonal(std::int64_t{1}) == true);
  CHECK(scrub::math::is_hexagonal(std::int64_t{15}) == true);
  CHECK(scrub::math::is_hexagonal(std::int64_t{0}) == false);
}
TEST(is_pronic) {
  CHECK(scrub::math::is_pronic(std::int64_t{30}) == true);
  CHECK(scrub::math::is_pronic(std::int64_t{31}) == false);
  CHECK(scrub::math::is_pronic(std::int64_t{0}) == true);
  CHECK(scrub::math::is_pronic(std::int64_t{2}) == true);
  CHECK(scrub::math::is_pronic(std::int64_t{1}) == false);
}
TEST(continued_fraction) {
  CE((scrub::math::continued_fraction(3.141592653589793, std::int64_t{5})), (std::vector<std::int64_t>{std::int64_t{3}, std::int64_t{7}, std::int64_t{15}, std::int64_t{1}, std::int64_t{292}}));
  CE((scrub::math::continued_fraction(0.75, std::int64_t{10})), (std::vector<std::int64_t>{std::int64_t{0}, std::int64_t{1}, std::int64_t{3}}));
  CE((scrub::math::continued_fraction(2.0, std::int64_t{4})), (std::vector<std::int64_t>{std::int64_t{2}}));
  CE((scrub::math::continued_fraction(1.4142135623730951, std::int64_t{6})), (std::vector<std::int64_t>{std::int64_t{1}, std::int64_t{2}, std::int64_t{2}, std::int64_t{2}, std::int64_t{2}, std::int64_t{2}}));
  CE((scrub::math::continued_fraction((-0.5), std::int64_t{4})), (std::vector<std::int64_t>{std::int64_t{-1}, std::int64_t{2}}));
}
TEST(rational_approx) {
  {
    auto t_ = scrub::math::rational_approx(3.141592653589793, std::int64_t{10});
    CHECK(std::get<0>(t_) == std::int64_t{22});
    CHECK(std::get<1>(t_) == std::int64_t{7});
  }
  {
    auto t_ = scrub::math::rational_approx(3.141592653589793, std::int64_t{1000});
    CHECK(std::get<0>(t_) == std::int64_t{355});
    CHECK(std::get<1>(t_) == std::int64_t{113});
  }
  {
    auto t_ = scrub::math::rational_approx(0.75, std::int64_t{100});
    CHECK(std::get<0>(t_) == std::int64_t{3});
    CHECK(std::get<1>(t_) == std::int64_t{4});
  }
  {
    auto t_ = scrub::math::rational_approx(0.333333333, std::int64_t{50});
    CHECK(std::get<0>(t_) == std::int64_t{1});
    CHECK(std::get<1>(t_) == std::int64_t{3});
  }
  {
    auto t_ = scrub::math::rational_approx((-1.5), std::int64_t{10});
    CHECK(std::get<0>(t_) == std::int64_t{-3});
    CHECK(std::get<1>(t_) == std::int64_t{2});
  }
  {
    auto t_ = scrub::math::rational_approx(1.4142135623730951, std::int64_t{100});
    CHECK(std::get<0>(t_) == std::int64_t{140});
    CHECK(std::get<1>(t_) == std::int64_t{99});
  }
}

TEST(identities) {
  using namespace scrub::math;
  // sieve reference
  const int N = 3000;
  std::vector<bool> comp(N + 1, false);
  for (int i = 2; i * i <= N; ++i) if (!comp[i]) for (int j = i * i; j <= N; j += i) comp[j] = true;
  i64 pi_count = 0;
  for (i64 n = 1; n <= N; ++n) {
    bool prime = n >= 2 && !comp[n];
    CHECK(is_prime(n) == prime);
    if (prime) ++pi_count;
    CHECK(prime_pi(n) == pi_count);
    auto d = divisors(n);
    i64 sum = 0;
    for (auto x : d) { CHECK(n % x == 0); sum += x; }
    CHECK(static_cast<i64>(d.size()) == divisor_count(n));
    CHECK(sum == divisor_sum(n));
    CHECK(sum - n == aliquot_sum(n));
    i64 phi_brute = 0;
    for (i64 k = 1; k <= n; ++k) if (gcd(k, n) == 1) ++phi_brute;
    CHECK(phi_brute == euler_phi(n));
    i64 phi_sum = 0;
    for (auto x : d) phi_sum += euler_phi(x);
    CHECK(phi_sum == n);
    i64 mu_sum = 0;
    for (auto x : d) mu_sum += mobius(x);
    CHECK(mu_sum == (n == 1 ? 1 : 0));
    auto f = prime_factors(n);
    i64 prod = 1;
    for (auto p : f) { CHECK(is_prime(p)); prod *= p; }
    CHECK(prod == n || n == 1);
    CHECK(static_cast<i64>(f.size()) == prime_factor_count(n));
    if (n >= 2) { CHECK(f.front() == smallest_prime_factor(n)); CHECK(f.back() == largest_prime_factor(n)); }
    CHECK(isqrt(n) * isqrt(n) <= n && (isqrt(n) + 1) * (isqrt(n) + 1) > n);
    CHECK(carmichael_lambda(n) >= 1 && euler_phi(n) % carmichael_lambda(n) == 0);
    auto [a, b] = sum_of_two_squares(n);
    CHECK((a != int_invalid) == is_sum_of_two_squares(n));
    if (a != int_invalid) CHECK(a * a + b * b == n && a <= b);
  }
  // quadratic residues against brute force for several moduli
  for (i64 m = 1; m <= 64; ++m)
    for (i64 a = -3; a < m + 3; ++a) {
      bool brute = false;
      for (i64 x = 0; x < m; ++x) if (((x * x - a) % m + m) % m == 0) brute = true;
      CHECK(is_quadratic_residue(a, m) == brute);
    }
  // modular inverse / extended gcd on a grid including negatives
  for (i64 a = -30; a <= 30; ++a)
    for (i64 b = -30; b <= 30; ++b) {
      auto [g, x, y] = extended_gcd(a, b);
      CHECK(g == gcd(a, b));
      CHECK(a * x + b * y == g);
    }
  for (i64 m = 2; m <= 60; ++m)
    for (i64 a = 0; a < m; ++a) {
      i64 inv = mod_inverse(a, m);
      if (gcd(a, m) == 1) CHECK((a * inv) % m == 1); else CHECK(inv == int_invalid);
    }
  // primes_up_to against the sieve, nth_prime consistency
  auto ps = primes_up_to(N);
  CHECK(static_cast<i64>(ps.size()) == pi_count);
  for (std::size_t i = 0; i < ps.size(); ++i) CHECK(nth_prime(static_cast<i64>(i) + 1) == ps[i]);
  // from_base / to_base round trip
  for (i64 base = 2; base <= 36; ++base)
    for (i64 n : {0LL, 1LL, 35LL, 36LL, 1234567LL, 9223372036854775807LL, -99999LL})
      CHECK(from_base(to_base(n, base), base) == n);
  for (i64 n = 1; n <= 3999; ++n) CHECK(from_roman(to_roman(n)) == n);
  // Lucy prime counting at larger scale, timing guard
  CHECK(prime_pi(10000000000LL) == 455052511LL);
  CHECK(nth_prime(10000000) == 179424673LL);
}


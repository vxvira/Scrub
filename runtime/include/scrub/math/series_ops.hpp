// Series shaping and list utilities: slicing, ordering, sets, searching, element-wise arithmetic, run-length ops.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include "../core.hpp"

namespace scrub::math {

inline std::int64_t length(std::span<const double> xs) { return static_cast<std::int64_t>(xs.size()); }

inline std::vector<double> head(std::span<const double> xs, std::int64_t n) {
  if (n < 0) return {};
  auto k = std::min<std::size_t>(static_cast<std::size_t>(n), xs.size());
  return std::vector<double>(xs.begin(), xs.begin() + static_cast<std::ptrdiff_t>(k));
}

}  // namespace scrub::math

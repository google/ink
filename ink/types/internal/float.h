// Copyright 2024 Google LLC
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//      http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#ifndef INK_TYPES_INTERNAL_FLOAT_H_
#define INK_TYPES_INTERNAL_FLOAT_H_

#include <cmath>
#include <limits>
#include <type_traits>

#include "absl/log/absl_check.h"

namespace ink_internal {

// Non-overloaded version of IsFinite for template deduction.
inline bool IsFinite(float f) { return std::isfinite(f); }

// Converts `value` to signed integer type `IntT` by truncating toward zero,
// clamping out-of-range values (including infinities) to `IntT`'s representable
// range. CHECK-fails if `value` is NaN.
template <typename IntT>
IntT SaturatingFloatToInt(float value) {
  static_assert(std::is_integral_v<IntT> && std::is_signed_v<IntT>,
                "IntT must be a signed integral type");
  // Checked before the `constexpr` casts below so an oversized `IntT` fails
  // here rather than overflowing `static_cast<float>(min())` during constant
  // evaluation. With C++20 two's complement, `min()` is -2^digits and
  // `max() + 1` is 2^digits. Requiring binary IEEE 754 `float` with
  // `digits < max_exponent` is strictly tighter than checking
  // `float::lowest() <= -2^digits` and `2^digits <= float::max()`: it
  // guarantees both bounds are not only finite, but represented exactly with
  // zero rounding.
  static_assert(std::numeric_limits<float>::is_iec559 &&
                    std::numeric_limits<float>::radix == 2,
                "float must be binary IEEE 754");
  static_assert(std::numeric_limits<IntT>::digits <
                    std::numeric_limits<float>::max_exponent,
                "IntT range bounds must be representable in float");
  ABSL_CHECK(!std::isnan(value));
  // `static_cast<float>(max())` rounds up past `max()` to `max() + 1`
  // (2^digits) when `digits > float::digits` (such as `int32_t` and
  // `int64_t`), whereas `-min()` equals 2^digits directly as an exact power of
  // two.
  constexpr float kMinIntAsExactFloat =
      static_cast<float>(std::numeric_limits<IntT>::min());
  constexpr float kMaxIntPlusOneAsExactFloat = -kMinIntAsExactFloat;

  // `std::clamp` in `float` is insufficient here: clamping to
  // `kMaxIntPlusOneAsExactFloat` would still overflow `static_cast<IntT>`
  // because it equals `max() + 1`, and clamping to
  // `std::nextafter(kMaxIntPlusOneAsExactFloat, 0.0f)` would saturate below
  // `max()` (e.g. 2147483520 instead of `INT32_MAX`, or 9223371487098961920
  // instead of `INT64_MAX`). Returning `IntT`'s bounds directly avoids UB and
  // preserves the exact maximum; any remaining value satisfies
  // `min() < value < max() + 1` and truncates into `IntT`'s range.
  if (value <= kMinIntAsExactFloat) {
    return std::numeric_limits<IntT>::min();
  }
  if (value >= kMaxIntPlusOneAsExactFloat) {
    return std::numeric_limits<IntT>::max();
  }
  return static_cast<IntT>(value);
}

}  // namespace ink_internal

#endif  // INK_TYPES_INTERNAL_FLOAT_H_

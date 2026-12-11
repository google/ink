// Copyright 2026 Google LLC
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

#include "ink/geometry/internal/predicates.h"

#include <cmath>
#include <cstdint>
#include <limits>

#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "ink/geometry/fuzz_domains.h"
#include "ink/geometry/point.h"

namespace ink::geometry_internal {
namespace {

int SignInt64(int64_t value) { return (value > 0) - (value < 0); }

TEST(PredicatesTest, ExactOrientationBasicCases) {
  EXPECT_EQ(ExactOrientation({0, 0}, {10, 20}, {20, 41}), 1);
  EXPECT_EQ(ExactOrientation({0, 0}, {10, 20}, {20, 39}), -1);
  EXPECT_EQ(ExactOrientation({0, 0}, {10, 20}, {20, 40}), 0);
  // Non-origin collinear triple where all six expanded products are nonzero.
  EXPECT_EQ(ExactOrientation({1, 2}, {3, 5}, {5, 8}), 0);
}

TEST(PredicatesTest, ExactOrientationCoincidentPoints) {
  constexpr float kMax = std::numeric_limits<float>::max();
  EXPECT_EQ(ExactOrientation({1, 2}, {1, 2}, {1, 2}), 0);
  EXPECT_EQ(ExactOrientation({kMax, -kMax}, {kMax, -kMax}, {kMax, -kMax}), 0);
  EXPECT_EQ(ExactOrientation({1, 2}, {1, 2}, {5, 9}), 0);
  EXPECT_EQ(ExactOrientation({1, 2}, {5, 9}, {5, 9}), 0);
  EXPECT_EQ(ExactOrientation({1, 2}, {5, 9}, {1, 2}), 0);
}

TEST(PredicatesTest, ExactOrientationNearCollinearAndMixedScales) {
  constexpr float kMax = std::numeric_limits<float>::max();
  constexpr float kTiny = std::numeric_limits<float>::denorm_min();

  // Ordinary-scale near-collinearity: exact cross product is +1e-10f, smaller
  // than 1 ULP of `det_left` (~1,001,000) in double precision.
  EXPECT_EQ(ExactOrientation({1e-10f, 2e-10f}, {1000.0f, 1000.0f},
                             {1001.0f, 1001.0f}),
            1);
  EXPECT_EQ(ExactOrientation({1e-10f, 2e-10f}, {1001.0f, 1001.0f},
                             {1000.0f, 1000.0f}),
            -1);

  // Mixed extreme scales where `b - a` and `c - a` round identically in double.
  EXPECT_EQ(ExactOrientation({kMax, 0.5f}, {1.0f, kMax}, {0.0f, kMax}), 1);
  EXPECT_EQ(ExactOrientation({kMax, 0.5f}, {0.0f, kMax}, {1.0f, kMax}), -1);

  // Full-exponent-range collinearity (all six nonzero terms cancel to 0) and
  // tiny nonzero residual `(kMax - 1) * kTiny` buried under `kMax`.
  EXPECT_EQ(ExactOrientation({kTiny, kTiny}, {1.0f, 1.0f}, {kMax, kMax}), 0);
  EXPECT_EQ(ExactOrientation({kTiny, 2 * kTiny}, {1.0f, 1.0f}, {kMax, kMax}),
            1);
  EXPECT_EQ(ExactOrientation({kTiny, 2 * kTiny}, {kMax, kMax}, {1.0f, 1.0f}),
            -1);

  // Subnormal coordinates where float32 products underflow to 0.
  EXPECT_EQ(ExactOrientation({0.0f, 0.0f}, {kTiny, 0.0f}, {0.0f, kTiny}), 1);
  EXPECT_EQ(ExactOrientation({0.0f, 0.0f}, {0.0f, kTiny}, {kTiny, 0.0f}), -1);
}

TEST(PredicatesTest, ExactOrientationReturnsZeroForNonFiniteInputs) {
  constexpr float kNonFinite[] = {
      std::numeric_limits<float>::quiet_NaN(),
      std::numeric_limits<float>::infinity(),
      -std::numeric_limits<float>::infinity(),
  };
  for (float bad : kNonFinite) {
    EXPECT_EQ(ExactOrientation({bad, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}), 0);
    EXPECT_EQ(ExactOrientation({0.0f, bad}, {1.0f, 0.0f}, {0.0f, 1.0f}), 0);
    EXPECT_EQ(ExactOrientation({0.0f, 0.0f}, {bad, 0.0f}, {0.0f, 1.0f}), 0);
    EXPECT_EQ(ExactOrientation({0.0f, 0.0f}, {1.0f, bad}, {0.0f, 1.0f}), 0);
    EXPECT_EQ(ExactOrientation({0.0f, 0.0f}, {1.0f, 0.0f}, {bad, 1.0f}), 0);
    EXPECT_EQ(ExactOrientation({0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, bad}), 0);
  }
}

void ExactOrientationMatchesInt64OnExactIntegerCoords(int32_t ax, int32_t ay,
                                                      int32_t bx, int32_t by,
                                                      int32_t cx, int32_t cy) {
  int64_t exact =
      (static_cast<int64_t>(bx) - ax) * (static_cast<int64_t>(cy) - ay) -
      (static_cast<int64_t>(by) - ay) * (static_cast<int64_t>(cx) - ax);
  Point a{static_cast<float>(ax), static_cast<float>(ay)};
  Point b{static_cast<float>(bx), static_cast<float>(by)};
  Point c{static_cast<float>(cx), static_cast<float>(cy)};
  EXPECT_EQ(ExactOrientation(a, b, c), SignInt64(exact));
}
FUZZ_TEST(PredicatesTest, ExactOrientationMatchesInt64OnExactIntegerCoords)
    .WithDomains(fuzztest::InRange<int32_t>(-(1 << 24), 1 << 24),
                 fuzztest::InRange<int32_t>(-(1 << 24), 1 << 24),
                 fuzztest::InRange<int32_t>(-(1 << 24), 1 << 24),
                 fuzztest::InRange<int32_t>(-(1 << 24), 1 << 24),
                 fuzztest::InRange<int32_t>(-(1 << 24), 1 << 24),
                 fuzztest::InRange<int32_t>(-(1 << 24), 1 << 24));

void ExactOrientationMatchesInt64OnNearCollinearIntegers(int32_t ax, int32_t ay,
                                                         int32_t dx, int32_t dy,
                                                         int32_t k,
                                                         int32_t eps_x,
                                                         int32_t eps_y) {
  int64_t bx = static_cast<int64_t>(ax) + dx;
  int64_t by = static_cast<int64_t>(ay) + dy;
  int64_t cx = static_cast<int64_t>(ax) + static_cast<int64_t>(k) * dx + eps_x;
  int64_t cy = static_cast<int64_t>(ay) + static_cast<int64_t>(k) * dy + eps_y;
  int64_t exact = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
  Point a{static_cast<float>(ax), static_cast<float>(ay)};
  Point b{static_cast<float>(bx), static_cast<float>(by)};
  Point c{static_cast<float>(cx), static_cast<float>(cy)};
  EXPECT_EQ(ExactOrientation(a, b, c), SignInt64(exact));
}
FUZZ_TEST(PredicatesTest, ExactOrientationMatchesInt64OnNearCollinearIntegers)
    .WithDomains(fuzztest::InRange<int32_t>(-(1 << 22), 1 << 22),
                 fuzztest::InRange<int32_t>(-(1 << 22), 1 << 22),
                 fuzztest::InRange<int32_t>(-(1 << 11), 1 << 11),
                 fuzztest::InRange<int32_t>(-(1 << 11), 1 << 11),
                 fuzztest::InRange<int32_t>(-(1 << 10), 1 << 10),
                 fuzztest::InRange<int32_t>(-2, 2),
                 fuzztest::InRange<int32_t>(-2, 2));

void ExactOrientationSatisfiesSymmetriesOnFinitePoints(Point a, Point b,
                                                       Point c) {
  int orient = ExactOrientation(a, b, c);
  EXPECT_GE(orient, -1);
  EXPECT_LE(orient, 1);
  EXPECT_EQ(ExactOrientation(b, c, a), orient);
  EXPECT_EQ(ExactOrientation(c, a, b), orient);
  EXPECT_EQ(ExactOrientation(a, c, b), -orient);
}
FUZZ_TEST(PredicatesTest, ExactOrientationSatisfiesSymmetriesOnFinitePoints)
    .WithDomains(FinitePoint(), FinitePoint(), FinitePoint());

void ExactOrientationHandlesArbitraryPoints(Point a, Point b, Point c) {
  int orient = ExactOrientation(a, b, c);
  if (!std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(b.x) ||
      !std::isfinite(b.y) || !std::isfinite(c.x) || !std::isfinite(c.y)) {
    EXPECT_EQ(orient, 0);
  } else {
    EXPECT_GE(orient, -1);
    EXPECT_LE(orient, 1);
  }
}
FUZZ_TEST(PredicatesTest, ExactOrientationHandlesArbitraryPoints)
    .WithDomains(ArbitraryPoint(), ArbitraryPoint(), ArbitraryPoint());

}  // namespace
}  // namespace ink::geometry_internal

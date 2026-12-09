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

#include "ink/geometry/internal/convex_hull_helper.h"

#include <cstdint>
#include <limits>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "ink/geometry/fuzz_domains.h"
#include "ink/geometry/internal/point_tessellation_helper.h"
#include "ink/geometry/point.h"

namespace ink::geometry_internal {
namespace {

using ::ink::geometry_internal::convex_hull_internal::ExactOrientation;
using ::ink::geometry_internal::convex_hull_internal::ExactOrientationFallback;
using ::testing::IsEmpty;
using ::testing::IsNan;
using ::testing::UnorderedElementsAre;

int Sign(double value) { return (value > 0.0) - (value < 0.0); }

int SignInt64(int64_t value) { return (value > 0) - (value < 0); }

TEST(ConvexHullHelperTest, ExactOrientationMatchesIntegerDeterminant) {
  // Collinear and +/- 1-ULP perturbations near large exact integers.
  EXPECT_EQ(Sign(ExactOrientation(0, 0, 10, 20, 20, 40)), 0);
  EXPECT_EQ(Sign(ExactOrientation(0, 0, 10, 20, 20, 41)), 1);
  EXPECT_EQ(Sign(ExactOrientation(0, 0, 10, 20, 20, 39)), -1);

  // Near-collinear large integer coordinates where float32 determinant loses
  // precision (values up to 2^23 are exact in float32).
  constexpr float kBig = 8388608.0f;  // 2^23
  EXPECT_EQ(
      Sign(ExactOrientation(0, 0, kBig, kBig - 1.0f, kBig - 1.0f, kBig - 2.0f)),
      -1);
  EXPECT_EQ(Sign(ExactOrientationFallback(0, 0, kBig, kBig - 1.0f, kBig - 1.0f,
                                          kBig - 2.0f)),
            -1);
}

TEST(ConvexHullHelperTest, ExactOrientationHandlesMixedExtremeAndTinyScales) {
  constexpr float kMax = std::numeric_limits<float>::max();
  // `b - a` and `c - a` round identically in double when `a` is at `kMax` and
  // `b`, `c` differ by 1.0f, so this exercises the exact expansion fallback.
  EXPECT_GT(ExactOrientation(kMax, 0.5f, 1.0f, kMax, 0.0f, kMax), 0.0);
  EXPECT_LT(ExactOrientation(kMax, 0.5f, 0.0f, kMax, 1.0f, kMax), 0.0);

  // Tiny subnormal / small coordinates where float32 products underflow to 0.
  constexpr float kTiny = std::numeric_limits<float>::denorm_min();
  EXPECT_GT(ExactOrientation(0.0f, 0.0f, kTiny, 0.0f, 0.0f, kTiny), 0.0);
  EXPECT_LT(ExactOrientation(0.0f, 0.0f, 0.0f, kTiny, kTiny, 0.0f), 0.0);
}

TEST(ConvexHullHelperTest, ExactOrientationReturnsNanForNonFiniteInputs) {
  constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
  constexpr float kInf = std::numeric_limits<float>::infinity();
  EXPECT_THAT(ExactOrientation(kNaN, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f), IsNan());
  EXPECT_THAT(ExactOrientation(0.0f, 0.0f, kInf, 0.0f, 0.0f, 1.0f), IsNan());
  EXPECT_THAT(ExactOrientation(0.0f, 0.0f, 1.0f, 0.0f, 0.0f, -kInf), IsNan());
  EXPECT_THAT(ExactOrientationFallback(0.0, 0.0, kInf, 0.0, 0.0, 1.0), IsNan());
}

TEST(ConvexHullHelperTest, PruneUsingAkiToussaintHandlesEmptyAndExtrema) {
  EXPECT_THAT(PruneUsingAkiToussaint<PointTessellationHelper>({}), IsEmpty());

  // Place non-extreme interior point first so all four extrema update in the
  // scan (including `y < min_y`), and verify all four extrema survive pruning
  // while strictly interior points are removed.
  std::vector<Point> points = {
      {0, 0}, {1, 1}, {-1, -1}, {0, 10}, {0, -10}, {10, 0}, {-10, 0},
  };
  EXPECT_THAT(PruneUsingAkiToussaint<PointTessellationHelper>(points),
              UnorderedElementsAre(Point{0, 10}, Point{0, -10}, Point{10, 0},
                                   Point{-10, 0}));
}

void ExactOrientationMatchesInt64OnExactIntegerCoords(int32_t ax, int32_t ay,
                                                      int32_t bx, int32_t by,
                                                      int32_t cx, int32_t cy) {
  int64_t exact =
      (static_cast<int64_t>(bx) - ax) * (static_cast<int64_t>(cy) - ay) -
      (static_cast<int64_t>(by) - ay) * (static_cast<int64_t>(cx) - ax);
  EXPECT_EQ(
      Sign(ExactOrientation(static_cast<float>(ax), static_cast<float>(ay),
                            static_cast<float>(bx), static_cast<float>(by),
                            static_cast<float>(cx), static_cast<float>(cy))),
      SignInt64(exact));
  EXPECT_EQ(Sign(ExactOrientationFallback(ax, ay, bx, by, cx, cy)),
            SignInt64(exact));
}
FUZZ_TEST(ConvexHullHelperTest,
          ExactOrientationMatchesInt64OnExactIntegerCoords)
    .WithDomains(fuzztest::InRange<int32_t>(-(1 << 23), 1 << 23),
                 fuzztest::InRange<int32_t>(-(1 << 23), 1 << 23),
                 fuzztest::InRange<int32_t>(-(1 << 23), 1 << 23),
                 fuzztest::InRange<int32_t>(-(1 << 23), 1 << 23),
                 fuzztest::InRange<int32_t>(-(1 << 23), 1 << 23),
                 fuzztest::InRange<int32_t>(-(1 << 23), 1 << 23));

void ExactOrientationMatchesFallbackOnFinitePoints(Point a, Point b, Point c) {
  double fast_or_exact = ExactOrientation(a.x, a.y, b.x, b.y, c.x, c.y);
  double fallback = ExactOrientationFallback(a.x, a.y, b.x, b.y, c.x, c.y);
  EXPECT_EQ(Sign(fast_or_exact), Sign(fallback));
}
FUZZ_TEST(ConvexHullHelperTest, ExactOrientationMatchesFallbackOnFinitePoints)
    .WithDomains(FinitePoint(), FinitePoint(), FinitePoint());

}  // namespace
}  // namespace ink::geometry_internal

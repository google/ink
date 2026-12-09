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

#include "ink/geometry/convex_hull.h"

#include <cstddef>
#include <limits>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "ink/geometry/fuzz_domains.h"
#include "ink/geometry/internal/convex_hull_helper.h"
#include "ink/geometry/point.h"

namespace ink {
namespace {

using ::ink::geometry_internal::convex_hull_internal::ExactOrientation;
using ::testing::ElementsAreArray;
using ::testing::IsEmpty;

double ExactCrossProduct(Point o, Point a, Point b) {
  return ExactOrientation(o.x, o.y, a.x, a.y, b.x, b.y);
}

TEST(ConvexHullTest, ReturnsEmptyForEmptyPoints) {
  EXPECT_THAT(ConvexHull({}), IsEmpty());
}

TEST(ConvexHullTest, ReturnsTriviallyForSinglePoint) {
  EXPECT_THAT(ConvexHull({{-3, 5}}), ElementsAreArray({Point{-3, 5}}));
  EXPECT_THAT(ConvexHull({{2, -1}}), ElementsAreArray({Point{2, -1}}));
}

TEST(ConvexHullTest, ReturnsForTwoSeparatePoints) {
  EXPECT_THAT(ConvexHull({{2, -3}, {-5, -6}}),
              ElementsAreArray({Point{-5, -6}, Point{2, -3}}));
  EXPECT_THAT(ConvexHull({{-4, -6}, {4, -4}}),
              ElementsAreArray({Point{-4, -6}, Point{4, -4}}));
}

TEST(ConvexHullTest, ReturnsSinglePointForCoincidentPoints) {
  EXPECT_THAT(ConvexHull({{0, 1}, {0, 1}}), ElementsAreArray({Point{0, 1}}));
}

TEST(ConvexHullTest, ReturnsForThreePoints) {
  EXPECT_THAT(ConvexHull({{3, 4}, {4, -1}, {-2, 1}}),
              ElementsAreArray({Point{4, -1}, Point{3, 4}, Point{-2, 1}}));
  EXPECT_THAT(ConvexHull({{-3, 2}, {-1, 5}, {-3, -1}}),
              ElementsAreArray({Point{-3, -1}, Point{-1, 5}, Point{-3, 2}}));
}

TEST(ConvexHullTest, ReturnsTerminalPointsForCollinearPoints) {
  EXPECT_THAT(ConvexHull({{5, 2}, {3, -3}, {1, -8}}),
              ElementsAreArray({Point{1, -8}, Point{5, 2}}));
  EXPECT_THAT(ConvexHull({{-1, 1}, {5, 1}, {-2, 1}}),
              ElementsAreArray({Point{-2, 1}, Point{5, 1}}));
  EXPECT_THAT(ConvexHull({{3, 2}, {3, 5}, {3, 5}}),
              ElementsAreArray({Point{3, 2}, Point{3, 5}}));
  EXPECT_THAT(ConvexHull({{3, 2}, {3, 10}, {3, 5}}),
              ElementsAreArray({Point{3, 2}, Point{3, 10}}));
  EXPECT_THAT(ConvexHull({{3, 10}, {3, 5}, {3, 2}}),
              ElementsAreArray({Point{3, 2}, Point{3, 10}}));
}

TEST(ConvexHullTest, IgnoresInteriorPoints) {
  EXPECT_THAT(
      ConvexHull({{4, 3},
                  {2, 1},
                  {0, 4},
                  {-1, 2},
                  {-2, 0},
                  {-2, -1},
                  {1, 0},
                  {-3, 1},
                  {5, 4},
                  {2, -2},
                  {3, 5},
                  {5, 3}}),
      ElementsAreArray({Point{2, -2}, Point{5, 3}, Point{5, 4}, Point{3, 5},
                        Point{0, 4}, Point{-3, 1}, Point{-2, -1}}));
}

TEST(ConvexHullTest, PreservesAllPointsOnConvexHull) {
  EXPECT_THAT(
      ConvexHull({{1, 0}, {-2, -2}, {-3, -1}, {0, -2}, {-1, 1}, {-3, 0}}),
      ElementsAreArray({Point{-2, -2}, Point{0, -2}, Point{1, 0}, Point{-1, 1},
                        Point{-3, 0}, Point{-3, -1}}));
}

TEST(ConvexHullTest, PreservesExtremePointsWhenPruningLargePointSets) {
  // Exceed the 500-point Akl-Toussaint pruning threshold so pruning runs.
  std::vector<Point> points = {
      {0, 10},
      {10, 0},
      {0, -10},
      {-10, 0},
  };
  points.reserve(510);
  for (int i = 0; i < 500; ++i) {
    points.push_back(
        {static_cast<float>(i % 5 - 2), static_cast<float>((i / 5) % 5 - 2)});
  }
  EXPECT_THAT(ConvexHull(points),
              ElementsAreArray(
                  {Point{0, -10}, Point{10, 0}, Point{0, 10}, Point{-10, 0}}));

  // Coincident extrema (min_x == min_y at (0, 0)) should also preserve the full
  // triangular hull when pruning runs.
  std::vector<Point> triangle_points = {
      {0, 0},
      {10, 0},
      {0, 10},
  };
  triangle_points.reserve(510);
  for (int i = 0; i < 500; ++i) {
    triangle_points.push_back(
        {static_cast<float>(1 + i % 3), static_cast<float>(1 + (i / 3) % 3)});
  }
  EXPECT_THAT(ConvexHull(triangle_points),
              ElementsAreArray({Point{0, 0}, Point{10, 0}, Point{0, 10}}));
}

TEST(ConvexHullTest, HandlesLargeMagnitudeFinitePointsWithoutOverflow) {
  // Includes finite points whose float32 cross products overflow to inf - inf =
  // NaN, plus enough points to trigger introsort partitioning in std::sort.
  std::vector<Point> points = {
      {0.0f, 0.0f},     {1e20f, 1e20f},  {2e20f, 1e20f}, {1.5f, 1.0f},
      {-1e38f, -1e38f}, {1e38f, -1e38f}, {1e38f, 1e38f}, {-1e38f, 1e38f},
  };
  for (int i = 0; i < 32; ++i) {
    points.push_back({1e20f * static_cast<float>(i + 1), 1e20f});
    points.push_back({1.5f + static_cast<float>(i), 1.0f});
  }
  EXPECT_THAT(ConvexHull(points),
              ElementsAreArray({Point{-1e38f, -1e38f}, Point{1e38f, -1e38f},
                                Point{1e38f, 1e38f}, Point{-1e38f, 1e38f}}));
}

TEST(ConvexHullTest, HandlesTinyScalePointsWithoutUnderflow) {
  EXPECT_THAT(ConvexHull({{0.0f, 0.0f}, {1e-25f, 0.0f}, {0.0f, 1e-25f}}),
              ElementsAreArray({Point{0.0f, 0.0f}, Point{1e-25f, 0.0f},
                                Point{0.0f, 1e-25f}}));
}

TEST(ConvexHullTest, DoesNotCrashOnNonFinitePoints) {
  constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
  constexpr float kInf = std::numeric_limits<float>::infinity();
  std::vector<Point> points;
  for (int i = 0; i < 16; ++i) {
    points.push_back({static_cast<float>(i), static_cast<float>(i % 3)});
    points.push_back({kNaN, static_cast<float>(i)});
    points.push_back({static_cast<float>(i), kNaN});
  }
  points.push_back({kInf, -kInf});
  points.push_back({-kInf, kInf});
  EXPECT_LE(ConvexHull(points).size(), points.size());
}

TEST(ConvexHullTest, HandlesMixedExtremeAndUnitScalePoints) {
  constexpr float kMax = std::numeric_limits<float>::max();
  std::vector<Point> points = {
      {kMax, 0.436873f}, {kMax, 0.5f}, {0.890782f, -1.0f},
      {1.0f, kMax},      {0.0f, kMax}, {-0.0f, -1.0f},
  };
  EXPECT_THAT(ConvexHull(points),
              ElementsAreArray({Point{0.0f, -1.0f}, Point{0.890782f, -1.0f},
                                Point{kMax, 0.436873f}, Point{kMax, 0.5f},
                                Point{1.0f, kMax}, Point{0.0f, kMax}}));
}

void ConvexHullIsValidForFinitePoints(const std::vector<Point>& points) {
  std::vector<Point> hull = ConvexHull(points);
  if (points.empty()) {
    EXPECT_THAT(hull, IsEmpty());
    return;
  }

  ASSERT_FALSE(hull.empty());
  EXPECT_LE(hull.size(), points.size());

  Point expected_start = points.front();
  for (Point p : points) {
    if (p.y < expected_start.y ||
        (p.y == expected_start.y && p.x < expected_start.x)) {
      expected_start = p;
    }
  }
  EXPECT_EQ(hull.front(), expected_start);

  if (hull.size() >= 3) {
    for (size_t i = 0; i < hull.size(); ++i) {
      Point a = hull[i];
      Point b = hull[(i + 1) % hull.size()];
      Point c = hull[(i + 2) % hull.size()];
      EXPECT_GT(ExactCrossProduct(a, b, c), 0.0);
    }
    for (size_t i = 0; i < hull.size(); ++i) {
      Point a = hull[i];
      Point b = hull[(i + 1) % hull.size()];
      for (Point p : points) {
        EXPECT_GE(ExactCrossProduct(a, b, p), 0.0);
      }
    }
  } else if (hull.size() == 2) {
    EXPECT_NE(hull[0], hull[1]);
    for (Point p : points) {
      EXPECT_EQ(ExactCrossProduct(hull[0], hull[1], p), 0.0);
    }
  } else {
    for (Point p : points) {
      EXPECT_EQ(p, hull[0]);
    }
  }
}
FUZZ_TEST(ConvexHullTest, ConvexHullIsValidForFinitePoints)
    .WithDomains(fuzztest::VectorOf(FinitePoint()));

void ConvexHullDoesNotCrashOnArbitraryPoints(const std::vector<Point>& points) {
  std::vector<Point> hull = ConvexHull(points);
  EXPECT_LE(hull.size(), points.size());
}
FUZZ_TEST(ConvexHullTest, ConvexHullDoesNotCrashOnArbitraryPoints)
    .WithDomains(fuzztest::VectorOf(ArbitraryPoint()));

}  // namespace
}  // namespace ink

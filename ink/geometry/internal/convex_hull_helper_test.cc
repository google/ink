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

#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "ink/geometry/internal/point_tessellation_helper.h"
#include "ink/geometry/point.h"

namespace ink::geometry_internal {
namespace {

using ::testing::IsEmpty;
using ::testing::UnorderedElementsAre;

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

}  // namespace
}  // namespace ink::geometry_internal

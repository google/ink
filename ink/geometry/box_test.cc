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

#include "ink/geometry/box.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/strings/str_cat.h"
#include "ink/geometry/fuzz_domains.h"
#include "ink/geometry/point.h"
#include "ink/geometry/segment.h"
#include "ink/geometry/type_matchers.h"
#include "ink/geometry/vec.h"

namespace ink {
namespace {

using ::testing::NanSensitiveFloatEq;

TEST(BoxTest, Stringify) {
  EXPECT_EQ(absl::StrCat(Box()), "Box[0 by 0 from (0, 0) to (0, 0)]");
  EXPECT_EQ(absl::StrCat(Box::FromTwoPoints({-1, 2}, {3, 4})),
            "Box[4 by 2 from (-1, 2) to (3, 4)]");
  EXPECT_EQ(absl::StrCat(Box::FromCenterAndDimensions({5.5, -7.5}, 8, 6)),
            "Box[8 by 6 from (1.5, -10.5) to (9.5, -4.5)]");
  EXPECT_EQ(absl::StrCat(Box::FromTwoPoints(
                {-std::numeric_limits<float>::infinity(), 0},
                {0, std::numeric_limits<float>::infinity()})),
            "Box[inf by inf from (-inf, 0) to (0, inf)]");
}

TEST(BoxTest, Equality) {
  constexpr float kInf = std::numeric_limits<float>::infinity();
  EXPECT_EQ(Box(), Box::FromTwoPoints({0, 0}, {0, 0}));
  EXPECT_EQ(Box::FromTwoPoints({-0.f, -0.f}, {0.f, 0.f}), Box());
  EXPECT_EQ(Box::FromTwoPoints({1, 2}, {3, 4}),
            Box::FromTwoPoints({3, 4}, {1, 2}));
  EXPECT_EQ(Box::FromTwoPoints({-kInf, -1}, {2, kInf}),
            Box::FromTwoPoints({-kInf, -1}, {2, kInf}));
  EXPECT_NE(Box::FromTwoPoints({1, 2}, {3, 4}),
            Box::FromTwoPoints({0, 2}, {3, 4}));
  EXPECT_NE(Box::FromTwoPoints({1, 2}, {3, 4}),
            Box::FromTwoPoints({1, 0}, {3, 4}));
  EXPECT_NE(Box::FromTwoPoints({1, 2}, {3, 4}),
            Box::FromTwoPoints({1, 2}, {5, 4}));
  EXPECT_NE(Box::FromTwoPoints({1, 2}, {3, 4}),
            Box::FromTwoPoints({1, 2}, {3, 5}));
}

TEST(BoxTest, DefaultConstructor) {
  Box default_box;
  EXPECT_FLOAT_EQ(default_box.XMin(), 0);
  EXPECT_FLOAT_EQ(default_box.YMin(), 0);
  EXPECT_FLOAT_EQ(default_box.XMax(), 0);
  EXPECT_FLOAT_EQ(default_box.YMax(), 0);
}

TEST(BoxTest, FromTwoPoints) {
  // Input Points are the bottom left corner and the top right corner.
  Box test_box_1 = Box::FromTwoPoints({1, 3}, {4, 6});
  EXPECT_FLOAT_EQ(test_box_1.XMin(), 1);
  EXPECT_FLOAT_EQ(test_box_1.YMin(), 3);
  EXPECT_FLOAT_EQ(test_box_1.XMax(), 4);
  EXPECT_FLOAT_EQ(test_box_1.YMax(), 6);

  // Input Points are the top left corner and the bottom right corner.
  Box test_box_2 = Box::FromTwoPoints({-23, 47}, {10, -1});
  EXPECT_FLOAT_EQ(test_box_2.XMin(), -23);
  EXPECT_FLOAT_EQ(test_box_2.YMin(), -1);
  EXPECT_FLOAT_EQ(test_box_2.XMax(), 10);
  EXPECT_FLOAT_EQ(test_box_2.YMax(), 47);

  // Input Points are the same.
  Box test_box_3 = Box::FromTwoPoints({4.7, 8}, {4.7, 8});
  EXPECT_FLOAT_EQ(test_box_3.XMin(), 4.7);
  EXPECT_FLOAT_EQ(test_box_3.YMin(), 8);
  EXPECT_FLOAT_EQ(test_box_3.XMax(), 4.7);
  EXPECT_FLOAT_EQ(test_box_3.YMax(), 8);
}

TEST(BoxTest, FromCenterAndDimensions) {
  Box test_box_1 = Box::FromCenterAndDimensions({1, 2.5}, 4, 8);
  EXPECT_FLOAT_EQ(test_box_1.XMin(), -1);
  EXPECT_FLOAT_EQ(test_box_1.XMax(), 3);
  EXPECT_FLOAT_EQ(test_box_1.YMin(), -1.5);
  EXPECT_FLOAT_EQ(test_box_1.YMax(), 6.5);

  // Dimensions are a float and 0
  Box test_box_2 = Box::FromCenterAndDimensions({-3.3, 8}, 0, 4.24);
  EXPECT_FLOAT_EQ(test_box_2.XMin(), -3.3);
  EXPECT_FLOAT_EQ(test_box_2.XMax(), -3.3);
  EXPECT_FLOAT_EQ(test_box_2.YMin(), 5.88);
  EXPECT_FLOAT_EQ(test_box_2.YMax(), 10.12);
}

TEST(BoxDeathTest, FromCenterAndDimensions) {
  EXPECT_DEATH_IF_SUPPORTED(
      (Box::FromCenterAndDimensions({3, 3}, -4, 4)),
      "Cannot construct a rectangle with negative width or height");
  EXPECT_DEATH_IF_SUPPORTED(
      (Box::FromCenterAndDimensions({-3, -3}, 4, -.0004)),
      "Cannot construct a rectangle with negative width or height");
  EXPECT_DEATH_IF_SUPPORTED(
      (Box::FromCenterAndDimensions({0, 0}, -0, -4)),
      "Cannot construct a rectangle with negative width or height");
}

TEST(BoxTest, Getters) {
  EXPECT_FLOAT_EQ(Box::FromTwoPoints({1, -2.8}, {.35, 588}).XMin(), .35);
  EXPECT_FLOAT_EQ(Box::FromTwoPoints({1, -2.8}, {.35, 588}).YMin(), -2.8);
  EXPECT_FLOAT_EQ(Box::FromTwoPoints({1, -2.8}, {.35, 588}).XMax(), 1);
  EXPECT_FLOAT_EQ(Box::FromTwoPoints({1, -2.8}, {.35, 588}).YMax(), 588);
}

TEST(BoxTest, EqMatcher) {
  EXPECT_THAT((Box::FromTwoPoints({1, -2.8}, {.35, 588})),
              BoxEq(.35, -2.8, 1, 588));
  EXPECT_THAT((Box::FromTwoPoints({4.7, 8}, {4.7, 8})), BoxEq(4.7, 8, 4.7, 8));

  // BoxEq delegates to FloatEq, which uses a tolerance of 4 ULP.
  constexpr float kEps = std::numeric_limits<float>::epsilon();

  EXPECT_THAT((Box::FromTwoPoints({1, 1}, {1, 1})),
              BoxEq(1 + 4 * kEps, 1 - 2 * kEps, 1 - kEps, 1 + kEps));
}

TEST(BoxTest, NearMatcher) {
  EXPECT_THAT((Box::FromTwoPoints({1, -2.8}, {.35, 588})),
              BoxNear(.35, -2.8, 1, 588, .5));
  EXPECT_THAT((Box::FromTwoPoints({1, -2.8}, {.35, 588})),
              BoxNear(.85, -2.3, .5, 587.5, .5));
}

TEST(BoxTest, EqMatcherBoxExpected) {
  EXPECT_THAT((Box::FromTwoPoints({1, -2.8}, {.4, 2.8})),
              BoxEq(Box::FromCenterAndDimensions({.7, 0}, 0.6, 5.6)));
  EXPECT_THAT((Box::FromTwoPoints({4.7, 8}, {4.7, 8})),
              BoxEq(Box::FromCenterAndDimensions({4.7, 8}, 0, 0)));
}

TEST(BoxTest, NearMatcherBoxExpected) {
  EXPECT_THAT(
      (Box::FromTwoPoints({1, -2.8}, {.35, 588})),
      BoxNear(Box::FromCenterAndDimensions({0.525, 292.6}, .65, 590.8), .5));
  EXPECT_THAT(
      (Box::FromTwoPoints({1, -2.8}, {.35, 588})),
      BoxNear(Box::FromCenterAndDimensions({0.675, 292.4}, .65, 590.8), .5));
}

TEST(BoxTest, Center) {
  EXPECT_THAT(Box::FromTwoPoints({1, -2.8}, {8, 10}).Center(),
              PointEq({4.5, 3.6}));
  EXPECT_THAT(Box::FromTwoPoints({-8.9992, 0}, {8.9992, 0}).Center(),
              PointEq({0, 0}));
  EXPECT_THAT(Box::FromCenterAndDimensions({1.45, -900}, 20, 5.896).Center(),
              PointEq({1.45, -900}));

  constexpr float inf = std::numeric_limits<float>::infinity();
  EXPECT_THAT(Box::FromTwoPoints({0, 0}, {inf, inf}).Center(),
              PointEq({inf, inf}));
  EXPECT_THAT(Box::FromTwoPoints({-inf, -inf}, {0, 0}).Center(),
              PointEq({-inf, -inf}));
  EXPECT_THAT(Box::FromTwoPoints({-inf, -inf}, {inf, inf}).Center(),
              PointEq({0, 0}));
}

TEST(BoxTest, SetCenter) {
  Box test_box_1 = Box::FromCenterAndDimensions({1, 2}, 20, 8);
  test_box_1.SetCenter({5, 35.89});
  EXPECT_THAT(test_box_1.Center(), PointEq({5, 35.89}));
  EXPECT_FLOAT_EQ(test_box_1.Width(), 20);
  EXPECT_FLOAT_EQ(test_box_1.Height(), 8);

  Box test_box_2 = Box::FromCenterAndDimensions({0, -8.5}, 0, 2.5);
  test_box_2.SetCenter({-3.5, 77});
  EXPECT_THAT(test_box_2.Center(), PointEq({-3.5, 77}));
  EXPECT_FLOAT_EQ(test_box_2.Width(), 0);
  EXPECT_FLOAT_EQ(test_box_2.Height(), 2.5);
}

TEST(BoxTest, Width) {
  EXPECT_FLOAT_EQ(Box::FromTwoPoints({1, -2.8}, {.35, 588}).Width(), .65);
  EXPECT_FLOAT_EQ(Box::FromTwoPoints({0, 10}, {-8.9, 20.2}).Width(), 8.9);
  EXPECT_FLOAT_EQ(Box::FromCenterAndDimensions({0, -8.5}, 0, 2.5).Width(), 0);
  EXPECT_FLOAT_EQ(Box::FromCenterAndDimensions({0, -8.5}, 1, 2.5).Width(), 1);
  EXPECT_FLOAT_EQ(Box::FromCenterAndDimensions({0, -8.5}, 3.89, 2.5).Width(),
                  3.89);
}

TEST(BoxTest, SetWidth) {
  Box test_box_1 = Box::FromCenterAndDimensions({1, 2}, 20, 8);
  test_box_1.SetWidth(35.89);
  EXPECT_FLOAT_EQ(test_box_1.Width(), 35.89);
  EXPECT_THAT(test_box_1.Center(), PointEq({1, 2}));

  Box test_box_2 = Box::FromCenterAndDimensions({0, -8.5}, 0, 2.5);
  test_box_2.SetWidth(.25);
  EXPECT_FLOAT_EQ(test_box_2.Width(), .25);
  EXPECT_THAT(test_box_2.Center(), PointEq({0, -8.5}));

  Box test_box_3 = Box::FromCenterAndDimensions({30, -8.5}, 99, 2.5);
  test_box_3.SetWidth(0);
  EXPECT_FLOAT_EQ(test_box_3.Width(), 0);
  EXPECT_THAT(test_box_3.Center(), PointEq({30, -8.5}));
}

TEST(BoxDeathTest, SetWidth) {
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromCenterAndDimensions({1, 2}, 20, 8).SetWidth(-.001),
      "Cannot set a width less than 0");
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromCenterAndDimensions({1, 2}, 20, 8).SetWidth(-1685),
      "Cannot set a width less than 0");
}

TEST(BoxTest, Height) {
  EXPECT_FLOAT_EQ(Box::FromTwoPoints({1, -2.8}, {.35, 588}).Height(), 590.8);
  EXPECT_FLOAT_EQ(Box::FromTwoPoints({0, 10}, {-8.9, 20.2}).Height(), 10.2);
  EXPECT_FLOAT_EQ(Box::FromCenterAndDimensions({0, -8.5}, 2.5, 0).Height(), 0);
  EXPECT_FLOAT_EQ(Box::FromCenterAndDimensions({0, -8.5}, 2.5, 1).Height(), 1);
  EXPECT_FLOAT_EQ(Box::FromCenterAndDimensions({0, -8.5}, 2.5, 3.89).Height(),
                  3.89);
}

TEST(BoxTest, SetHeight) {
  Box test_box_1 = Box::FromCenterAndDimensions({1, 2}, 20, 8);
  test_box_1.SetHeight(35.89);
  EXPECT_FLOAT_EQ(test_box_1.Height(), 35.89);
  EXPECT_THAT(test_box_1.Center(), PointEq({1, 2}));

  Box test_box_2 = Box::FromCenterAndDimensions({0, -8.5}, 0, 2.5);
  test_box_2.SetHeight(.25);
  EXPECT_FLOAT_EQ(test_box_2.Height(), .25);
  EXPECT_THAT(test_box_2.Center(), PointEq({0, -8.5}));

  Box test_box_3 = Box::FromCenterAndDimensions({30, -8.5}, 99, 2.5);
  test_box_3.SetHeight(0);
  EXPECT_FLOAT_EQ(test_box_3.Height(), 0);
  EXPECT_THAT(test_box_3.Center(), PointEq({30, -8.5}));
}

TEST(BoxDeathTest, SetHeight) {
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromCenterAndDimensions({1, 2}, 20, 8).SetHeight(-.001),
      "Cannot set a height less than 0");
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromCenterAndDimensions({1, 2}, 20, 8).SetHeight(-1685),
      "Cannot set a height less than 0");
}

TEST(BoxTest, AspectRatio) {
  EXPECT_FLOAT_EQ(
      Box::FromCenterAndDimensions({100, -8.55}, 2.5, 1).AspectRatio(), 2.5);
  EXPECT_FLOAT_EQ(
      Box::FromCenterAndDimensions({100, -8.55}, 80, 20).AspectRatio(), 4);
  EXPECT_FLOAT_EQ(
      Box::FromCenterAndDimensions({100, -8.55}, 0, 850).AspectRatio(), 0);
}

TEST(BoxDeathTest, AspectRatio) {
  EXPECT_DEATH_IF_SUPPORTED(
      (Box::FromCenterAndDimensions({3, 3}, 4, 0).AspectRatio()),
      "Cannot determine the Aspect Ratio when the height is 0");
}

TEST(BoxTest, Area) {
  EXPECT_FLOAT_EQ(Box::FromCenterAndDimensions({100, -8.55}, 2.5, 1).Area(),
                  2.5);
  EXPECT_FLOAT_EQ(Box::FromCenterAndDimensions({100, -8.55}, 80, 20).Area(),
                  1600);
  EXPECT_FLOAT_EQ(Box::FromCenterAndDimensions({100, -8.55}, 0, 850).Area(), 0);
  EXPECT_FLOAT_EQ(Box::FromCenterAndDimensions({100, -8.55}, 4000, 0).Area(),
                  0);
  EXPECT_FLOAT_EQ(Box::FromCenterAndDimensions({100, -8.55}, 0, 0).Area(), 0);
}

TEST(BoxTest, Corners) {
  std::array<Point, 4> test_corners_1 =
      Box::FromCenterAndDimensions({5, 5}, 2, 15).Corners();

  EXPECT_THAT(test_corners_1[0], PointEq({4, -2.5}));
  EXPECT_THAT(test_corners_1[1], PointEq({6, -2.5}));
  EXPECT_THAT(test_corners_1[2], PointEq({6, 12.5}));
  EXPECT_THAT(test_corners_1[3], PointEq({4, 12.5}));

  std::array<Point, 4> test_corners_2 =
      Box::FromTwoPoints({8.89, -2.8}, {1, 1000}).Corners();

  EXPECT_THAT(test_corners_2[0], PointEq({1, -2.8}));
  EXPECT_THAT(test_corners_2[1], PointEq({8.89, -2.8}));
  EXPECT_THAT(test_corners_2[2], PointEq({8.89, 1000}));
  EXPECT_THAT(test_corners_2[3], PointEq({1, 1000}));
}

void SingleBoxProperties(Box box, float aspect_ratio) {
  EXPECT_LE(box.XMin(), box.XMax());
  EXPECT_LE(box.YMin(), box.YMax());
  EXPECT_TRUE(box.Contains(box));
  EXPECT_TRUE(box.Contains(box.Center()))
      << "Where box is: " << testing::PrintToString(box)
      << "\nAnd box.Center() is: " << testing::PrintToString(box.Center());

  // Note that it is NOT guaranteed that SemiWidth() == Width() * 0.5f, since
  // Width() can overflow to infinity for large finite Boxes (same for Height).
  EXPECT_THAT(box.SemiWidth() * 2.0f, NanSensitiveFloatEq(box.Width()))
      << "Where box is: " << testing::PrintToString(box);
  EXPECT_THAT(box.SemiHeight() * 2.0f, NanSensitiveFloatEq(box.Height()))
      << "Where box is: " << testing::PrintToString(box);

  std::array<Point, 4> corners = box.Corners();
  for (int i = 0; i < 4; ++i) {
    EXPECT_TRUE(box.Contains(corners[i]))
        << "Where box is: " << testing::PrintToString(box) << "\nAnd corners["
        << i << "] is: " << testing::PrintToString(corners[i]);
    EXPECT_EQ(box.GetEdge(i), (Segment{corners[i], corners[(i + 1) % 4]}))
        << "at edge " << i;
  }

  bool is_finite = std::isfinite(box.XMin()) && std::isfinite(box.XMax()) &&
                   std::isfinite(box.YMin()) && std::isfinite(box.YMax());
  if (!is_finite) {
    return;
  }

  EXPECT_TRUE(std::isfinite(box.SemiWidth()));
  EXPECT_TRUE(std::isfinite(box.SemiHeight()));
  EXPECT_GE(box.Width(), 0.0f);
  EXPECT_GE(box.Height(), 0.0f);

  if (std::isfinite(box.Width()) && std::isfinite(box.Height())) {
    EXPECT_GE(box.Area(), 0.0f);
    if (box.Height() > 0.0f) {
      EXPECT_FLOAT_EQ(box.AspectRatio(), box.Width() / box.Height());
    }
  }

  // Approximate geometric round-trips on finite coordinates well below float
  // overflow (allowing `Width()`/`Height()` scaling by `aspect_ratio` or
  // `1 / aspect_ratio` without overflowing).
  auto max_abs_coord = [](const Box& r) {
    return std::max({std::abs(r.XMin()), std::abs(r.XMax()), std::abs(r.YMin()),
                     std::abs(r.YMax())});
  };
  if (max_abs_coord(box) <= 1e30f) {
    // Scale coordinate tolerance with magnitude (plus a subnormal floor).
    auto coord_tol = [&](const Box& r) {
      return 1e-5f * max_abs_coord(r) + 1e-35f;
    };

    float box_tol = coord_tol(box);
    EXPECT_THAT(
        Box::FromCenterAndDimensions(box.Center(), box.Width(), box.Height()),
        BoxNear(box, box_tol));

    Box containing = box.ContainingBoxWithAspectRatio(aspect_ratio);
    float containing_tol = coord_tol(containing);
    EXPECT_THAT(containing.Center(), PointNear(box.Center(), containing_tol));
    EXPECT_LE(containing.XMin(), box.XMin() + containing_tol);
    EXPECT_GE(containing.XMax(), box.XMax() - containing_tol);
    EXPECT_LE(containing.YMin(), box.YMin() + containing_tol);
    EXPECT_GE(containing.YMax(), box.YMax() - containing_tol);
    // Skip aspect ratio check when either dimension is tiny relative to
    // coordinate magnitude (where float rounding dominates Width/Height).
    if (std::min(containing.Width(), containing.Height()) >
        1e-4f * max_abs_coord(containing) + 1e-30f) {
      EXPECT_NEAR(containing.AspectRatio(), aspect_ratio, 1e-2f * aspect_ratio);
    }

    Box interior = box.InteriorBoxWithAspectRatio(aspect_ratio);
    EXPECT_THAT(interior.Center(), PointNear(box.Center(), box_tol));
    EXPECT_GE(interior.XMin(), box.XMin() - box_tol);
    EXPECT_LE(interior.XMax(), box.XMax() + box_tol);
    EXPECT_GE(interior.YMin(), box.YMin() - box_tol);
    EXPECT_LE(interior.YMax(), box.YMax() + box_tol);
    if (std::min(interior.Width(), interior.Height()) >
        1e-4f * max_abs_coord(interior) + 1e-30f) {
      EXPECT_NEAR(interior.AspectRatio(), aspect_ratio, 1e-2f * aspect_ratio);
    }
  }
}
FUZZ_TEST(BoxTest, SingleBoxProperties)
    .WithDomains(NotNanBox(), fuzztest::InRange(1e-4f, 1e4f));

TEST(BoxTest, GetEdge) {
  Box test_box_1 = Box::FromCenterAndDimensions({5, 5}, 2, 15);

  EXPECT_EQ(test_box_1.GetEdge(0), (Segment{{4, -2.5}, {6, -2.5}}));
  EXPECT_EQ(test_box_1.GetEdge(1), (Segment{{6, -2.5}, {6, 12.5}}));
  EXPECT_EQ(test_box_1.GetEdge(2), (Segment{{6, 12.5}, {4, 12.5}}));
  EXPECT_EQ(test_box_1.GetEdge(3), (Segment{{4, 12.5}, {4, -2.5}}));

  Box test_box_2 = Box::FromTwoPoints({8.89, -2.8}, {1, 1000});

  EXPECT_EQ(test_box_2.GetEdge(0), (Segment{{1, -2.8}, {8.89, -2.8}}));
  EXPECT_EQ(test_box_2.GetEdge(1), (Segment{{8.89, -2.8}, {8.89, 1000}}));
  EXPECT_EQ(test_box_2.GetEdge(2), (Segment{{8.89, 1000}, {1, 1000}}));
  EXPECT_EQ(test_box_2.GetEdge(3), (Segment{{1, 1000}, {1, -2.8}}));
}

TEST(BoxDeathTest, GetEdge) {
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromTwoPoints({8.89, -2.8}, {1, 1000}).GetEdge(4),
      "Index 4 out of bounds");
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromTwoPoints({8.89, -2.8}, {1, 1000}).GetEdge(12),
      "Index 12 out of bounds");
  // -1 becomes interpreted as 2^64 - 1 due to the value being cast to a size_t
  // object
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromTwoPoints({8.89, -2.8}, {1, 1000}).GetEdge(-1), "out of bounds");
}

TEST(BoxTest, ContainsPoint) {
  // Centered Points are contained.
  EXPECT_TRUE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({5, 5}));
  EXPECT_TRUE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({5.5, 5.5}));
  EXPECT_TRUE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({4.5, 4.5}));

  // Sides are contained.
  EXPECT_TRUE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({4, 5}));
  EXPECT_TRUE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({6, 5}));
  EXPECT_TRUE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({5, 4}));
  EXPECT_TRUE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({5, 6}));

  // Corners are contained.
  EXPECT_TRUE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({4, 4}));
  EXPECT_TRUE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({6, 4}));
  EXPECT_TRUE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({4, 6}));
  EXPECT_TRUE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({6, 6}));

  // 8 outer areas are excluded.
  EXPECT_FALSE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({3, 3}));
  EXPECT_FALSE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({3, 5}));
  EXPECT_FALSE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({3, 7}));
  EXPECT_FALSE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({5, 3}));
  EXPECT_FALSE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({5, 7}));
  EXPECT_FALSE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({7, 3}));
  EXPECT_FALSE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({7, 5}));
  EXPECT_FALSE(Box::FromCenterAndDimensions({5, 5}, 2, 2).Contains({7, 7}));

  // Contains requires more than 2 Units of Least Precision difference to
  // be considered outside the Box.
  EXPECT_TRUE(
      Box::FromCenterAndDimensions({5, 5}, 2, 2)
          .Contains({5, 6.0f + 2.0f * std::numeric_limits<float>::epsilon()}));
  EXPECT_FALSE(
      Box::FromCenterAndDimensions({5, 5}, 2, 2)
          .Contains({5, 6.0f + 2.1f * std::numeric_limits<float>::epsilon()}));
}

TEST(BoxTest, ContainsBox) {
  Box r1 = Box::FromTwoPoints({0, 0}, {10, 8});
  Box r2 = Box::FromTwoPoints({1, 1}, {9, 7});
  Box r3 = Box::FromTwoPoints({-1, 1}, {12, 7});

  EXPECT_TRUE(r1.Contains(r1));
  EXPECT_TRUE(r1.Contains(r2));
  EXPECT_FALSE(r1.Contains(r3));

  EXPECT_FALSE(r2.Contains(r1));
  EXPECT_TRUE(r2.Contains(r2));
  EXPECT_FALSE(r2.Contains(r3));

  EXPECT_FALSE(r3.Contains(r1));
  EXPECT_TRUE(r3.Contains(r2));
  EXPECT_TRUE(r3.Contains(r3));

  // Contains requires more than 2 Units of Least Precision difference to
  // be considered outside the Box.
  EXPECT_TRUE(
      Box::FromTwoPoints({4, 4}, {6, 6})
          .Contains(Box::FromTwoPoints(
              {4, 4},
              {6, 6.0f + 2.0f * std::numeric_limits<float>::epsilon()})));
  EXPECT_FALSE(
      Box::FromTwoPoints({4, 4}, {6, 6})
          .Contains(Box::FromTwoPoints(
              {4, 4},
              {6, 6.0f + 2.1f * std::numeric_limits<float>::epsilon()})));
}

TEST(BoxTest, OffsetBySameValue) {
  Box test_box_1 = Box::FromCenterAndDimensions({10, -10}, 6, 8);
  test_box_1.Offset(15);
  EXPECT_THAT(test_box_1.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_1.Width(), 36);
  EXPECT_FLOAT_EQ(test_box_1.Height(), 38);
  EXPECT_FLOAT_EQ(test_box_1.XMin(), -8);
  EXPECT_FLOAT_EQ(test_box_1.YMin(), -29);

  Box test_box_2 = Box::FromCenterAndDimensions({10, -10}, 4, 30);
  test_box_2.Offset(-10);
  EXPECT_THAT(test_box_2.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_2.Width(), 0);
  EXPECT_FLOAT_EQ(test_box_2.Height(), 10);
  EXPECT_FLOAT_EQ(test_box_2.XMin(), 10);
  EXPECT_FLOAT_EQ(test_box_2.YMin(), -15);

  Box test_box_3 = Box::FromCenterAndDimensions({10, -10}, 30, 4);
  test_box_3.Offset(-10);
  EXPECT_THAT(test_box_3.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_3.Width(), 10);
  EXPECT_FLOAT_EQ(test_box_3.Height(), 0);
  EXPECT_FLOAT_EQ(test_box_3.XMin(), 5);
  EXPECT_FLOAT_EQ(test_box_3.YMin(), -10);

  Box test_box_4 = Box::FromCenterAndDimensions({10, -10}, 4, 6);
  test_box_4.Offset(-10);
  EXPECT_THAT(test_box_4.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_4.Width(), 0);
  EXPECT_FLOAT_EQ(test_box_4.Height(), 0);
  EXPECT_FLOAT_EQ(test_box_4.XMin(), 10);
  EXPECT_FLOAT_EQ(test_box_4.YMin(), -10);
}

TEST(BoxTest, OffsetBySpecificValues) {
  Box test_box_1 = Box::FromCenterAndDimensions({10, -10}, 6, 8);
  test_box_1.Offset(15, 10);
  EXPECT_THAT(test_box_1.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_1.Width(), 36);
  EXPECT_FLOAT_EQ(test_box_1.Height(), 28);
  EXPECT_FLOAT_EQ(test_box_1.XMin(), -8);
  EXPECT_FLOAT_EQ(test_box_1.YMin(), -24);

  Box test_box_2 = Box::FromCenterAndDimensions({10, -10}, 20, 30);
  test_box_2.Offset(-5, -20);
  EXPECT_THAT(test_box_2.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_2.Width(), 10);
  EXPECT_FLOAT_EQ(test_box_2.Height(), 0);
  EXPECT_FLOAT_EQ(test_box_2.XMin(), 5);
  EXPECT_FLOAT_EQ(test_box_2.YMin(), -10);

  Box test_box_3 = Box::FromCenterAndDimensions({10, -10}, 30, 4);
  test_box_3.Offset(-10, -5);
  EXPECT_THAT(test_box_3.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_3.Width(), 10);
  EXPECT_FLOAT_EQ(test_box_3.Height(), 0);
  EXPECT_FLOAT_EQ(test_box_3.XMin(), 5);
  EXPECT_FLOAT_EQ(test_box_3.YMin(), -10);

  Box test_box_4 = Box::FromCenterAndDimensions({10, -10}, 4, 6);
  test_box_4.Offset(-10, -25);
  EXPECT_THAT(test_box_4.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_4.Width(), 0);
  EXPECT_FLOAT_EQ(test_box_4.Height(), 0);
  EXPECT_FLOAT_EQ(test_box_4.XMin(), 10);
  EXPECT_FLOAT_EQ(test_box_4.YMin(), -10);
}

TEST(BoxTest, ScaleBySameValue) {
  Box test_box_1 = Box::FromCenterAndDimensions({10, -10}, 6, 8);
  test_box_1.Scale(1);
  EXPECT_THAT(test_box_1.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_1.Width(), 6);
  EXPECT_FLOAT_EQ(test_box_1.Height(), 8);
  EXPECT_FLOAT_EQ(test_box_1.XMin(), 7);
  EXPECT_FLOAT_EQ(test_box_1.YMin(), -14);

  Box test_box_2 = Box::FromCenterAndDimensions({10, -10}, 4, 30);
  test_box_2.Scale(.5);
  EXPECT_THAT(test_box_2.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_2.Width(), 2);
  EXPECT_FLOAT_EQ(test_box_2.Height(), 15);
  EXPECT_FLOAT_EQ(test_box_2.XMin(), 9);
  EXPECT_FLOAT_EQ(test_box_2.YMin(), -17.5);

  Box test_box_3 = Box::FromCenterAndDimensions({10, -10}, 6, 4);
  test_box_3.Scale(2.5);
  EXPECT_THAT(test_box_3.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_3.Width(), 15);
  EXPECT_FLOAT_EQ(test_box_3.Height(), 10);
  EXPECT_FLOAT_EQ(test_box_3.XMin(), 2.5);
  EXPECT_FLOAT_EQ(test_box_3.YMin(), -15);

  Box test_box_4 = Box::FromCenterAndDimensions({10, -10}, 4, 6);
  test_box_4.Scale(0);
  EXPECT_THAT(test_box_4.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_4.Width(), 0);
  EXPECT_FLOAT_EQ(test_box_4.Height(), 0);
  EXPECT_FLOAT_EQ(test_box_4.XMin(), 10);
  EXPECT_FLOAT_EQ(test_box_4.YMin(), -10);
}

TEST(BoxDeathTest, ScaleBySameValue) {
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromCenterAndDimensions({10, -10}, 6, 8).Scale(-1),
      "Cannot scale a rectangle by a value less than 0");
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromCenterAndDimensions({0, 0}, 0, 0).Scale(-1),
      "Cannot scale a rectangle by a value less than 0");
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromCenterAndDimensions({10, -10}, 6, 8).Scale(-.001),
      "Cannot scale a rectangle by a value less than 0");
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromCenterAndDimensions({10, -10}, 6, 8).Scale(-5),
      "Cannot scale a rectangle by a value less than 0");
}

TEST(BoxTest, ScaleBySpecificValues) {
  Box test_box_1 = Box::FromCenterAndDimensions({10, -10}, 6, 8);
  test_box_1.Scale(1, 1);
  EXPECT_THAT(test_box_1.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_1.Width(), 6);
  EXPECT_FLOAT_EQ(test_box_1.Height(), 8);
  EXPECT_FLOAT_EQ(test_box_1.XMin(), 7);
  EXPECT_FLOAT_EQ(test_box_1.YMin(), -14);

  Box test_box_2 = Box::FromCenterAndDimensions({10, -10}, 4, 30);
  test_box_2.Scale(.5, 2.5);
  EXPECT_THAT(test_box_2.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_2.Width(), 2);
  EXPECT_FLOAT_EQ(test_box_2.Height(), 75);
  EXPECT_FLOAT_EQ(test_box_2.XMin(), 9);
  EXPECT_FLOAT_EQ(test_box_2.YMin(), -47.5);

  Box test_box_3 = Box::FromCenterAndDimensions({10, -10}, 6, 4);
  test_box_3.Scale(2.5, .5);
  EXPECT_THAT(test_box_3.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_3.Width(), 15);
  EXPECT_FLOAT_EQ(test_box_3.Height(), 2);
  EXPECT_FLOAT_EQ(test_box_3.XMin(), 2.5);
  EXPECT_FLOAT_EQ(test_box_3.YMin(), -11);

  Box test_box_4 = Box::FromCenterAndDimensions({10, -10}, 4, 6);
  test_box_4.Scale(0, 0);
  EXPECT_THAT(test_box_4.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_4.Width(), 0);
  EXPECT_FLOAT_EQ(test_box_4.Height(), 0);
  EXPECT_FLOAT_EQ(test_box_4.XMin(), 10);
  EXPECT_FLOAT_EQ(test_box_4.YMin(), -10);
}

TEST(BoxDeathTest, ScaleBySpecificValues) {
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromCenterAndDimensions({10, -10}, 6, 8).Scale(-1, -1),
      "Cannot scale a rectangle by a value less than 0");
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromCenterAndDimensions({0, 0}, 0, 0).Scale(-1, -1),
      "Cannot scale a rectangle by a value less than 0");
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromCenterAndDimensions({10, -10}, 6, 8).Scale(-.005, -.001),
      "Cannot scale a rectangle by a value less than 0");
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromCenterAndDimensions({10, -10}, 6, 8).Scale(-5, 14),
      "Cannot scale a rectangle by a value less than 0");
  EXPECT_DEATH_IF_SUPPORTED(
      Box::FromCenterAndDimensions({10, -10}, 6, 8).Scale(12, -2),
      "Cannot scale a rectangle by a value less than 0");
}

TEST(BoxTest, Translate) {
  Box test_box_1 = Box::FromCenterAndDimensions({10, -10}, 6, 8);
  test_box_1.Translate(Vec{2, 5});
  EXPECT_THAT(test_box_1.Center(), PointEq({12, -5}));
  EXPECT_FLOAT_EQ(test_box_1.Width(), 6);
  EXPECT_FLOAT_EQ(test_box_1.Height(), 8);
  EXPECT_FLOAT_EQ(test_box_1.XMin(), 9);
  EXPECT_FLOAT_EQ(test_box_1.YMin(), -9);

  Box test_box_2 = Box::FromCenterAndDimensions({10, -10}, 4, 30);
  test_box_2.Translate(Vec{-8, -12.5});
  EXPECT_THAT(test_box_2.Center(), PointEq({2, -22.5}));
  EXPECT_FLOAT_EQ(test_box_2.Width(), 4);
  EXPECT_FLOAT_EQ(test_box_2.Height(), 30);
  EXPECT_FLOAT_EQ(test_box_2.XMin(), 0);
  EXPECT_FLOAT_EQ(test_box_2.YMin(), -37.5);

  Box test_box_3 = Box::FromCenterAndDimensions({10, -10}, 6, 4);
  test_box_3.Translate(Vec{0, 0});
  EXPECT_THAT(test_box_3.Center(), PointEq({10, -10}));
  EXPECT_FLOAT_EQ(test_box_3.Width(), 6);
  EXPECT_FLOAT_EQ(test_box_3.Height(), 4);
  EXPECT_FLOAT_EQ(test_box_3.XMin(), 7);
  EXPECT_FLOAT_EQ(test_box_3.YMin(), -12);
}

TEST(BoxTest, JoinWithBox) {
  Box test_box_1 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_1.Join(Box::FromTwoPoints({0, 0}, {10, 8}));
  EXPECT_THAT(test_box_1, BoxEq(0, 0, 10, 8));

  Box test_box_2 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_2.Join(Box::FromTwoPoints({2, 3}, {4, 5}));
  EXPECT_THAT(test_box_2, BoxEq(0, 0, 10, 8));

  Box test_box_3 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_3.Join(Box::FromTwoPoints({7, 7}, {9, 12}));
  EXPECT_THAT(test_box_3, BoxEq(0, 0, 10, 12));

  Box test_box_4 = Box::FromTwoPoints({2, 3}, {4, 5});
  test_box_4.Join(Box::FromTwoPoints({7, 7}, {9, 12}));
  EXPECT_THAT(test_box_4, BoxEq(2, 3, 9, 12));
}

TEST(BoxTest, JoinWithPoint) {
  Box test_box_1 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_1.Join({3, 3});
  EXPECT_THAT(test_box_1, BoxEq(0, 0, 10, 8));

  Box test_box_2 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_2.Join({20, 3});
  EXPECT_THAT(test_box_2, BoxEq(0, 0, 20, 8));

  Box test_box_3 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_3.Join({3, 20});
  EXPECT_THAT(test_box_3, BoxEq(0, 0, 10, 20));

  Box test_box_4 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_4.Join({-20, -20});
  EXPECT_THAT(test_box_4, BoxEq(-20, -20, 10, 8));
}

void BoxJoinAndContainsProperties(Box box1, Box box2, Point point) {
  Box joined_12 = box1;
  joined_12.Join(box2);
  Box joined_21 = box2;
  joined_21.Join(box1);

  EXPECT_EQ(joined_12, joined_21);
  EXPECT_TRUE(joined_12.Contains(box1))
      << "Where box1 is: " << testing::PrintToString(box1)
      << "\nAnd box2 is: " << testing::PrintToString(box2)
      << "\nAnd joined is: " << testing::PrintToString(joined_12);
  EXPECT_TRUE(joined_12.Contains(box2))
      << "Where box1 is: " << testing::PrintToString(box1)
      << "\nAnd box2 is: " << testing::PrintToString(box2)
      << "\nAnd joined is: " << testing::PrintToString(joined_12);

  Box joined_to_self = box1;
  joined_to_self.Join(box1);
  EXPECT_EQ(joined_to_self, box1);

  if (box1.Contains(box2)) {
    EXPECT_EQ(joined_12, box1);
  }

  Box joined_to_pt = box1;
  joined_to_pt.Join(point);
  EXPECT_TRUE(joined_to_pt.Contains(box1))
      << "Where box is: " << testing::PrintToString(box1)
      << "\nAnd point is: " << testing::PrintToString(point)
      << "\nAnd joined is: " << testing::PrintToString(joined_to_pt);
  EXPECT_TRUE(joined_to_pt.Contains(point))
      << "Where box is: " << testing::PrintToString(box1)
      << "\nAnd point is: " << testing::PrintToString(point)
      << "\nAnd joined is: " << testing::PrintToString(joined_to_pt);
  if (box1.Contains(point)) {
    EXPECT_EQ(joined_to_pt, box1);
  }
}
FUZZ_TEST(BoxTest, BoxJoinAndContainsProperties)
    .WithDomains(NotNanBox(), NotNanBox(), NotNanPoint());

TEST(BoxTest, ContainingBoxWithAspectRatio) {
  // This Box's center is {30, 40} and aspect ratio is .5
  Box test_box_1 = Box::FromTwoPoints({-20, -60}, {80, 140});

  EXPECT_THAT(test_box_1.ContainingBoxWithAspectRatio(.25f),
              BoxEq(-20, -160, 80, 240));
  EXPECT_THAT(test_box_1.ContainingBoxWithAspectRatio(.5f),
              BoxEq(-20, -60, 80, 140));
  EXPECT_THAT(test_box_1.ContainingBoxWithAspectRatio(.8f),
              BoxEq(-50, -60, 110, 140));
  EXPECT_THAT(test_box_1.ContainingBoxWithAspectRatio(2),
              BoxEq(-170, -60, 230, 140));

  // This Box's center is {40, 20} and aspect ratio is 2
  Box test_box_2 = Box::FromTwoPoints({-80, -40}, {160, 80});

  EXPECT_THAT(test_box_2.ContainingBoxWithAspectRatio(.5f),
              BoxEq(-80, -220, 160, 260));
  EXPECT_THAT(test_box_2.ContainingBoxWithAspectRatio(1.5f),
              BoxEq(-80, -60, 160, 100));
  EXPECT_THAT(test_box_2.ContainingBoxWithAspectRatio(2),
              BoxEq(-80, -40, 160, 80));
  EXPECT_THAT(test_box_2.ContainingBoxWithAspectRatio(4),
              BoxEq(-200, -40, 280, 80));
}

TEST(BoxDeathTest, ContainingBoxWithAspectRatio) {
  // This Box's center is {30, 40} and aspect ratio is .5
  Box test_box_1 = Box::FromTwoPoints({-20, -60}, {80, 140});
  EXPECT_DEATH_IF_SUPPORTED(test_box_1.ContainingBoxWithAspectRatio(0),
                            "Aspect ratio cannot be <= 0");
  EXPECT_DEATH_IF_SUPPORTED(test_box_1.ContainingBoxWithAspectRatio(-1),
                            "Aspect ratio cannot be <= 0");
  EXPECT_DEATH_IF_SUPPORTED(test_box_1.ContainingBoxWithAspectRatio(-.00001f),
                            "Aspect ratio cannot be <= 0");
}

TEST(BoxTest, InteriorBoxWithAspectRatio) {
  // This Box's center is {30, 40} and aspect ratio is .5
  Box test_box_1 = Box::FromTwoPoints({-20, -60}, {80, 140});

  EXPECT_THAT(test_box_1.InteriorBoxWithAspectRatio(0),
              BoxEq(30, -60, 30, 140));
  EXPECT_THAT(test_box_1.InteriorBoxWithAspectRatio(.25f),
              BoxEq(5, -60, 55, 140));
  EXPECT_THAT(test_box_1.InteriorBoxWithAspectRatio(.5f),
              BoxEq(-20, -60, 80, 140));
  EXPECT_THAT(test_box_1.InteriorBoxWithAspectRatio(.8f),
              BoxEq(-20, -22.5, 80, 102.5));
  EXPECT_THAT(test_box_1.InteriorBoxWithAspectRatio(2), BoxEq(-20, 15, 80, 65));

  // This Box's center is {40, 20} and aspect ratio is 2
  Box test_box_2 = Box::FromTwoPoints({-80, -40}, {160, 80});

  EXPECT_THAT(test_box_2.InteriorBoxWithAspectRatio(0), BoxEq(40, -40, 40, 80));
  EXPECT_THAT(test_box_2.InteriorBoxWithAspectRatio(.5f),
              BoxEq(10, -40, 70, 80));
  EXPECT_THAT(test_box_2.InteriorBoxWithAspectRatio(1.5f),
              BoxEq(-50, -40, 130, 80));
  EXPECT_THAT(test_box_2.InteriorBoxWithAspectRatio(2),
              BoxEq(-80, -40, 160, 80));
  EXPECT_THAT(test_box_2.InteriorBoxWithAspectRatio(4),
              BoxEq(-80, -10, 160, 50));
}

TEST(BoxDeathTest, InteriorBoxWithAspectRatio) {
  // This Box's center is {30, 40} and aspect ratio is .5
  Box test_box_1 = Box::FromTwoPoints({-20, -60}, {80, 140});
  EXPECT_DEATH_IF_SUPPORTED(test_box_1.InteriorBoxWithAspectRatio(-1),
                            "Aspect ratio cannot be < 0");
  EXPECT_DEATH_IF_SUPPORTED(test_box_1.InteriorBoxWithAspectRatio(-.00001f),
                            "Aspect ratio cannot be < 0");
}

TEST(BoxTest, AspectRatioBoxesOfZeroHeightBox) {
  // This Box's center is {5, 3}, its width is 10 and its height is 0.
  Box flat_box = Box::FromTwoPoints({0, 3}, {10, 3});
  EXPECT_THAT(flat_box.ContainingBoxWithAspectRatio(2), BoxEq(0, 0.5, 10, 5.5));
  EXPECT_THAT(flat_box.ContainingBoxWithAspectRatio(.5f), BoxEq(0, -7, 10, 13));
  EXPECT_THAT(flat_box.InteriorBoxWithAspectRatio(0), BoxEq(5, 3, 5, 3));
  EXPECT_THAT(flat_box.InteriorBoxWithAspectRatio(2), BoxEq(5, 3, 5, 3));

  // A point-like Box stays point-like.
  Box point_box = Box::FromCenterAndDimensions({1, 2}, 0, 0);
  EXPECT_THAT(point_box.ContainingBoxWithAspectRatio(2), BoxEq(1, 2, 1, 2));
  EXPECT_THAT(point_box.InteriorBoxWithAspectRatio(2), BoxEq(1, 2, 1, 2));

  // A zero-width Box with non-zero height already worked before.
  Box thin_box = Box::FromTwoPoints({1, 0}, {1, 4});
  EXPECT_THAT(thin_box.ContainingBoxWithAspectRatio(.5f), BoxEq(0, 0, 2, 4));
  EXPECT_THAT(thin_box.InteriorBoxWithAspectRatio(.5f), BoxEq(1, 2, 1, 2));
}

TEST(BoxTest, ResizeSettingValueThatCreatesNonFlatBox) {
  Box test_box_1 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_1.ResizeSettingXMinTo(5);
  EXPECT_THAT(test_box_1, BoxEq(5, 0, 10, 8));

  Box test_box_2 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_2.ResizeSettingYMinTo(5);
  EXPECT_THAT(test_box_2, BoxEq(0, 5, 10, 8));

  Box test_box_3 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_3.ResizeSettingXMaxTo(5);
  EXPECT_THAT(test_box_3, BoxEq(0, 0, 5, 8));

  Box test_box_4 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_4.ResizeSettingYMaxTo(5);
  EXPECT_THAT(test_box_4, BoxEq(0, 0, 10, 5));
}

TEST(BoxTest, ResizeSettingValueThatCreatesFlatBox) {
  Box test_box_1 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_1.ResizeSettingXMinTo(15);
  EXPECT_THAT(test_box_1, BoxEq(15, 0, 15, 8));

  Box test_box_2 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_2.ResizeSettingYMinTo(15);
  EXPECT_THAT(test_box_2, BoxEq(0, 15, 10, 15));

  Box test_box_3 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_3.ResizeSettingXMaxTo(-5);
  EXPECT_THAT(test_box_3, BoxEq(-5, 0, -5, 8));

  Box test_box_4 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_4.ResizeSettingYMaxTo(-5);
  EXPECT_THAT(test_box_4, BoxEq(0, -5, 10, -5));
}

TEST(BoxTest, TranslateSettingValueLowerThanLowBound) {
  Box test_box_1 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_1.TranslateSettingXMinTo(-5);
  EXPECT_THAT(test_box_1, BoxEq(-5, 0, 5, 8));

  Box test_box_2 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_2.TranslateSettingYMinTo(-5);
  EXPECT_THAT(test_box_2, BoxEq(0, -5, 10, 3));

  Box test_box_3 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_3.TranslateSettingXMaxTo(-5);
  EXPECT_THAT(test_box_3, BoxEq(-15, 0, -5, 8));

  Box test_box_4 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_4.TranslateSettingYMaxTo(-5);
  EXPECT_THAT(test_box_4, BoxEq(0, -13, 10, -5));
}

TEST(BoxTest, TranslateSettingValueHigherThanHighBound) {
  Box test_box_1 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_1.TranslateSettingXMinTo(15);
  EXPECT_THAT(test_box_1, BoxEq(15, 0, 25, 8));

  Box test_box_2 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_2.TranslateSettingYMinTo(15);
  EXPECT_THAT(test_box_2, BoxEq(0, 15, 10, 23));

  Box test_box_3 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_3.TranslateSettingXMaxTo(15);
  EXPECT_THAT(test_box_3, BoxEq(5, 0, 15, 8));

  Box test_box_4 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_4.TranslateSettingYMaxTo(15);
  EXPECT_THAT(test_box_4, BoxEq(0, 7, 10, 15));
}

TEST(BoxTest, TranslateSettingValueBetweenBounds) {
  Box test_box_1 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_1.TranslateSettingXMinTo(5);
  EXPECT_THAT(test_box_1, BoxEq(5, 0, 15, 8));

  Box test_box_2 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_2.TranslateSettingYMinTo(5);
  EXPECT_THAT(test_box_2, BoxEq(0, 5, 10, 13));

  Box test_box_3 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_3.TranslateSettingXMaxTo(5);
  EXPECT_THAT(test_box_3, BoxEq(-5, 0, 5, 8));

  Box test_box_4 = Box::FromTwoPoints({0, 0}, {10, 8});
  test_box_4.TranslateSettingYMaxTo(5);
  EXPECT_THAT(test_box_4, BoxEq(0, -3, 10, 5));
}

}  // namespace
}  // namespace ink

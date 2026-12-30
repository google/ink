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

#include "ink/geometry/internal/circle.h"

#include <cmath>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/point.h"
#include "ink/geometry/segment.h"
#include "ink/geometry/type_matchers.h"
#include "ink/geometry/vec.h"

namespace ink::geometry_internal {
namespace {

using ::testing::ElementsAre;
using ::testing::Eq;
using ::testing::ExplainMatchResult;
using ::testing::FloatNear;
using ::testing::Ge;
using ::testing::SizeIs;

constexpr float kInfinity = std::numeric_limits<float>::infinity();
constexpr float kNan = std::numeric_limits<float>::quiet_NaN();

// Matcher for checking that every `Point` in the `arg` array lies on the
// `circle`.
MATCHER_P(PointsLieOnCircle, circle, "") {
  for (int i = 0; i < arg.size(); ++i) {
    float distance_to_center = (arg[i] - circle.Center()).Magnitude();
    if (!ExplainMatchResult(FloatNear(circle.Radius(), 0.0001),
                            distance_to_center, result_listener)) {
      *result_listener << absl::StrFormat(
          "Point arg[%d] = (%f, %f) does not lie on the circle with center = "
          "(%f, %f), radius = %f. Distance to center = %f",
          i, arg[i].x, arg[i].y, circle.Center().x, circle.Center().y,
          circle.Radius(), distance_to_center);
      return false;
    }
  }
  return true;
}

// Matcher for checking that the results of `Circle::AppendArcToPolyline()` are
// equally spaced apart.
MATCHER(PointsAreEquallySpaced, "") {
  if (arg.size() < 3) return true;

  float first_segment_length = (arg[1] - arg[0]).Magnitude();
  for (int i = 1; i < arg.size(); ++i) {
    float current_segment_length = (arg[i] - arg[i - 1]).Magnitude();
    if (!ExplainMatchResult(FloatNear(first_segment_length, 0.0001),
                            current_segment_length, result_listener)) {
      *result_listener << absl::StrFormat(
          "Distance between arg[%d] = (%f, %f) and arg[%d] = (%f, %f) is not "
          "the same as the distance between the first two points.",
          i - 1, arg[i - 1].x, arg[i - 1].y, i, arg[i].x, arg[i].y);
      return false;
    }
  }

  return true;
}

// Matcher for iterating over the results of `Circle::AppendArcToPolyline()` and
// checking that each segment of the polyline has chord height not exceeding the
// specified value.
MATCHER_P2(ChordHeightsAreLessThan, circle, max_chord_height, "") {
  for (int i = 1; i < arg.size(); ++i) {
    Point chord_midpoint = Segment{arg[i - 1], arg[i]}.Midpoint();
    Vec center_to_midpoint = chord_midpoint - circle.Center();
    float chord_height;
    if (center_to_midpoint == Vec{0, 0}) {
      chord_height = circle.Radius();
    } else {
      chord_height =
          (circle.Center() + circle.Radius() * center_to_midpoint.AsUnitVec() -
           chord_midpoint)
              .Magnitude();
    }
    if (chord_height > max_chord_height) {
      *result_listener << absl::StrFormat(
          "Segment from arg[%d] = (%f, %f) to arg[%d] = (%f, %f) has "
          "chord_height = %f, which exceeds max_cord_height = %f",
          i - 1, arg[i - 1].x, arg[i - 1].y, i, arg[i].x, arg[i].y,
          chord_height, max_chord_height);
      return false;
    }
  }
  return true;
}

TEST(CircleTest, DefaultConstructed) {
  Circle c;
  EXPECT_THAT(c.Center(), PointEq({0, 0}));
  EXPECT_EQ(c.Radius(), 1);
}

TEST(CircleTest, ConstructedFromCenterAndRadius) {
  Circle c({-4, 7}, 5);
  EXPECT_THAT(c.Center(), PointEq({-4, 7}));
  EXPECT_EQ(c.Radius(), 5);
}

TEST(CircleTest, ConstructWithZeroRadius) {
  Circle c({-4, 7}, 0);
  EXPECT_THAT(c.Center(), PointEq({-4, 7}));
  EXPECT_EQ(c.Radius(), 0);
}

TEST(CircleTest, ConstructWithInfiniteRadius) {
  Circle c({-4, 7}, kInfinity);
  EXPECT_THAT(c.Center(), PointEq({-4, 7}));
  EXPECT_EQ(c.Radius(), kInfinity);
}

TEST(CircleTest, Stringify) {
  EXPECT_EQ(absl::StrCat(Circle()), "Circle((0, 0), 1)");
  EXPECT_EQ(absl::StrCat(Circle({1, 2}, 3)), "Circle((1, 2), 3)");
  EXPECT_EQ(absl::StrCat(Circle({-1, -2}, 0)), "Circle((-1, -2), 0)");
  EXPECT_EQ(absl::StrCat(Circle({kNan, kNan}, kInfinity)),
            "Circle((nan, nan), inf)");
}

TEST(CircleTest, GetPoint) {
  Circle circle({1, 2}, 3.f);

  EXPECT_THAT(circle.GetPoint(Angle()), PointNear({4, 2}, 0.001));
  EXPECT_THAT(circle.GetPoint(kQuarterTurn), PointNear({1, 5}, 0.001));
  EXPECT_THAT(circle.GetPoint(kHalfTurn), PointNear({-2, 2}, 0.001));
  EXPECT_THAT(circle.GetPoint(kFullTurn), PointNear({4, 2}, 0.001));
  EXPECT_THAT(circle.GetPoint(-kFullTurn / 6),
              PointNear({2.5f, 2 - 1.5f * std::sqrt(3.f)}, 0.001));
}

TEST(CircleTest, GetTangentAnglesWithCoincidentCircles) {
  Point center = {15, 10};
  float radius = 7;
  Circle a(center, radius);
  Circle b(center, radius);
  EXPECT_THAT(a.GetTangentAngles(b), Eq(std::nullopt));
}

TEST(CircleTest, GetTangentAnglesSinglePointOfContact) {
  Circle a({0, 0}, 20);
  Circle b({10, 0}, 10);
  EXPECT_THAT(a.GetTangentAngles(b), Eq(std::nullopt));
  EXPECT_THAT(b.GetTangentAngles(a), Eq(std::nullopt));
}

TEST(CircleTest, GetTangentAnglesOneCircleContainsTheOther) {
  Circle a({-20, 5}, 30);
  Circle b({-15, 0}, 15);
  EXPECT_THAT(a.GetTangentAngles(b), Eq(std::nullopt));
  EXPECT_THAT(b.GetTangentAngles(a), Eq(std::nullopt));
}

TEST(CircleTest, GetTangentAnglesSameRadius) {
  Circle a({0, 0}, 2);
  Circle b({5, 5}, 2);
  auto tangents = a.GetTangentAngles(b);
  EXPECT_TRUE(tangents.has_value());
  EXPECT_THAT(tangents->left, AngleEq(3 * kFullTurn / 8));
  EXPECT_THAT(tangents->right, AngleEq(-kFullTurn / 8));
}

TEST(CircleTest, GetTangentAnglesDifferentRadii) {
  Circle a({0, 0}, 2);
  Circle b({-2, 0}, 1);
  auto tangents = a.GetTangentAngles(b);
  EXPECT_THAT(tangents->left, AngleEq(-kFullTurn / 3));
  EXPECT_THAT(tangents->right, AngleEq(kFullTurn / 3));
}

TEST(CircleTest, GetTangentNormalsWithCoincidentCircles) {
  Circle a({15, 10}, 7);
  Circle b({15, 10}, 7);
  EXPECT_THAT(a.GetTangentNormals(b), Eq(std::nullopt));
}

TEST(CircleTest, GetTangentNormalsSinglePointOfContact) {
  Circle a({0, 0}, 20);
  Circle b({10, 0}, 10);
  EXPECT_THAT(a.GetTangentNormals(b), Eq(std::nullopt));
  EXPECT_THAT(b.GetTangentNormals(a), Eq(std::nullopt));
}

TEST(CircleTest, GetTangentNormalsOneCircleContainsTheOther) {
  Circle a({-20, 5}, 30);
  Circle b({-15, 0}, 15);
  EXPECT_THAT(a.GetTangentNormals(b), Eq(std::nullopt));
  EXPECT_THAT(b.GetTangentNormals(a), Eq(std::nullopt));
}

TEST(CircleTest, GetTangentNormalsSameRadius) {
  Circle a({0, 0}, 2);
  Circle b({5, 5}, 2);
  std::optional<Circle::TangentNormals> normals = a.GetTangentNormals(b);
  ASSERT_TRUE(normals.has_value());
  float half_sqrt2 = std::sqrt(2.f) / 2;
  EXPECT_THAT(normals->left, VecNear({-half_sqrt2, half_sqrt2}, 1e-6));
  EXPECT_THAT(normals->right, VecNear({half_sqrt2, -half_sqrt2}, 1e-6));
}

TEST(CircleTest, GetTangentNormalsDifferentRadii) {
  Circle a({0, 0}, 2);
  Circle b({-2, 0}, 1);
  std::optional<Circle::TangentNormals> normals = a.GetTangentNormals(b);
  ASSERT_TRUE(normals.has_value());
  float half_sqrt3 = std::sqrt(3.f) / 2;
  EXPECT_THAT(normals->left, VecNear({-0.5, -half_sqrt3}, 1e-6));
  EXPECT_THAT(normals->right, VecNear({-0.5, half_sqrt3}, 1e-6));
}

TEST(CircleTest, GetTangentNormalsMatchesGetTangentAngles) {
  std::vector<std::pair<Circle, Circle>> circle_pairs = {
      {Circle({0, 0}, 2), Circle({5, 5}, 2)},
      {Circle({0, 0}, 2), Circle({-2, 0}, 1)},
      {Circle({1, -3}, 0.5), Circle({-4, 2}, 3)},
      {Circle({10, 20}, 0), Circle({12, 19}, 0)},
      {Circle({-7, 4}, 6), Circle({1, 1}, 0)},
  };
  for (const auto& [a, b] : circle_pairs) {
    SCOPED_TRACE(absl::StrCat("a = ", a, ", b = ", b));
    std::optional<Circle::TangentAngles> angles = a.GetTangentAngles(b);
    std::optional<Circle::TangentNormals> normals = a.GetTangentNormals(b);
    ASSERT_TRUE(angles.has_value());
    ASSERT_TRUE(normals.has_value());
    EXPECT_THAT(normals->left,
                VecNear(Vec::UnitVecWithDirection(angles->left), 1e-5));
    EXPECT_THAT(normals->right,
                VecNear(Vec::UnitVecWithDirection(angles->right), 1e-5));
  }
}

TEST(CircleTest, GetGuaranteedRightTangentAngle) {
  Circle a({0, 0}, 2);
  Circle b({5, 5}, 2);
  auto tangents = a.GetTangentAngles(b);
  ASSERT_TRUE(tangents.has_value());
  EXPECT_THAT(a.GuaranteedRightTangentAngle(b), AngleEq(tangents->right));

  a = Circle({0, 0}, 2);
  b = Circle({-2, 0}, 1);
  tangents = a.GetTangentAngles(b);
  ASSERT_TRUE(tangents.has_value());
  EXPECT_THAT(a.GuaranteedRightTangentAngle(b), AngleEq(tangents->right));
}

TEST(CircleTest, AppendArcToPolylinePositiveArcAngle) {
  Circle circle({10, 30}, 10);
  std::vector<Point> polyline;
  float max_chord_height = 1;
  Angle starting_angle = Angle();
  Angle arc_angle = kQuarterTurn;
  circle.AppendArcToPolyline(starting_angle, arc_angle, max_chord_height,
                             polyline);

  EXPECT_EQ(polyline.size(), 3);
  EXPECT_THAT(polyline.front(),
              PointNear(circle.GetPoint(starting_angle), 0.001));
  EXPECT_THAT(polyline.back(),
              PointNear(circle.GetPoint(starting_angle + arc_angle), 0.001));
  EXPECT_THAT(polyline, PointsLieOnCircle(circle));
  EXPECT_THAT(polyline, PointsAreEquallySpaced());
  EXPECT_THAT(polyline, ChordHeightsAreLessThan(circle, max_chord_height));
}

TEST(CircleTest, AppendArcToPolylineNegativeArcAngle) {
  Circle circle({5, 8}, 2);
  std::vector<Point> polyline;
  float max_chord_height = .1;
  Angle starting_angle = kQuarterTurn;
  Angle arc_angle = -kHalfTurn;
  circle.AppendArcToPolyline(starting_angle, arc_angle, max_chord_height,
                             polyline);

  EXPECT_EQ(polyline.size(), 6);
  EXPECT_THAT(polyline.front(),
              PointNear(circle.GetPoint(starting_angle), 0.001));
  EXPECT_THAT(polyline.back(),
              PointNear(circle.GetPoint(starting_angle + arc_angle), 0.001));
  EXPECT_THAT(polyline, PointsLieOnCircle(circle));
  EXPECT_THAT(polyline, PointsAreEquallySpaced());
  EXPECT_THAT(polyline, ChordHeightsAreLessThan(circle, max_chord_height));
}

TEST(CircleTest, AppendArcToPolylineFullCircle) {
  Circle circle({10, -5}, 4);
  std::vector<Point> polyline;
  float max_chord_height = .1;
  Angle starting_angle = Angle();
  Angle arc_angle = kFullTurn;
  circle.AppendArcToPolyline(starting_angle, arc_angle, max_chord_height,
                             polyline);

  EXPECT_EQ(polyline.size(), 16);
  EXPECT_THAT(polyline.front(),
              PointNear(circle.GetPoint(starting_angle), 0.001));
  EXPECT_THAT(polyline.back(),
              PointNear(circle.GetPoint(starting_angle + arc_angle), 0.001));
  EXPECT_THAT(polyline, PointsLieOnCircle(circle));
  EXPECT_THAT(polyline, PointsAreEquallySpaced());
  EXPECT_THAT(polyline, ChordHeightsAreLessThan(circle, max_chord_height));
}

TEST(CircleTest, AppendArcToPolylineZeroArcAngle) {
  Circle circle({5, 8}, 1);
  std::vector<Point> polyline;
  float max_chord_height = .05;
  Angle starting_angle = kFullTurn * 0.75f;
  Angle arc_angle = Angle();
  circle.AppendArcToPolyline(starting_angle, arc_angle, max_chord_height,
                             polyline);

  EXPECT_EQ(polyline.size(), 2);
  EXPECT_THAT(polyline.front(),
              PointNear(circle.GetPoint(starting_angle), 0.001));
  EXPECT_THAT(polyline.back(),
              PointNear(circle.GetPoint(starting_angle + arc_angle), 0.001));
  EXPECT_THAT(polyline, PointsLieOnCircle(circle));
  EXPECT_THAT(polyline, PointsAreEquallySpaced());
  EXPECT_THAT(polyline, ChordHeightsAreLessThan(circle, max_chord_height));
}

TEST(CircleTest, AppendArcToPolylineMoreThanFullCircle) {
  Circle circle({50, 88}, 20);
  std::vector<Point> polyline;
  float max_chord_height = 5;
  Angle starting_angle = Angle::Radians(1);
  Angle arc_angle = 3 * kFullTurn;
  circle.AppendArcToPolyline(starting_angle, arc_angle, max_chord_height,
                             polyline);

  EXPECT_EQ(polyline.size(), 15);
  EXPECT_THAT(polyline.front(),
              PointNear(circle.GetPoint(starting_angle), 0.001));
  EXPECT_THAT(polyline.back(),
              PointNear(circle.GetPoint(starting_angle + arc_angle), 0.001));
  EXPECT_THAT(polyline, PointsLieOnCircle(circle));
  EXPECT_THAT(polyline, PointsAreEquallySpaced());
  EXPECT_THAT(polyline, ChordHeightsAreLessThan(circle, max_chord_height));
}

TEST(CircleTest, AppendArcToPolylineMaxChordHeightGreaterThanRadius) {
  Circle circle({5, 2}, 2);
  std::vector<Point> polyline;
  float max_chord_height = 2.5;
  Angle starting_angle = Angle::Radians(1);
  Angle arc_angle = kFullTurn * 0.75f;
  circle.AppendArcToPolyline(starting_angle, arc_angle, max_chord_height,
                             polyline);

  EXPECT_EQ(polyline.size(), 3);
  EXPECT_THAT(polyline.front(),
              PointNear(circle.GetPoint(starting_angle), 0.001));
  EXPECT_THAT(polyline.back(),
              PointNear(circle.GetPoint(starting_angle + arc_angle), 0.001));
  EXPECT_THAT(polyline, PointsLieOnCircle(circle));
  EXPECT_THAT(polyline, PointsAreEquallySpaced());
  EXPECT_THAT(polyline, ChordHeightsAreLessThan(circle, max_chord_height));
}

TEST(CircleTest, AppendArcToPolylineMaxChordHeightGreaterThanDiameter) {
  Circle circle({-10, -16}, 2);
  std::vector<Point> polyline;
  float max_chord_height = 5;
  Angle starting_angle = Angle::Radians(1);
  Angle arc_angle = kFullTurn * 0.75f;
  circle.AppendArcToPolyline(starting_angle, arc_angle, max_chord_height,
                             polyline);

  EXPECT_EQ(polyline.size(), 2);
  EXPECT_THAT(polyline.front(),
              PointNear(circle.GetPoint(starting_angle), 0.001));
  EXPECT_THAT(polyline.back(),
              PointNear(circle.GetPoint(starting_angle + arc_angle), 0.001));
  EXPECT_THAT(polyline, PointsLieOnCircle(circle));
  EXPECT_THAT(polyline, PointsAreEquallySpaced());
  EXPECT_THAT(polyline, ChordHeightsAreLessThan(circle, max_chord_height));
}

TEST(CircleTest, AppendArcToPolylineDegenerateCircle) {
  Circle circle({5, 6}, 0);
  std::vector<Point> polyline;
  circle.AppendArcToPolyline(-kQuarterTurn, kHalfTurn, 0.01, polyline);

  EXPECT_THAT(polyline, ElementsAre(PointEq({5, 6}), PointEq({5, 6})));
}

TEST(CircleTest, AppendArcToPolylineKeepsPriorContents) {
  Circle circle({5, 6}, 0);
  std::vector<Point> polyline = {{-1, -1}, {0, 3}};
  circle.AppendArcToPolyline(-kQuarterTurn, kHalfTurn, 0.01, polyline);
  EXPECT_THAT(polyline, ElementsAre(PointEq({-1, -1}), PointEq({0, 3}),
                                    PointEq({5, 6}), PointEq({5, 6})));
}

TEST(CircleTest, AppendArcToPolylineWithNanStartingAngle) {
  Circle circle({0, 0}, 1);
  std::vector<Point> polyline;
  circle.AppendArcToPolyline(Angle::Radians(kNan), kQuarterTurn, 0.01,
                             polyline);
  // The starting angle isn't well-defined, so the start and end points are also
  // not well-defined.
  ASSERT_THAT(polyline, SizeIs(Ge(2)));
  EXPECT_THAT(polyline.front(), NanSensitivePointEq({kNan, kNan}));
  EXPECT_THAT(polyline.back(), NanSensitivePointEq({kNan, kNan}));
}

TEST(CircleTest, AppendArcToPolylineWithNanArcAngle) {
  Circle circle({0, 0}, 1);
  std::vector<Point> polyline;
  circle.AppendArcToPolyline(kQuarterTurn, Angle::Radians(kNan), 0.01,
                             polyline);
  // The arc angle isn't well-defined, so we shouldn't subdivide the arc into
  // steps. Instead we should just include the start and end point (the latter
  // of which is isn't well-defined).
  EXPECT_THAT(polyline, ElementsAre(PointNear({0, 1}, 0.001),
                                    NanSensitivePointEq({kNan, kNan})));
}

TEST(CircleTest, GetArcAngleForChordHeightZeroRadius) {
  Circle circle({1, 2}, 0);

  EXPECT_THAT(circle.GetArcAngleForChordHeight(-1), AngleEq(Angle()));
  EXPECT_THAT(circle.GetArcAngleForChordHeight(0), AngleEq(Angle()));
  EXPECT_THAT(circle.GetArcAngleForChordHeight(1), AngleEq(Angle()));
}

TEST(CircleTest, GetArcAngleForChordHeightNonZeroRadius) {
  Circle circle({1, 2}, 10);

  EXPECT_THAT(circle.GetArcAngleForChordHeight(-1).ValueInRadians(),
              FloatNear(0, 0.001));
  EXPECT_THAT(circle.GetArcAngleForChordHeight(0).ValueInRadians(),
              FloatNear(0, 0.001));
  EXPECT_THAT(circle.GetArcAngleForChordHeight(0.05).ValueInRadians(),
              FloatNear(0.2, 0.001));
  EXPECT_THAT(circle.GetArcAngleForChordHeight(10).ValueInRadians(),
              FloatNear(kHalfTurn.ValueInRadians(), 0.001));
  EXPECT_THAT(circle.GetArcAngleForChordHeight(20).ValueInRadians(),
              FloatNear(kFullTurn.ValueInRadians(), 0.001));
  EXPECT_THAT(circle.GetArcAngleForChordHeight(21).ValueInRadians(),
              FloatNear(kFullTurn.ValueInRadians(), 0.001));
}

TEST(CircleTest, Contains) {
  EXPECT_TRUE(Circle({0, -2}, 0).Contains(Circle({0, -2}, 0)));
  EXPECT_TRUE(Circle({3, 5}, 7).Contains(Circle({3, 5}, 7)));

  EXPECT_TRUE(Circle({10, 10}, 8).Contains(Circle({10, 5}, 3)));
  EXPECT_FALSE(Circle({10, 5}, 3).Contains(Circle({10, 10}, 8)));

  EXPECT_FALSE(Circle({1, 1}, 4).Contains(Circle({1, -1}, 5)));
  EXPECT_FALSE(Circle({1, -1}, 5).Contains(Circle({1, 1}, 4)));

  EXPECT_FALSE(Circle({0, 0}, 2).Contains(Circle({4, 0}, 1)));
  EXPECT_FALSE(Circle({4, 0}, 1).Contains(Circle({0, 0}, 2)));
}

TEST(CircleDeathTest, ConstructWithNegativeRadius) {
  EXPECT_DEATH_IF_SUPPORTED(Circle circle({1, 2}, -1), "");
}

TEST(CircleDeathTest, ConstructWithNanRadius) {
  EXPECT_DEATH_IF_SUPPORTED(Circle circle({1, 2}, kNan), "");
}

TEST(CircleDeathTest, AppendArcToPolylineZeroChordHeight) {
  Circle circle;
  std::vector<Point> polyline;
  EXPECT_DEATH_IF_SUPPORTED(
      circle.AppendArcToPolyline(kHalfTurn, kFullTurn, 0, polyline), "");
}

TEST(CircleDeathTest, AppendArcToPolylineNegativeChordHeight) {
  Circle circle;
  std::vector<Point> polyline;
  EXPECT_DEATH_IF_SUPPORTED(
      circle.AppendArcToPolyline(kHalfTurn, kFullTurn, -1, polyline), "");
}

}  // namespace
}  // namespace ink::geometry_internal

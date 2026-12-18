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

#include "ink/geometry/internal/lerp.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "ink/color/color.h"
#include "ink/color/type_matchers.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/fuzz_domains.h"
#include "ink/geometry/point.h"
#include "ink/geometry/type_matchers.h"
#include "ink/geometry/vec.h"
#include "ink/types/duration.h"
#include "ink/types/type_matchers.h"

namespace ink {
namespace geometry_internal {
namespace {

using ::fuzztest::Finite;
using ::fuzztest::InRange;
using ::testing::AllOf;
using ::testing::Ge;
using ::testing::IsNan;
using ::testing::Lt;

constexpr float kInfinity = std::numeric_limits<float>::infinity();

TEST(FloatLerpTest, AmountBetweenZeroAndOne) {
  EXPECT_FLOAT_EQ(Lerp(100.0, 200.0, 0.1), 110.0);
}

TEST(FloatLerpTest, AmountGreaterThanOne) {
  EXPECT_FLOAT_EQ(Lerp(100.0, 200.0, 1.1), 210.0);
}

TEST(FloatLerpTest, AmountLessThanZero) {
  EXPECT_FLOAT_EQ(Lerp(100.0, 200.0, -0.1), 90.0);
}

TEST(FloatLerpTest, ExtremeEndpoints) {
  float min_float = -std::numeric_limits<float>::max();
  float max_float = std::numeric_limits<float>::max();
  EXPECT_FLOAT_EQ(Lerp(min_float, max_float, 0), min_float);
  EXPECT_FLOAT_EQ(Lerp(min_float, max_float, 1), max_float);
  EXPECT_FLOAT_EQ(Lerp(min_float, max_float, 0.5), 0);
}

// Tests float Lerp, InverseLerp, and LinearMap invariants across finite and
// infinite `t` values, including exact endpoints, no overflow in [0, 1],
// Duration32 delegation, and bounded round-trips.
void FloatLerpAndInverseProperties(float a, float b, float t_unit,
                                   float t_any) {
  // Exact endpoints at t=0 and t=1.
  EXPECT_EQ(Lerp(a, b, 0.f), a);
  EXPECT_EQ(Lerp(a, b, 1.f), b);

  // `Duration32` delegates directly to float `Lerp`.
  Duration32 d1 = Duration32::Seconds(a);
  Duration32 d2 = Duration32::Seconds(b);
  EXPECT_EQ(Lerp(d1, d2, 0.f), d1);
  EXPECT_EQ(Lerp(d1, d2, 1.f), d2);
  EXPECT_EQ(Lerp(d1, d2, t_any).ToSeconds(), Lerp(a, b, t_any));

  // Finite interpolation in [0, 1] avoids overflow and stays within [a, b].
  float interpolated = Lerp(a, b, t_unit);
  EXPECT_TRUE(std::isfinite(interpolated));
  EXPECT_GE(interpolated, std::min(a, b));
  EXPECT_LE(interpolated, std::max(a, b));

  // Equal endpoints: finite t returns a; infinite t returns NaN; InverseLerp
  // returns 0.
  EXPECT_EQ(Lerp(a, a, t_any), a);
  EXPECT_THAT(Lerp(a, a, kInfinity), IsNan());
  EXPECT_THAT(Lerp(a, a, -kInfinity), IsNan());
  EXPECT_EQ(InverseLerp(a, a, t_any), 0.f);
  EXPECT_EQ(InverseLerp(a, b, a), 0.f);
  EXPECT_EQ(LinearMap(t_any, {a, a}, {a, b}), a);

  // Unequal endpoints with infinite t return ±inf (not NaN), and exact
  // endpoint and constant-output identities hold whenever `b - a` is finite.
  if (b - a != 0.0f) {
    float expected = a < b ? kInfinity : -kInfinity;
    EXPECT_EQ(Lerp(a, b, kInfinity), expected);
    EXPECT_EQ(Lerp(a, b, -kInfinity), -expected);
    if (std::isfinite(b - a)) {
      EXPECT_EQ(InverseLerp(a, b, b), 1.f);
      EXPECT_EQ(LinearMap(a, {a, b}, {b, a}), b);
      EXPECT_EQ(LinearMap(b, {a, b}, {b, a}), a);
      EXPECT_EQ(LinearMap(interpolated, {a, b}, {b, b}), b);
    }
  }

  // Round-trips across finite values where `b - a` cannot overflow and is
  // neither tiny relative to magnitude nor subnormal.
  float max_abs = std::max(std::abs(a), std::abs(b));
  if (max_abs <= 1e37f && std::abs(b - a) > 1e-4f * max_abs + 1e-30f) {
    float value_tol = 1e-5f * max_abs + 1e-35f;
    float inv = InverseLerp(a, b, interpolated);
    EXPECT_NEAR(inv, t_unit, 1e-2f);
    EXPECT_NEAR(Lerp(a, b, inv), interpolated, value_tol);
    EXPECT_NEAR(LinearMap(LinearMap(interpolated, {a, b}, {0.f, 100.f}),
                          {0.f, 100.f}, {a, b}),
                interpolated, value_tol);
  }
}
FUZZ_TEST(FloatLerpTest, FloatLerpAndInverseProperties)
    .WithDomains(Finite<float>(), Finite<float>(), InRange<float>(0.f, 1.f),
                 Finite<float>());

void PointAndVecLerpProperties(Point p1, Point p2, float t_any) {
  EXPECT_EQ(Lerp(p1, p2, 0.f), p1);
  EXPECT_EQ(Lerp(p1, p2, 1.f), p2);

  Vec v1 = p1.Offset();
  Vec v2 = p2.Offset();
  EXPECT_EQ(Lerp(v1, v2, 0.f), v1);
  EXPECT_EQ(Lerp(v1, v2, 1.f), v2);
  EXPECT_EQ(Lerp(p1, p2, t_any).Offset(), Lerp(v1, v2, t_any));
}
FUZZ_TEST(PointLerpTest, PointAndVecLerpProperties)
    .WithDomains(FinitePoint(), FinitePoint(), Finite<float>());

void AngleLerpProperties(Angle a1, Angle a2, float t_unit, float t_any) {
  EXPECT_EQ(Lerp(a1, a2, 0.f), a1);
  EXPECT_EQ(Lerp(a1, a2, 1.f), a2);
  EXPECT_EQ(NormalizedAngleLerp(a1, a1, t_any), a1.Normalized());

  // At t=0, `Lerp` returns 0 so `a1` is unchanged; at t=1,
  // `NormalizedAngleLerp` adds a delta in (-π, π] to `a1`, which loses
  // precision for large `|a1|` and is checked below.
  if (std::isfinite((a2 - a1).ValueInRadians())) {
    EXPECT_EQ(NormalizedAngleLerp(a1, a2, 0.f), a1.Normalized());
  }

  float max_rad =
      std::max(std::abs(a1.ValueInRadians()), std::abs(a2.ValueInRadians()));
  if (max_rad <= 1e37f) {
    Angle mid = NormalizedAngleLerp(a1, a2, t_unit);
    EXPECT_THAT(mid, AllOf(Ge(Angle()), Lt(kFullTurn)));

    // Keep angle magnitudes small enough that float ULP remains well below π
    // (for |a1| >= 2^26, adding a delta in (-π, π] to `a1` rounds away).
    if (max_rad <= 1e5f) {
      float angle_tol = 1e-6f * max_rad + 1e-5f;
      Angle a1_norm = a1.Normalized();
      Angle a2_norm = a2.Normalized();
      EXPECT_THAT(NormalizedAngleLerp(a1, a2, 1.f),
                  NormalizedAngleNear(a2_norm, angle_tol));

      // `mid` lies on the shorter arc between `a1` and `a2`: the sum of angular
      // distances to both endpoints equals the shortest-arc distance `delta`.
      Angle delta = Abs((a2_norm - a1_norm).NormalizedAboutZero());
      Angle dist_from_a1 = Abs((mid - a1_norm).NormalizedAboutZero());
      Angle dist_to_a2 = Abs((a2_norm - mid).NormalizedAboutZero());
      EXPECT_THAT(dist_from_a1 + dist_to_a2, AngleNear(delta, angle_tol));
    }
  }
}
FUZZ_TEST(AngleLerpTest, AngleLerpProperties)
    .WithDomains(FiniteAngle(), FiniteAngle(), InRange<float>(0.f, 1.f),
                 Finite<float>());

TEST(InverseLerpTest, InverseLerp) {
  EXPECT_FLOAT_EQ(InverseLerp(100.0, 200.0, 140.0), 0.4);
}

TEST(InverseLerpTest, InverseLerpOnZeroWidthInterval) {
  EXPECT_FLOAT_EQ(InverseLerp(100.0, 100.0, 140.0), 0.f);
}

TEST(InverseLerpTest, InverseLerpIsInverseOfLerp) {
  EXPECT_FLOAT_EQ(InverseLerp(100.0, 200, Lerp(100, 200, 0.1)), 0.1);
  EXPECT_FLOAT_EQ(InverseLerp(100.0, 200, Lerp(100, 200, 1.1)), 1.1);
  EXPECT_FLOAT_EQ(InverseLerp(100.0, 200, Lerp(100, 200, -0.1)), -0.1);

  // For a zero-width interval Lerp cannot be be inversed because the original
  // `t` doesn't impact the result of the Lerp function.
  EXPECT_FLOAT_EQ(InverseLerp(100.0, 100, Lerp(100, 100, 0.1)), 0.0f);
  EXPECT_FLOAT_EQ(InverseLerp(100.0, 100, Lerp(100, 100, 1.1)), 0.0f);
  EXPECT_FLOAT_EQ(InverseLerp(100.0, 100, Lerp(100, 100, -0.1)), 0.0f);
}

TEST(LinearMapTest, LinearMap) {
  EXPECT_FLOAT_EQ(LinearMap(10, {0, 100}, {0, 200}), 20);
  EXPECT_FLOAT_EQ(LinearMap(10, {0, 100}, {100, 150}), 105);
  EXPECT_FLOAT_EQ(LinearMap(10, {0, 100}, {0, -100}), -10);
}

TEST(LinearMapTest, LinearMapOnZeroWidthInputInterval) {
  EXPECT_FLOAT_EQ(LinearMap(0, {0, 0}, {0, 100}), 0);
  EXPECT_FLOAT_EQ(LinearMap(150, {150, 150}, {0, 100}), 0);
}

TEST(LinearMapTest, LinearMapOnZeroWidthTargetInterval) {
  EXPECT_FLOAT_EQ(LinearMap(0, {0, 100}, {100, 100}), 100);
  EXPECT_FLOAT_EQ(LinearMap(50, {0, 100}, {100, 100}), 100);
}

TEST(LinearMapTest, LinearMapWithValueOutsideRange) {
  EXPECT_FLOAT_EQ(LinearMap(-10, {0, 100}, {0, 200}), -20);
}

TEST(LinearMapTest, LinearMapLinearMapofLinearMapIsOriginalValue) {
  EXPECT_FLOAT_EQ(
      LinearMap(LinearMap(10, {0, 100}, {0, 200}), {0, 200}, {0, 100}), 10);
}

TEST(PointLerpTest, AmountBetweenZeroAndOne) {
  EXPECT_THAT(Lerp(Point({100.0, 100.0}), Point({200.0, 200.0}), 0.1),
              PointEq(Point({110.0, 110.0})));
}

TEST(PointLerpTest, AmountGreaterThanOne) {
  EXPECT_THAT(Lerp(Point({100.0, 100.0}), Point({200.0, 200.0}), 1.1),
              PointEq(Point({210.0, 210.0})));
}

TEST(PointLerpTest, AmountLessThanZero) {
  EXPECT_THAT(Lerp(Point({100.0, 100.0}), Point({200.0, 200.0}), -0.1),
              PointEq(Point({90.0, 90.0})));
}

TEST(ColorRgbaFloatLerpTest, AmountBetweenZeroAndOne) {
  EXPECT_THAT(Lerp(Color::RgbaFloat({100.0, 100.0, 100.0, 100.0}),
                   Color::RgbaFloat({200.0, 200.0, 200.0, 200.0}), 0.1),
              RgbaFloatEq({110.0, 110.0, 110.0, 110.0}));
}

TEST(ColorRgbaFloatLerpTest, AmountGreaterThanOne) {
  EXPECT_THAT(Lerp(Color::RgbaFloat({100.0, 100.0, 100.0, 100.0}),
                   Color::RgbaFloat({200.0, 200.0, 200.0, 200.0}), 1.1),
              RgbaFloatEq({210.0, 210.0, 210.0, 210.0}));
}

TEST(ColorRgbaFloatLerpTest, AmountLessThanZero) {
  EXPECT_THAT(Lerp(Color::RgbaFloat({100.0, 100.0, 100.0, 100.0}),
                   Color::RgbaFloat({200.0, 200.0, 200.0, 200.0}), -0.1),
              RgbaFloatEq({90.0, 90.0, 90.0, 90.0}));
}

TEST(AngleLerpTest, AmountBetweenZeroAndOne) {
  EXPECT_THAT(Lerp(Angle::Radians(1), Angle::Radians(2), 0.3),
              AngleEq(Angle::Radians(1.3)));
}

TEST(AngleLerpTest, AmountLessThanZero) {
  EXPECT_THAT(Lerp(Angle::Radians(0.5), Angle::Radians(1.5), -2),
              AngleEq(Angle::Radians(-1.5)));
}

TEST(AngleLerpTest, AmountGreaterThanOne) {
  EXPECT_THAT(Lerp(Angle::Radians(-0.3), Angle::Radians(0.7), 5),
              AngleEq(Angle::Radians(4.7)));
}

TEST(AngleLerpTest, DifferenceGreaterThanTwoPi) {
  EXPECT_THAT(Lerp(Angle::Radians(-6), Angle::Radians(4), 0.7),
              AngleEq(Angle::Radians(1)));
}

TEST(AngleLerpTest, ExtremeEndpoints) {
  Angle min_angle = Angle::Radians(-std::numeric_limits<float>::max());
  Angle max_angle = Angle::Radians(std::numeric_limits<float>::max());
  EXPECT_THAT(Lerp(min_angle, max_angle, 0), AngleEq(min_angle));
  EXPECT_THAT(Lerp(min_angle, max_angle, 1), AngleEq(max_angle));
  EXPECT_THAT(Lerp(min_angle, max_angle, 0.5), AngleEq(Angle()));
}

TEST(NormalizedAngleLerpTest, DifferenceSmallerThanPiWithBGreaterA) {
  EXPECT_THAT(NormalizedAngleLerp(Angle::Radians(1), Angle::Radians(2), 0.3),
              AngleEq(Angle::Radians(1.3)));
}

TEST(NormalizedAngleLerpTest, DifferenceGreaterThanPiWithBGreaterA) {
  EXPECT_THAT(
      NormalizedAngleLerp(Angle::Radians(0.5), Angle::Radians(5.5), 0.3),
      AngleNear(Angle::Radians(0.116), 0.01));
}

TEST(NormalizedAngleLerpTest, DifferenceSmallerThanPiWithAGreaterB) {
  EXPECT_THAT(
      NormalizedAngleLerp(Angle::Radians(5.5), Angle::Radians(0.5), 0.3),
      AngleNear(Angle::Radians(5.884), 0.01));
}

TEST(NormalizedAngleLerpTest, DifferenceGreaterThanPiWithAGreaterB) {
  EXPECT_THAT(
      NormalizedAngleLerp(Angle::Radians(5.5), Angle::Radians(4.5), 0.3),
      AngleEq(Angle::Radians(5.2)));
}

TEST(DurationLerpTest, AmountBetweenZeroAndOne) {
  EXPECT_THAT(Lerp(Duration32::Millis(100), Duration32::Millis(200), 0.25),
              Duration32Eq(Duration32::Millis(125)));
}

TEST(DurationLerpTest, AmountLessThanZero) {
  EXPECT_THAT(Lerp(Duration32::Millis(-100), Duration32::Millis(200), -1),
              Duration32Eq(Duration32::Millis(-400)));
}

TEST(DurationLerpTest, AmountGreaterThanOne) {
  EXPECT_THAT(Lerp(Duration32::Millis(100), Duration32::Millis(50), 1.5),
              Duration32Eq(Duration32::Millis(25)));
}

TEST(DurationLerpTest, ExtremeEndpoints) {
  Duration32 min_duration =
      Duration32::Seconds(-std::numeric_limits<float>::max());
  Duration32 max_duration =
      Duration32::Seconds(std::numeric_limits<float>::max());
  EXPECT_THAT(Lerp(min_duration, max_duration, 0), Duration32Eq(min_duration));
  EXPECT_THAT(Lerp(min_duration, max_duration, 1), Duration32Eq(max_duration));
  EXPECT_THAT(Lerp(min_duration, max_duration, 0.5),
              Duration32Eq(Duration32::Zero()));
}

TEST(VecLerpTest, NonZeroInputVectorsWithDifferentDirections) {
  EXPECT_THAT(Lerp(Vec{4, 0}, Vec{0, 5}, -5), VecEq({24, -25}));
  EXPECT_THAT(Lerp(Vec{4, 0}, Vec{0, 5}, -4), VecEq({20, -20}));
  EXPECT_THAT(Lerp(Vec{4, 0}, Vec{0, 5}, -1), VecEq({8, -5}));
  EXPECT_THAT(Lerp(Vec{4, 0}, Vec{0, 5}, 0), VecEq({4, 0}));
  EXPECT_THAT(Lerp(Vec{4, 0}, Vec{0, 5}, 0.5), VecEq({2, 2.5}));
  EXPECT_THAT(Lerp(Vec{4, 0}, Vec{0, 5}, 1), VecEq({0, 5}));
  EXPECT_THAT(Lerp(Vec{4, 0}, Vec{0, 5}, 3), VecEq({-8, 15}));

  EXPECT_THAT(Lerp(Vec{4, 0}, Vec{0, -3}, -1), VecEq({8, 3}));
  EXPECT_THAT(Lerp(Vec{4, 0}, Vec{0, -3}, 0), VecEq({4, 0}));
  EXPECT_THAT(Lerp(Vec{4, 0}, Vec{0, -3}, 0.5), VecEq({2, -1.5}));
  EXPECT_THAT(Lerp(Vec{4, 0}, Vec{0, -3}, 1), VecEq({0, -3}));
  EXPECT_THAT(Lerp(Vec{4, 0}, Vec{0, -3}, 4), VecEq({-12, -12}));
  EXPECT_THAT(Lerp(Vec{4, 0}, Vec{0, -3}, 5), VecEq({-16, -15}));
}

TEST(VecLerpTest, NonZeroInputVectorsWithSameDirection) {
  EXPECT_THAT(Lerp(Vec{1, 1}, Vec{3, 3}, -1), VecNear({-1, -1}, 0.001));
  EXPECT_THAT(Lerp(Vec{1, 1}, Vec{3, 3}, 0), VecEq({1, 1}));
  EXPECT_THAT(Lerp(Vec{1, 1}, Vec{3, 3}, 0.5), VecEq({2, 2}));
  EXPECT_THAT(Lerp(Vec{1, 1}, Vec{3, 3}, 1), VecEq({3, 3}));
  EXPECT_THAT(Lerp(Vec{1, 1}, Vec{3, 3}, 2), VecEq({5, 5}));
}

TEST(VecLerpTest, ZeroInputVectors) {
  EXPECT_THAT(Lerp(Vec{0, 0}, Vec{0, 2}, -1), VecEq({0, -2}));
  EXPECT_THAT(Lerp(Vec{0, 0}, Vec{0, 2}, 0), VecEq({0, 0}));
  EXPECT_THAT(Lerp(Vec{0, 0}, Vec{0, 2}, 0.75), VecEq({0, 1.5}));
  EXPECT_THAT(Lerp(Vec{0, 0}, Vec{0, 2}, 1), VecEq({0, 2}));
  EXPECT_THAT(Lerp(Vec{0, 0}, Vec{0, 2}, 2), VecEq({0, 4}));

  EXPECT_THAT(Lerp(Vec{-3, 0}, Vec{0, 0}, -1), VecEq({-6, 0}));
  EXPECT_THAT(Lerp(Vec{-3, 0}, Vec{0, 0}, 0), VecEq({-3, 0}));
  EXPECT_THAT(Lerp(Vec{-3, 0}, Vec{0, 0}, 0.5), VecEq({-1.5, 0}));
  EXPECT_THAT(Lerp(Vec{-3, 0}, Vec{0, 0}, 1), VecEq({0, 0}));
  EXPECT_THAT(Lerp(Vec{-3, 0}, Vec{0, 0}, 2), VecEq({3, 0}));
  EXPECT_THAT(Lerp(Vec{0, 0}, Vec{0, 0}, -1), VecEq({0, 0}));
  EXPECT_THAT(Lerp(Vec{0, 0}, Vec{0, 0}, 0), VecEq({0, 0}));
  EXPECT_THAT(Lerp(Vec{0, 0}, Vec{0, 0}, 0.2), VecEq({0, 0}));
  EXPECT_THAT(Lerp(Vec{0, 0}, Vec{0, 0}, 1), VecEq({0, 0}));
  EXPECT_THAT(Lerp(Vec{0, 0}, Vec{0, 0}, 2), VecEq({0, 0}));
}

}  // namespace
}  // namespace geometry_internal
}  // namespace ink

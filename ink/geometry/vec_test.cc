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

#include "ink/geometry/vec.h"

#include <cmath>
#include <limits>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/hash/hash_testing.h"
#include "absl/strings/str_cat.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/fuzz_domains.h"
#include "ink/geometry/type_matchers.h"

namespace ink {
namespace {

using ::testing::AllOf;
using ::testing::FieldsAre;
using ::testing::Ge;
using ::testing::Gt;
using ::testing::IsNan;
using ::testing::Le;
using ::testing::Not;

constexpr float kInfinity = std::numeric_limits<float>::infinity();
constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
constexpr float kFloatMax = std::numeric_limits<float>::max();
constexpr float kFloatMin = std::numeric_limits<float>::denorm_min();

TEST(VecTest, Stringify) {
  EXPECT_EQ(absl::StrCat(Vec()), "<0, 0>");
  EXPECT_EQ(absl::StrCat(Vec{-3, 7}), "<-3, 7>");
  EXPECT_EQ(absl::StrCat(Vec{1.125, -3.75}), "<1.125, -3.75>");
  EXPECT_EQ(absl::StrCat(Vec{kNan, kInfinity}), "<nan, inf>");
}

TEST(VecTest, SupportsAbslHash) {
  EXPECT_TRUE(absl::VerifyTypeImplementsAbslHashCorrectly({
      Vec(),
      Vec{0, 1},
      Vec{1, 0},
      Vec{1, 2},
      Vec{2, 1},
      Vec{-2, 1},
      Vec{kInfinity, kInfinity},
      Vec{kInfinity, -kInfinity},
  }));
}

TEST(VecTest, Equality) {
  EXPECT_EQ((Vec{1, 2}), (Vec{1, 2}));
  EXPECT_EQ((Vec{-.4, 17}), (Vec{-.4, 17}));

  EXPECT_NE((Vec{1, 2}), (Vec{1, 5}));
  EXPECT_NE((Vec{3, 2}), (Vec{.7, 2}));
  EXPECT_NE((Vec{-4, .3}), (Vec{.5, 12}));
}

TEST(VecTest, EqMatcher) {
  EXPECT_THAT((Vec{1, 2}), VecEq({1, 2}));
  EXPECT_THAT((Vec{3, 4}), Not(VecEq({3, 5})));
  EXPECT_THAT((Vec{5, 6}), Not(VecEq({4, 6})));

  // VecEq delegates to FloatEq, which uses a tolerance of 4 ULP.
  constexpr float kEps = std::numeric_limits<float>::epsilon();
  EXPECT_THAT((Vec{1, 1}), VecEq({1 + kEps, 1 - kEps}));
}

TEST(VecTest, NearMatcher) {
  EXPECT_THAT((Vec{1, 2}), VecNear({1.05, 1.95}, .1));
  EXPECT_THAT((Vec{3, 4}), Not(VecNear({3, 5}, .5)));
  EXPECT_THAT((Vec{5, 6}), Not(VecNear({4, 6}, .5)));
}

TEST(VecTest, FromDirectionAndMagnitude) {
  EXPECT_THAT(Vec::FromDirectionAndMagnitude(Angle::Degrees(0), 5),
              VecEq({5, 0}));
  EXPECT_THAT(Vec::FromDirectionAndMagnitude(Angle::Degrees(90), 5),
              VecNear({0, 5}, .0001));
  EXPECT_THAT(Vec::FromDirectionAndMagnitude(Angle::Degrees(180), 5),
              VecNear({-5, 0}, .0001));
  EXPECT_THAT(Vec::FromDirectionAndMagnitude(Angle::Degrees(90), -5),
              VecNear({0, -5}, .0001));
  EXPECT_THAT(Vec::FromDirectionAndMagnitude(Angle::Degrees(360), 5),
              VecNear({5, 0}, .0001));
  EXPECT_THAT(Vec::FromDirectionAndMagnitude(Angle::Degrees(45), std::sqrt(50)),
              VecEq({5, 5}));
  EXPECT_THAT(
      Vec::FromDirectionAndMagnitude(Angle::Degrees(135), std::sqrt(50)),
      VecEq({-5, 5}));
  EXPECT_THAT(
      Vec::FromDirectionAndMagnitude(Angle::Degrees(225), std::sqrt(50)),
      VecEq({-5, -5}));
  EXPECT_THAT(
      Vec::FromDirectionAndMagnitude(Angle::Degrees(315), std::sqrt(50)),
      VecEq({5, -5}));
}

TEST(VecTest, UnitVecWithDirection) {
  const float half_sqrt2 = 0.5 * std::sqrt(2);
  EXPECT_THAT(Vec::UnitVecWithDirection(Angle::Degrees(0)), VecEq({1, 0}));
  EXPECT_THAT(Vec::UnitVecWithDirection(Angle::Degrees(90)),
              VecNear({0, 1}, .0001));
  EXPECT_THAT(Vec::UnitVecWithDirection(Angle::Degrees(180)),
              VecNear({-1, 0}, .0001));
  EXPECT_THAT(Vec::UnitVecWithDirection(Angle::Degrees(360)),
              VecNear({1, 0}, .0001));
  EXPECT_THAT(Vec::UnitVecWithDirection(Angle::Degrees(45)),
              VecNear({half_sqrt2, half_sqrt2}, .0001));
  EXPECT_THAT(Vec::UnitVecWithDirection(Angle::Degrees(135)),
              VecEq({-half_sqrt2, half_sqrt2}));
  EXPECT_THAT(Vec::UnitVecWithDirection(Angle::Degrees(225)),
              VecEq({-half_sqrt2, -half_sqrt2}));
  EXPECT_THAT(Vec::UnitVecWithDirection(Angle::Degrees(315)),
              VecEq({half_sqrt2, -half_sqrt2}));
}

void FromDirectionAndMagnitudeProperties(Angle direction, float magnitude) {
  Vec unit = Vec::UnitVecWithDirection(direction);
  EXPECT_FLOAT_EQ(unit.Magnitude(), 1.f)
      << "Where direction is: " << testing::PrintToString(direction)
      << "\nAnd unit is: " << testing::PrintToString(unit);
  EXPECT_THAT(unit.Direction(), NormalizedAngleNear(direction, 0.00001f))
      << "Where unit is: " << testing::PrintToString(unit);
  EXPECT_FLOAT_EQ(unit.Orthogonal().Magnitude(), 1.f);
  EXPECT_EQ(Vec::DotProduct(unit, unit.Orthogonal()), 0.f);

  Vec scaled = Vec::FromDirectionAndMagnitude(direction, magnitude);
  EXPECT_EQ(scaled, magnitude * unit);
  if (std::abs(magnitude) >= 1e-30f && std::abs(magnitude) <= 1e30f) {
    EXPECT_FLOAT_EQ(scaled.Magnitude(), std::abs(magnitude))
        << "Where direction is: " << testing::PrintToString(direction)
        << "\nAnd magnitude is: " << magnitude;
  }
}
FUZZ_TEST(VecTest, FromDirectionAndMagnitudeProperties)
    .WithDomains(NormalizedAngle(), fuzztest::Finite<float>());

TEST(VecTest, Magnitude) {
  EXPECT_FLOAT_EQ((Vec{1, 1}).Magnitude(), std::sqrt(2));
  EXPECT_FLOAT_EQ((Vec{-3, 4}).Magnitude(), 5);
  EXPECT_FLOAT_EQ((Vec{0, 0}).Magnitude(), 0);
  EXPECT_FLOAT_EQ((Vec{0, 17}).Magnitude(), 17);
}

TEST(VecTest, MagnitudeSquared) {
  EXPECT_FLOAT_EQ((Vec{1, 1}).MagnitudeSquared(), 2);
  EXPECT_FLOAT_EQ((Vec{3, -4}).MagnitudeSquared(), 25);
  EXPECT_FLOAT_EQ((Vec{0, 0}).MagnitudeSquared(), 0);
  EXPECT_FLOAT_EQ((Vec{15, 0}).MagnitudeSquared(), 225);
}

TEST(VecTest, Direction) {
  EXPECT_FLOAT_EQ((Vec{5, 0}).Direction().ValueInDegrees(), 0);
  EXPECT_FLOAT_EQ((Vec{0, 5}).Direction().ValueInDegrees(), 90);
  EXPECT_FLOAT_EQ((Vec{-5, 0}).Direction().ValueInDegrees(), 180);
  EXPECT_FLOAT_EQ((Vec{0, -5}).Direction().ValueInDegrees(), -90);
  EXPECT_FLOAT_EQ((Vec{5, 5}).Direction().ValueInDegrees(), 45);
  EXPECT_FLOAT_EQ((Vec{-5, 5}).Direction().ValueInDegrees(), 135);
  EXPECT_FLOAT_EQ((Vec{-5, -5}).Direction().ValueInDegrees(), -135);
  EXPECT_FLOAT_EQ((Vec{5, -5}).Direction().ValueInDegrees(), -45);

  // Handle the zero vector the same way that std::atan2 does:
  EXPECT_THAT((Vec{+0.f, +0.f}).Direction(), AngleEq(Angle()));
  EXPECT_THAT((Vec{+0.f, -0.f}).Direction(), AngleEq(Angle()));
  EXPECT_THAT((Vec{-0.f, +0.f}).Direction(), AngleEq(kHalfTurn));
  EXPECT_THAT((Vec{-0.f, -0.f}).Direction(), AngleEq(-kHalfTurn));
}

TEST(VecTest, Orthogonal) {
  EXPECT_THAT((Vec{3, 1}).Orthogonal(), VecEq({-1, 3}));
  EXPECT_THAT((Vec{-3, 1}).Orthogonal(), VecEq({-1, -3}));
  EXPECT_THAT((Vec{-3, -1}).Orthogonal(), VecEq({1, -3}));
  EXPECT_THAT((Vec{3, -1}).Orthogonal(), VecEq({1, 3}));
}

TEST(VecTest, AsUnitVec) {
  EXPECT_THAT((Vec{4, 0}).AsUnitVec(), VecEq({1, 0}));
  EXPECT_THAT((Vec{0, 4}).AsUnitVec(), VecEq({0, 1}));
  EXPECT_THAT((Vec{-4, 0}).AsUnitVec(), VecEq({-1, 0}));
  EXPECT_THAT((Vec{0, -4}).AsUnitVec(), VecEq({0, -1}));
  EXPECT_THAT((Vec{4, 4}).AsUnitVec(), VecEq({std::sqrt(.5f), std::sqrt(.5f)}));
  EXPECT_THAT((Vec{-4, 4}).AsUnitVec(),
              VecEq({-std::sqrt(.5f), std::sqrt(.5f)}));
  EXPECT_THAT((Vec{-4, -4}).AsUnitVec(),
              VecEq({-std::sqrt(.5f), -std::sqrt(.5f)}));
  EXPECT_THAT((Vec{4, -4}).AsUnitVec(),
              VecEq({std::sqrt(.5f), -std::sqrt(.5f)}));

  // Handle NaN vectors:
  EXPECT_THAT((Vec{0, kNan}).AsUnitVec(), FieldsAre(IsNan(), IsNan()));
  EXPECT_THAT((Vec{kNan, 0}).AsUnitVec(), FieldsAre(IsNan(), IsNan()));
  EXPECT_THAT((Vec{kNan, kNan}).AsUnitVec(), FieldsAre(IsNan(), IsNan()));

  // Do the right thing for infinite vectors:
  EXPECT_THAT((Vec{4, kInfinity}).AsUnitVec(), VecEq({0, 1}));
  EXPECT_THAT((Vec{-4, kInfinity}).AsUnitVec(), VecEq({0, 1}));
  EXPECT_THAT((Vec{4, -kInfinity}).AsUnitVec(), VecEq({0, -1}));
  EXPECT_THAT((Vec{-4, -kInfinity}).AsUnitVec(), VecEq({0, -1}));
  EXPECT_THAT((Vec{kInfinity, 4}).AsUnitVec(), VecEq({1, 0}));
  EXPECT_THAT((Vec{kInfinity, -4}).AsUnitVec(), VecEq({1, 0}));
  EXPECT_THAT((Vec{-kInfinity, 4}).AsUnitVec(), VecEq({-1, 0}));
  EXPECT_THAT((Vec{-kInfinity, -4}).AsUnitVec(), VecEq({-1, 0}));
  EXPECT_THAT((Vec{kInfinity, kInfinity}).AsUnitVec(),
              VecEq(Vec::UnitVecWithDirection(Angle::Degrees(45))));
  EXPECT_THAT((Vec{-kInfinity, kInfinity}).AsUnitVec(),
              VecEq(Vec::UnitVecWithDirection(Angle::Degrees(135))));
  EXPECT_THAT((Vec{-kInfinity, -kInfinity}).AsUnitVec(),
              VecEq(Vec::UnitVecWithDirection(Angle::Degrees(-135))));
  EXPECT_THAT((Vec{kInfinity, -kInfinity}).AsUnitVec(),
              VecEq(Vec::UnitVecWithDirection(Angle::Degrees(-45))));

  // Special cases for the zero vector, to maintain equivalence with
  // Vec::UnitVecWithDirection(v.Direction()):
  EXPECT_THAT((Vec{+0.f, 0.f}).AsUnitVec(), VecEq({1, 0}));
  EXPECT_THAT((Vec{-0.f, 0.f}).AsUnitVec(), VecEq({-1, 0}));

  // Avoid overflow:
  EXPECT_THAT((Vec{kFloatMax, kFloatMax}).AsUnitVec(),
              VecEq(Vec::UnitVecWithDirection(Angle::Degrees(45))));

  // Avoid underflow:
  EXPECT_THAT((Vec{kFloatMin, kFloatMin}).AsUnitVec(),
              VecEq(Vec::UnitVecWithDirection(Angle::Degrees(45))));
}

void SingleVecProperties(Vec vec) {
  EXPECT_THAT((Vec{kNan, vec.y}).Direction(), IsNanAngle());
  EXPECT_THAT((Vec{vec.x, kNan}).Direction(), IsNanAngle());

  if (std::isnan(vec.x) || std::isnan(vec.y)) {
    return;
  }

  EXPECT_FLOAT_EQ(vec.MagnitudeSquared(), vec.Magnitude() * vec.Magnitude())
      << "Where vec.Magnitude() is: " << vec.Magnitude();
  EXPECT_THAT(vec.Direction(), AllOf(Ge(-kHalfTurn), Le(kHalfTurn)))
      << "Where vec is: " << testing::PrintToString(vec);
  EXPECT_EQ(std::copysign(1.f, vec.Direction().ValueInRadians()),
            std::copysign(1.f, vec.y))
      << "Where vec is: " << testing::PrintToString(vec)
      << "\nAnd vec.Direction() is: "
      << testing::PrintToString(vec.Direction());

  Vec unit = vec.AsUnitVec();
  EXPECT_FLOAT_EQ(unit.Magnitude(), 1.f)
      << "Where vec is: " << testing::PrintToString(vec)
      << "\nAnd vec.AsUnitVec() is: " << testing::PrintToString(unit);
  // Subnormal vectors get scaled up by 2^20 before conversion, and there's
  // some room for error due to floating-point quantization.
  EXPECT_THAT(unit.Direction(), AngleNear(vec.Direction(), 1e-6f))
      << "Where vec is: " << testing::PrintToString(vec)
      << "\nAnd vec.AsUnitVec() is: " << testing::PrintToString(unit)
      << "\nDifference in radians: "
      << testing::PrintToString(
             (unit.Direction() - vec.Direction()).ValueInRadians());

  Vec ortho = vec.Orthogonal();
  EXPECT_EQ(ortho.Magnitude(), vec.Magnitude());
  EXPECT_EQ(ortho.Orthogonal(), -vec);
  if (std::isfinite(vec.x) && std::isfinite(vec.y) &&
      std::isfinite(vec.x * vec.y)) {
    EXPECT_EQ(Vec::DotProduct(vec, ortho), 0.f);
    EXPECT_EQ(Vec::Determinant(vec, ortho), vec.MagnitudeSquared());
  }
}
FUZZ_TEST(VecTest, SingleVecProperties).WithDomains(ArbitraryVec());

TEST(VecTest, DotProduct) {
  Vec a{3, 0};
  Vec b{-1, 4};
  Vec c{2, .5};
  Vec d{6, 6};

  EXPECT_FLOAT_EQ(Vec::DotProduct(a, b), -3);
  EXPECT_FLOAT_EQ(Vec::DotProduct(a, c), 6);
  EXPECT_FLOAT_EQ(Vec::DotProduct(a, d), 18);
  EXPECT_FLOAT_EQ(Vec::DotProduct(b, c), 0);
  EXPECT_FLOAT_EQ(Vec::DotProduct(b, d), 18);
  EXPECT_FLOAT_EQ(Vec::DotProduct(c, d), 15);
}

TEST(VecTest, Determinant) {
  Vec a{3, 0};
  Vec b{-1, 4};
  Vec c{2, .5};

  EXPECT_FLOAT_EQ(Vec::Determinant(a, b), 12);
  EXPECT_FLOAT_EQ(Vec::Determinant(a, c), 1.5);
  EXPECT_FLOAT_EQ(Vec::Determinant(b, a), -12);
  EXPECT_FLOAT_EQ(Vec::Determinant(b, c), -8.5);
  EXPECT_FLOAT_EQ(Vec::Determinant(c, a), -1.5);
  EXPECT_FLOAT_EQ(Vec::Determinant(c, b), 8.5);
}

TEST(VecTest, AbsoluteAngleBetween) {
  EXPECT_FLOAT_EQ(
      Vec::AbsoluteAngleBetween(Vec{5, 0}, Vec{5, 0}).ValueInDegrees(), 0);
  EXPECT_FLOAT_EQ(
      Vec::AbsoluteAngleBetween(Vec{5, 0}, Vec{0, 5}).ValueInDegrees(), 90);
  EXPECT_FLOAT_EQ(
      Vec::AbsoluteAngleBetween(Vec{-5, 0}, Vec{5, 0}).ValueInDegrees(), 180);
  EXPECT_FLOAT_EQ(
      Vec::AbsoluteAngleBetween(Vec{5, 0}, Vec{5, 5}).ValueInDegrees(), 45);
  EXPECT_FLOAT_EQ(
      Vec::AbsoluteAngleBetween(Vec{5, 0}, Vec{-5, 5}).ValueInDegrees(), 135);
  EXPECT_FLOAT_EQ(
      Vec::AbsoluteAngleBetween(Vec{5, 0}, Vec{-5, -5}).ValueInDegrees(), 135);
}

TEST(VecTest, SignedAngleBetween) {
  EXPECT_FLOAT_EQ(
      Vec::SignedAngleBetween(Vec{5, 0}, Vec{5, 0}).ValueInDegrees(), 0);
  EXPECT_FLOAT_EQ(
      Vec::SignedAngleBetween(Vec{5, 0}, Vec{0, 5}).ValueInDegrees(), 90);
  EXPECT_FLOAT_EQ(
      Vec::SignedAngleBetween(Vec{-5, 0}, Vec{5, 0}).ValueInDegrees(), 180);
  EXPECT_FLOAT_EQ(
      Vec::SignedAngleBetween(Vec{5, 0}, Vec{5, 5}).ValueInDegrees(), 45);
  EXPECT_FLOAT_EQ(
      Vec::SignedAngleBetween(Vec{5, 0}, Vec{-5, 5}).ValueInDegrees(), 135);
  EXPECT_FLOAT_EQ(
      Vec::SignedAngleBetween(Vec{5, 0}, Vec{-5, -5}).ValueInDegrees(), -135);
}

void VecPairProperties(Vec a, Vec b) {
  EXPECT_THAT(Vec::AbsoluteAngleBetween({kNan, a.y}, b), IsNanAngle());
  EXPECT_THAT(Vec::AbsoluteAngleBetween({a.x, kNan}, b), IsNanAngle());
  EXPECT_THAT(Vec::AbsoluteAngleBetween(a, {kNan, b.y}), IsNanAngle());
  EXPECT_THAT(Vec::AbsoluteAngleBetween(a, {b.x, kNan}), IsNanAngle());

  EXPECT_THAT(Vec::SignedAngleBetween({kNan, a.y}, b), IsNanAngle());
  EXPECT_THAT(Vec::SignedAngleBetween({a.x, kNan}, b), IsNanAngle());
  EXPECT_THAT(Vec::SignedAngleBetween(a, {kNan, b.y}), IsNanAngle());
  EXPECT_THAT(Vec::SignedAngleBetween(a, {b.x, kNan}), IsNanAngle());

  if (std::isnan(a.x) || std::isnan(a.y) || std::isnan(b.x) ||
      std::isnan(b.y)) {
    return;
  }

  Angle abs_ab = Vec::AbsoluteAngleBetween(a, b);
  Angle abs_ba = Vec::AbsoluteAngleBetween(b, a);
  EXPECT_THAT(abs_ab, AllOf(Ge(Angle()), Le(kHalfTurn)))
      << "Where a is: " << testing::PrintToString(a)
      << "\n  And b is: " << testing::PrintToString(b);
  EXPECT_THAT(abs_ab, AngleEq(abs_ba));
  // Test that the claimed equivalence in the doc comment for
  // AbsoluteAngleBetween is valid.
  EXPECT_THAT(
      abs_ab,
      AngleNear(Abs((b.Direction() - a.Direction()).NormalizedAboutZero()),
                0.001f))
      << "Where a is: " << testing::PrintToString(a)
      << "\n  And b is: " << testing::PrintToString(b);

  Angle signed_ab = Vec::SignedAngleBetween(a, b);
  Angle signed_ba = Vec::SignedAngleBetween(b, a);
  EXPECT_THAT(signed_ab, AllOf(Gt(-kHalfTurn), Le(kHalfTurn)))
      << "Where a is: " << testing::PrintToString(a)
      << "\nAnd b is: " << testing::PrintToString(b);
  EXPECT_THAT(
      signed_ab,
      NormalizedAngleNear((b.Direction() - a.Direction()).NormalizedAboutZero(),
                          0.001f))
      << "Where a is: " << testing::PrintToString(a)
      << "\nAnd b is: " << testing::PrintToString(b);
  EXPECT_THAT(Abs(signed_ab), AngleNear(abs_ab, 0.001f));
  EXPECT_THAT(signed_ab + signed_ba, NormalizedAngleNear(Angle(), 0.002f));

  float dot_ab = Vec::DotProduct(a, b);
  float dot_ba = Vec::DotProduct(b, a);
  if (!std::isnan(dot_ab)) {
    EXPECT_EQ(dot_ab, dot_ba);
  }
  float det_ab = Vec::Determinant(a, b);
  float det_ba = Vec::Determinant(b, a);
  if (!std::isnan(det_ab)) {
    EXPECT_EQ(det_ab, -det_ba);
  }
}
FUZZ_TEST(VecTest, VecPairProperties)
    .WithDomains(ArbitraryVec(), ArbitraryVec());

TEST(VecTest, Addition) {
  Vec a{3, 0};
  Vec b{-1, .3};
  Vec c{2.7, 4};

  EXPECT_THAT(a + b, VecEq({2, .3}));
  EXPECT_THAT(a + c, VecEq({5.7, 4}));
  EXPECT_THAT(b + c, VecEq({1.7, 4.3}));
}

TEST(VecTest, Subtraction) {
  Vec a{0, -2};
  Vec b{.5, 19};
  Vec c{1.1, -3.4};

  EXPECT_THAT(a - b, VecEq({-.5, -21}));
  EXPECT_THAT(a - c, VecEq({-1.1, 1.4}));
  EXPECT_THAT(b - c, VecEq({-.6, 22.4}));
}

TEST(VecTest, Negation) {
  Vec a{0, -2};
  Vec b{.5, 19};
  Vec c{1.1, -3.4};

  EXPECT_THAT(-a, VecEq({0, 2}));
  EXPECT_THAT(-b, VecEq({-.5, -19}));
  EXPECT_THAT(-c, VecEq({-1.1, 3.4}));
}

TEST(VecTest, ScalarMultiplication) {
  Vec a{.7, -3};
  Vec b{3, 5};

  EXPECT_THAT(a * 2, VecEq({1.4, -6}));
  EXPECT_THAT(.1 * a, VecEq({.07, -.3}));
  EXPECT_THAT(b * -.3, VecEq({-.9, -1.5}));
  EXPECT_THAT(4 * b, Vec({12, 20}));
}

TEST(VecTest, ScalarDivision) {
  Vec a{7, .9};
  Vec b{-4.5, -2};

  EXPECT_THAT(a / 2, VecEq({3.5, .45}));
  EXPECT_THAT(a / -.1, VecEq({-70, -9}));
  EXPECT_THAT(b / 5, VecEq({-.9, -.4}));
  EXPECT_THAT(b / .2, VecEq({-22.5, -10}));
}

TEST(VecTest, AddAssign) {
  Vec a{1, 2};
  a += {.x = 3, .y = -1};
  EXPECT_THAT(a, VecEq({4, 1}));
  a += {.x = -.5, .y = 2};
  EXPECT_THAT(a, VecEq({3.5, 3}));
}

TEST(VecTest, SubractAssign) {
  Vec a{1, 2};
  a -= {.x = 3, .y = -1};
  EXPECT_THAT(a, VecEq({-2, 3}));
  a -= {.x = -.5, .y = 2};
  EXPECT_THAT(a, VecEq({-1.5, 1}));
}

TEST(VecTest, ScalarMultiplyAssign) {
  Vec a{1, 2};
  a *= 2;
  EXPECT_THAT(a, VecEq({2, 4}));
  a *= -.4;
  EXPECT_THAT(a, VecEq({-.8, -1.6}));
}

TEST(VecTest, ScalarDivideAssign) {
  Vec a{1, 2};
  a /= 2;
  EXPECT_THAT(a, VecEq({.5, 1}));
  a /= -.4;
  EXPECT_THAT(a, VecEq({-1.25, -2.5}));
}

}  // namespace
}  // namespace ink

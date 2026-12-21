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

#include "ink/geometry/parallelogram.h"

#include <array>
#include <utility>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/point.h"
#include "ink/geometry/rect.h"
#include "ink/geometry/segment.h"
#include "ink/geometry/type_matchers.h"
#include "ink/geometry/vec.h"

namespace ink {
namespace {

TEST(ParallelogramTest, ConstructorsZeroValues) {
  Parallelogram parallelogram_1 =
      Parallelogram::FromCenterAndDimensions({0, 0}, 0, 0);
  EXPECT_THAT(parallelogram_1.Center(), PointEq({0, 0}));
  EXPECT_EQ(parallelogram_1.Width(), 0);
  EXPECT_EQ(parallelogram_1.Height(), 0);
  EXPECT_EQ(parallelogram_1.Rotation(), Angle());
  EXPECT_EQ(parallelogram_1.Skew(), 0);

  Parallelogram parallelogram_2 =
      Parallelogram::FromCenterDimensionsAndRotation({0, 0}, 0, 0,
                                                     Angle::Radians(0));
  EXPECT_THAT(parallelogram_2.Center(), PointEq({0, 0}));
  EXPECT_EQ(parallelogram_2.Width(), 0);
  EXPECT_EQ(parallelogram_2.Height(), 0);
  EXPECT_EQ(parallelogram_2.Rotation(), Angle());
  EXPECT_EQ(parallelogram_2.Skew(), 0);

  Parallelogram parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew({0, 0}, 0, 0,
                                                         Angle::Radians(0), 0);
  EXPECT_THAT(parallelogram_3.Center(), PointEq({0, 0}));
  EXPECT_EQ(parallelogram_3.Width(), 0);
  EXPECT_EQ(parallelogram_3.Height(), 0);
  EXPECT_EQ(parallelogram_3.Rotation(), Angle());
  EXPECT_EQ(parallelogram_3.Skew(), 0);

  Parallelogram parallelogram_4 =
      Parallelogram::FromRect(Rect::FromTwoPoints({0, 0}, {0, 0}));
  EXPECT_THAT(parallelogram_4.Center(), PointEq({0, 0}));
  EXPECT_EQ(parallelogram_4.Width(), 0);
  EXPECT_EQ(parallelogram_4.Height(), 0);
  EXPECT_EQ(parallelogram_4.Rotation(), Angle());
  EXPECT_EQ(parallelogram_4.Skew(), 0);
}

TEST(ParallelogramTest, ConstructorsVariousValues) {
  Parallelogram parallelogram_1 =
      Parallelogram::FromCenterAndDimensions({-4.5f, 0.2f}, 11.6f, -5);
  EXPECT_THAT(parallelogram_1.Center(), PointEq({-4.5f, 0.2f}));
  EXPECT_EQ(parallelogram_1.Width(), 11.6f);
  EXPECT_EQ(parallelogram_1.Height(), -5);
  EXPECT_EQ(parallelogram_1.Rotation(), Angle());
  EXPECT_EQ(parallelogram_1.Skew(), 0);

  Parallelogram parallelogram_2 =
      Parallelogram::FromCenterDimensionsAndRotation({-4.5f, 0.2f}, 11.6f, -5,
                                                     Angle::Radians(-.5f));
  EXPECT_THAT(parallelogram_2.Center(), PointEq({-4.5f, 0.2f}));
  EXPECT_EQ(parallelogram_2.Width(), 11.6f);
  EXPECT_EQ(parallelogram_2.Height(), -5);
  EXPECT_EQ(parallelogram_2.Rotation(), Angle::Radians(-.5f) + kFullTurn);
  EXPECT_EQ(parallelogram_2.Skew(), 0);

  Parallelogram parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-4.5f, 0.2f}, 11.6f, -5, Angle::Radians(-.5f), -8.4f);
  EXPECT_THAT(parallelogram_3.Center(), PointEq({-4.5f, 0.2f}));
  EXPECT_EQ(parallelogram_3.Width(), 11.6f);
  EXPECT_EQ(parallelogram_3.Height(), -5);
  EXPECT_EQ(parallelogram_3.Rotation(), Angle::Radians(-.5f) + kFullTurn);
  EXPECT_EQ(parallelogram_3.Skew(), -8.4f);

  Parallelogram parallelogram_4 = Parallelogram::FromRect(
      Rect::FromCenterAndDimensions({-4.5f, 0.2f}, 11.6f, 5));
  EXPECT_THAT(parallelogram_4.Center(), PointEq({-4.5f, 0.2f}));
  EXPECT_EQ(parallelogram_4.Width(), 11.6f);
  EXPECT_EQ(parallelogram_4.Height(), 5);
  EXPECT_EQ(parallelogram_4.Rotation(), Angle());
  EXPECT_EQ(parallelogram_4.Skew(), 0);
}

TEST(ParallelogramTest, ConstructorsNegativeWidth) {
  Parallelogram parallelogram_1 =
      Parallelogram::FromCenterAndDimensions({-4.5f, 0.2f}, -11.6f, -5);
  EXPECT_THAT(parallelogram_1.Center(), PointEq({-4.5f, 0.2f}));
  EXPECT_EQ(parallelogram_1.Width(), 11.6f);
  EXPECT_EQ(parallelogram_1.Height(), 5);
  EXPECT_EQ(parallelogram_1.Rotation(), kHalfTurn);
  EXPECT_EQ(parallelogram_1.Skew(), 0);

  Parallelogram parallelogram_2 =
      Parallelogram::FromCenterDimensionsAndRotation({-4.5f, 0.2f}, -11.6f, -5,
                                                     Angle::Radians(1.0f));
  EXPECT_THAT(parallelogram_2.Center(), PointEq({-4.5f, 0.2f}));
  EXPECT_EQ(parallelogram_2.Width(), 11.6f);
  EXPECT_EQ(parallelogram_2.Height(), 5);
  EXPECT_EQ(parallelogram_2.Rotation(), Angle::Radians(1.0f) + kHalfTurn);
  EXPECT_EQ(parallelogram_2.Skew(), 0);

  Parallelogram parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-4.5f, 0.2f}, -11.6f, -5, Angle::Radians(1.0f), -8.4f);
  EXPECT_THAT(parallelogram_3.Center(), PointEq({-4.5f, 0.2f}));
  EXPECT_EQ(parallelogram_3.Width(), 11.6f);
  EXPECT_EQ(parallelogram_3.Height(), 5);
  EXPECT_EQ(parallelogram_3.Rotation(), Angle::Radians(1.0f) + kHalfTurn);
  EXPECT_EQ(parallelogram_3.Skew(), -8.4f);
}

TEST(ParallelogramTest, GettersGetVariousValues) {
  Parallelogram parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {0.0f, 0.0f}, 0.0f, 0.0f, Angle::Radians(0.0f), 0.0f);
  EXPECT_THAT(parallelogram_1.Center(), PointEq({0, 0}));
  EXPECT_EQ(parallelogram_1.Width(), 0);
  EXPECT_EQ(parallelogram_1.Height(), 0);
  EXPECT_EQ(parallelogram_1.Rotation(), Angle());
  EXPECT_EQ(parallelogram_1.Skew(), 0);

  Parallelogram parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {2.5f, 4.5f}, 2.4f, 3.6f, Angle::Radians(1.2f), 4.8f);
  EXPECT_THAT(parallelogram_2.Center(), PointEq({2.5f, 4.5f}));
  EXPECT_EQ(parallelogram_2.Width(), 2.4f);
  EXPECT_EQ(parallelogram_2.Height(), 3.6f);
  EXPECT_EQ(parallelogram_2.Rotation(), Angle::Radians(1.2f));
  EXPECT_EQ(parallelogram_2.Skew(), 4.8f);

  Parallelogram parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-2.5f, -4.5f}, 2.4f, -3.6f, Angle::Radians(-1.2f), -4.8f);
  EXPECT_THAT(parallelogram_3.Center(), PointEq({-2.5f, -4.5f}));
  EXPECT_EQ(parallelogram_3.Width(), 2.4f);
  EXPECT_EQ(parallelogram_3.Height(), -3.6f);
  EXPECT_EQ(parallelogram_3.Rotation(), Angle::Radians(-1.2f) + kFullTurn);
  EXPECT_EQ(parallelogram_3.Skew(), -4.8f);
}

TEST(ParallelogramTest, SettersSetLargerValue) {
  Parallelogram parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_1.SetCenter({45.0f, 55.0f});
  EXPECT_THAT(parallelogram_1.Center(), PointEq({45.0f, 55.0f}));

  Parallelogram parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_2.SetWidth(6.0f);
  EXPECT_FLOAT_EQ(parallelogram_2.Width(), 6.0f);

  Parallelogram parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_3.SetHeight(7.0f);
  EXPECT_FLOAT_EQ(parallelogram_3.Height(), 7.0f);

  Parallelogram parallelogram_4 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_4.SetRotation(Angle::Radians(1.0f));
  EXPECT_EQ(parallelogram_4.Rotation(), Angle::Radians(1.0f));

  Parallelogram parallelogram_5 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_5.SetSkew(17.0f);
  EXPECT_FLOAT_EQ(parallelogram_5.Skew(), 17.0f);
}

TEST(ParallelogramTest, SettersSetSmallerValue) {
  Parallelogram parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_1.SetCenter({1.2f, 2.1f});
  EXPECT_THAT(parallelogram_1.Center(), PointEq({1.2f, 2.1f}));

  Parallelogram parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_2.SetWidth(0.3f);
  EXPECT_FLOAT_EQ(parallelogram_2.Width(), 0.3f);

  Parallelogram parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_3.SetHeight(1.8f);
  EXPECT_FLOAT_EQ(parallelogram_3.Height(), 1.8f);

  Parallelogram parallelogram_4 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_4.SetRotation(Angle::Radians(0.3f));
  EXPECT_EQ(parallelogram_4.Rotation(), Angle::Radians(0.3f));

  Parallelogram parallelogram_5 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_5.SetSkew(0.9f);
  EXPECT_FLOAT_EQ(parallelogram_5.Skew(), 0.9f);
}

TEST(ParallelogramTest, SettersSetZeroValue) {
  Parallelogram parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_1.SetCenter({0.0f, 0.0f});
  EXPECT_THAT(parallelogram_1.Center(), PointEq({0.0f, 0.0f}));

  Parallelogram parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_2.SetWidth(0.0f);
  EXPECT_FLOAT_EQ(parallelogram_2.Width(), 0.0f);

  Parallelogram parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_3.SetHeight(0.0f);
  EXPECT_FLOAT_EQ(parallelogram_3.Height(), 0.0f);

  Parallelogram parallelogram_4 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_4.SetRotation(Angle::Radians(0.0f));
  EXPECT_EQ(parallelogram_4.Rotation(), Angle::Radians(0.0f));

  Parallelogram parallelogram_5 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_5.SetSkew(0.0f);
  EXPECT_FLOAT_EQ(parallelogram_5.Skew(), 0.0f);
}

TEST(ParallelogramTest, SettersSetNegativeValue) {
  Parallelogram parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_1.SetCenter({-45.0f, -55.0f});
  EXPECT_THAT(parallelogram_1.Center(), PointEq({-45.0f, -55.0f}));

  Parallelogram parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_2.SetWidth(-6.0f);
  EXPECT_FLOAT_EQ(parallelogram_2.Width(), 6.0f);
  EXPECT_FLOAT_EQ(parallelogram_2.Height(), -4.0f);
  EXPECT_EQ(parallelogram_2.Rotation(), Angle::Radians(2.0f) + kHalfTurn);

  Parallelogram parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_3.SetHeight(-7.0f);
  EXPECT_FLOAT_EQ(parallelogram_3.Height(), -7.0f);

  Parallelogram parallelogram_4 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_4.SetRotation(Angle::Radians(-1.0f));
  EXPECT_EQ(parallelogram_4.Rotation(), Angle::Radians(-1.0f) + kFullTurn);

  Parallelogram parallelogram_5 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  parallelogram_5.SetSkew(-17.0f);
  EXPECT_FLOAT_EQ(parallelogram_5.Skew(), -17.0f);
}

TEST(ParallelogramTest, OperatorsEquivalence) {
  Parallelogram parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  Parallelogram parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), 3.0f);
  EXPECT_EQ(parallelogram_1, parallelogram_2);

  Parallelogram parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {0.0f, 0.0f}, 0.0f, 0.0f, Angle::Radians(0.0f), 0.0f);
  Parallelogram parallelogram_4 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {0.0f, 0.0f}, 0.0f, 0.0f, Angle::Radians(0.0f), 0.0f);
  EXPECT_EQ(parallelogram_3, parallelogram_4);

  Parallelogram parallelogram_5 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-4.5f, -0.2f}, 11.6f, -5, Angle::Radians(-.5f), -8.4f);
  Parallelogram parallelogram_6 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-4.5f, -0.2f}, 11.6f, -5, Angle::Radians(-.5f), -8.4f);
  EXPECT_EQ(parallelogram_5, parallelogram_6);

  EXPECT_NE(parallelogram_1, parallelogram_3);
  EXPECT_NE(parallelogram_1, parallelogram_5);
  EXPECT_NE(parallelogram_3, parallelogram_5);
}

TEST(ParallelogramTest, SemiAxesOnVariousParallelograms) {
  Parallelogram parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(1.0f), 3.0f);
  std::pair<Vec, Vec> semi_axes_1 = parallelogram_1.SemiAxes();
  EXPECT_THAT(semi_axes_1.first, VecEq(Vec{0.540302305868f, 0.841470984808f}));
  EXPECT_THAT(semi_axes_1.second, VecEq(Vec{1.55887186559f, 6.12943052058f}));
}

TEST(ParallelogramTest, SemiAxesOnSegmentLikeParallelogram) {
  Parallelogram parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 0.0f, 4.0f, Angle::Radians(1.0f), 3.0f);
  std::pair<Vec, Vec> semi_axes_1 = parallelogram_1.SemiAxes();
  EXPECT_THAT(semi_axes_1.first, VecEq(Vec{0.0f, 0.0f}));
  EXPECT_THAT(semi_axes_1.second, VecEq(Vec{1.55887186559f, 6.12943052058f}));

  Parallelogram parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 0.0f, Angle::Radians(1.0f), 3.0f);
  std::pair<Vec, Vec> semi_axes_2 = parallelogram_2.SemiAxes();
  EXPECT_THAT(semi_axes_2.first, VecEq(Vec{0.540302305868f, 0.841470984808f}));
  EXPECT_THAT(semi_axes_2.second, VecEq(Vec{0.0f, 0.0f}));
}

TEST(ParallelogramTest, SemiAxesOnPointLikeParallelogram) {
  Parallelogram parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 0.0f, 0.0f, Angle::Radians(1.0f), 3.0f);
  std::pair<Vec, Vec> semi_axes_1 = parallelogram_1.SemiAxes();
  EXPECT_THAT(semi_axes_1.first, VecEq(Vec{0.0f, 0.0f}));
  EXPECT_THAT(semi_axes_1.second, VecEq(Vec{0.0f, 0.0f}));
}

TEST(ParallelogramTest, SemiAxesRecomputesWhenParallelogramIsChanged) {
  Parallelogram parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {4.0f, 5.0f}, 2.0f, 4.0f, Angle::Radians(1.0f), 3.0f);
  parallelogram_1.SetRotation(Angle::Radians(3.0f));
  std::pair<Vec, Vec> semi_axes_1 = parallelogram_1.SemiAxes();
  EXPECT_THAT(semi_axes_1.first, VecEq(Vec{-0.9899924966f, 0.14112000806f}));
  EXPECT_THAT(semi_axes_1.second, VecEq(Vec{-6.22219499572f, -1.13326494484f}));
}

TEST(ParallelogramTest, IsRectangularOnVariousParallelograms) {
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {4.0f, 25.0f}, 10.0f, 15.0f, Angle::Radians(2.0f), 3.0f)
                   .IsRectangular());
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {40.0f, -25.0f}, 2.0f, 4.0f, Angle::Radians(2.0f), -0.05f)
                   .IsRectangular());
  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {40.0f, 25.0f}, -2.0f, 10.0f, Angle::Radians(2.0f), 0.0f)
                  .IsRectangular());
}

TEST(ParallelogramTest, IsRectangularOnLineLikeParallelograms) {
  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {0.0f, 0.0f}, 25.0f, 0.0f, Angle::Radians(0.0f), 0.0f)
                  .IsRectangular());

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {40.0f, -25.5f}, 25.0f, 0.0f, Angle::Radians(0.0f), 0)
                  .IsRectangular());

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {40.0f, -25.5f}, 25.0f, 0.0f, Angle::Radians(0.0f), 0.5f)
                   .IsRectangular());

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {0.0f, 0.0f}, 0.0f, 25.0f, Angle::Radians(0.0f), 0.0f)
                  .IsRectangular());

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {40.0f, -25.5f}, 0.0f, 25.0f, Angle::Radians(0.0f), 0)
                  .IsRectangular());

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {40.0f, -25.5f}, 0.0f, 25.0f, Angle::Radians(0.0f), 0.5f)
                   .IsRectangular());
}

TEST(ParallelogramTest, IsRectangularOnPointLikeParallelograms) {
  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {0.0f, 0.0f}, 0.0f, 0.0f, Angle::Radians(0.0f), 0.0f)
                  .IsRectangular());

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {0.0f, 0.0f}, 0.0f, 0.0f, Angle::Radians(0.0f), 2.0f)
                   .IsRectangular());

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {40.0f, -25.5f}, 0.0f, 0.0f, Angle::Radians(0.0f), 0)
                  .IsRectangular());

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {40.0f, -25.5f}, 0.0f, 0.0f, Angle::Radians(0.0f), 0.5f)
                   .IsRectangular());
}

TEST(ParallelogramTest, IsAxisAlignedOnNonRectangularParallelograms) {
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {40.0f, 25.0f}, -20.0f, 4.0f, Angle::Radians(0.0f), 3.0f)
                   .IsAxisAligned());

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 5.0f, -3.0f, Angle::Radians(0.0f), -.05f)
                   .IsAxisAligned());
}

TEST(ParallelogramTest, IsAxisAlignedOnNonRightAngleRotatedParallelograms) {
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {40.0f, 25.0f}, -20.0f, 4.0f, Angle::Radians(0.1f), 0.0f)
                   .IsAxisAligned());

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 5.0f, -3.0f, Angle::Radians(-5.0f), 0.0f)
                   .IsAxisAligned());
}

TEST(ParallelogramTest,
     IsAxisAlignedOnRectangularRightAngleRotatedParallelograms) {
  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {40.0f, 25.0f}, -20.0f, 4.0f, Angle::Radians(0.0f), 0.0f)
                  .IsAxisAligned());

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {-40.0f, -25.0f}, 20.0f, 4.0f, kFullTurn, 0.0f)
                  .IsAxisAligned());

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {-40.0f, -25.0f}, 20.0f, 4.0f, kQuarterTurn, 0.0f)
                  .IsAxisAligned());

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {-40.0f, -25.0f}, 20.0f, 4.0f, kQuarterTurn * 30, 0.0f)
                  .IsAxisAligned());
}

TEST(ParallelogramTest, IsAxisAlignedOnLineLikeParallelograms) {
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 30.0f, 0.0f, Angle::Radians(0.1f), -.05f)
                   .IsAxisAligned());

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 30.0f, 0.0f, Angle::Radians(0.1f), 0.0f)
                   .IsAxisAligned());

  // This is considered non-rectangular because it has a non-zero shear factor.
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 30.0f, 0.0f, Angle::Radians(0.0f), 0.1f)
                   .IsAxisAligned());

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {-40.0f, -25.0f}, 30.0f, 0.0f, Angle::Radians(0.0f), 0.0f)
                  .IsAxisAligned());

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 0.0f, 30.0f, Angle::Radians(0.1f), -.05f)
                   .IsAxisAligned());

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 0.0f, 30.0f, Angle::Radians(0.1f), 0.0f)
                   .IsAxisAligned());

  // This is considered non-rectangular because it has a non-zero shear factor.
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 0.0f, 30.0f, Angle::Radians(0.0f), 0.1f)
                   .IsAxisAligned());

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {-40.0f, -25.0f}, 0.0f, 30.0f, Angle::Radians(0.0f), 0.0f)
                  .IsAxisAligned());
}

TEST(ParallelogramTest, IsAxisAlignedOnPointLikeParallelograms) {
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 0.0f, 0.0f, Angle::Radians(0.1f), -.05f)
                   .IsAxisAligned());

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 0.0f, 0.0f, Angle::Radians(0.1f), 0.0f)
                   .IsAxisAligned());

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 0.0f, 0.0f, Angle::Radians(0.0f), 0.1f)
                   .IsAxisAligned());

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {-40.0f, -25.0f}, 0.0f, 0.0f, Angle::Radians(0.0f), 0.0f)
                  .IsAxisAligned());
}

TEST(ParallelogramTest, IsAxisAlignedToleranceDefault) {
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 3.0f, 4.0f, Angle::Radians(11e-6), 0.0f)
                   .IsAxisAligned());

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {-40.0f, -25.0f}, 3.0f, 4.0f, Angle::Radians(10e-6), 0.0f)
                  .IsAxisAligned());
}

TEST(ParallelogramTest, IsAxisAlignedToleranceSet) {
  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {-40.0f, -25.0f}, 3.0f, 4.0f, Angle::Radians(9e-5), 0.0f)
                  .IsAxisAligned(Angle::Radians(1e-4)));

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 3.0f, 4.0f, Angle::Radians(2e-4), 0.0f)
                   .IsAxisAligned(Angle::Radians(1e-4)));

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 3.0f, 4.0f, Angle::Radians(1e-9), 0.0f)
                   .IsAxisAligned(Angle::Radians(0.0f)));

  // A tolerance >= 1/8 turn makes the rotation check always pass.
  for (int i = 0; i < 100; i++) {
    EXPECT_TRUE(
        Parallelogram::FromCenterDimensionsRotationAndSkew(
            {-40.0f, -25.0f}, 3.0f, 4.0f, Angle::Radians(0.05f * i), 0.0f)
            .IsAxisAligned(kFullTurn / 8));
  }
}

TEST(ParallelogramTest, SignedAreaOnVariousParallelograms) {
  EXPECT_FLOAT_EQ(
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 20.0f, 10.0f, Angle::Radians(2.0f), 2.0f)
          .SignedArea(),
      200.0f);

  EXPECT_FLOAT_EQ(
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 2.0f, -50.0f, Angle::Radians(2.0f), 2.0f)
          .SignedArea(),
      -100.0f);

  EXPECT_FLOAT_EQ(Parallelogram::FromCenterDimensionsRotationAndSkew(
                      {-40.0f, -25.0f}, -4.0f, 3.0f, Angle::Radians(2.0f), 2.0f)
                      .SignedArea(),
                  -12.0f);

  EXPECT_FLOAT_EQ(
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, -5.0f, -30.0f, Angle::Radians(2.0f), 2.0f)
          .SignedArea(),
      150.0f);
}

TEST(ParallelogramTest, SignedAreaOnFlatParallelograms) {
  EXPECT_FLOAT_EQ(Parallelogram::FromCenterDimensionsRotationAndSkew(
                      {-40.0f, -25.0f}, 20.0f, 0.0f, Angle::Radians(2.0f), 2.0f)
                      .SignedArea(),
                  0);

  EXPECT_FLOAT_EQ(Parallelogram::FromCenterDimensionsRotationAndSkew(
                      {-40.0f, -25.0f}, 0.0f, 20.0f, Angle::Radians(2.0f), 2.0f)
                      .SignedArea(),
                  0);
}

TEST(ParallelogramTest, SignedAreaOnPointLikeParallelogram) {
  EXPECT_FLOAT_EQ(Parallelogram::FromCenterDimensionsRotationAndSkew(
                      {-40.0f, -25.0f}, 0.0f, 0.0f, Angle::Radians(2.0f), 2.0f)
                      .SignedArea(),
                  0);
}

TEST(ParallelogramTest, AspectRationOnVariousParallelograms) {
  EXPECT_FLOAT_EQ(
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 20.0f, 10.0f, Angle::Radians(2.0f), 2.0f)
          .AspectRatio(),
      2.0f);

  EXPECT_FLOAT_EQ(
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 10.0f, 10.0f, Angle::Radians(2.0f), 2.0f)
          .AspectRatio(),
      1.0f);

  EXPECT_FLOAT_EQ(Parallelogram::FromCenterDimensionsRotationAndSkew(
                      {-40.0f, -25.0f}, 5.0f, 10.0f, Angle::Radians(2.0f), 2.0f)
                      .AspectRatio(),
                  0.5f);

  EXPECT_FLOAT_EQ(Parallelogram::FromCenterDimensionsRotationAndSkew(
                      {-40.0f, -25.0f}, 0.0f, 10.0f, Angle::Radians(2.0f), 2.0f)
                      .AspectRatio(),
                  0.0f);

  EXPECT_FLOAT_EQ(Parallelogram::FromCenterDimensionsRotationAndSkew(
                      {-40.0f, -25.0f}, 2.0f, 0.1f, Angle::Radians(2.0f), 2.0f)
                      .AspectRatio(),
                  20.0f);

  EXPECT_FLOAT_EQ(Parallelogram::FromCenterDimensionsRotationAndSkew(
                      {-40.0f, -25.0f}, 2.0f, -0.1f, Angle::Radians(2.0f), 2.0f)
                      .AspectRatio(),
                  -20.0f);
}

TEST(ParallelogramDeathTest, AspectRatioFailsWithZeroHeight) {
  EXPECT_DEATH_IF_SUPPORTED(
      (Parallelogram::FromCenterDimensionsRotationAndSkew(
           {-40.0f, -25.0f}, 15.0f, 0.0f, Angle::Radians(2.0f), 2.0f)
           .AspectRatio()),
      "height");

  EXPECT_DEATH_IF_SUPPORTED(
      (Parallelogram::FromCenterDimensionsRotationAndSkew(
           {0.0f, 0.0f}, 0.0f, 0.0f, Angle::Radians(0.0f), 0.0f)
           .AspectRatio()),
      "height");
}

TEST(ParallelogramTest, Corners) {
  std::array<Point, 4> test_corners_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 10.0f, 16.0f, kFullTurn, 1.0f)
          .Corners();

  EXPECT_THAT(test_corners_1[0], PointEq({-53.0f, -33.0f}));
  EXPECT_THAT(test_corners_1[1], PointEq({-43.0f, -33.0f}));
  EXPECT_THAT(test_corners_1[2], PointEq({-27.0f, -17.0f}));
  EXPECT_THAT(test_corners_1[3], PointEq({-37.0f, -17.0f}));

  std::array<Point, 4> test_corners_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {0.0f, 0.0f}, 20.0f, 4.0f, kQuarterTurn, 2.0f)
          .Corners();

  EXPECT_THAT(test_corners_2[0], PointEq({2.0f, -14.0f}));
  EXPECT_THAT(test_corners_2[1], PointEq({2.0f, 6.0f}));
  EXPECT_THAT(test_corners_2[2], PointEq({-2.0f, 14.0f}));
  EXPECT_THAT(test_corners_2[3], PointEq({-2.0f, -6.0f}));
}

TEST(ParallelogramTest, GetEdge) {
  Parallelogram test_parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 10.0f, 16.0f, kFullTurn, 1.0f);

  EXPECT_THAT(test_parallelogram_1.GetEdge(0),
              SegmentEq(Segment{{-53.0f, -33.0f}, {-43.0f, -33.0f}}));
  EXPECT_THAT(test_parallelogram_1.GetEdge(1),
              SegmentEq(Segment{{-43.0f, -33.0f}, {-27.0f, -17.0f}}));
  EXPECT_THAT(test_parallelogram_1.GetEdge(2),
              SegmentEq(Segment{{-27.0f, -17.0f}, {-37.0f, -17.0f}}));
  EXPECT_THAT(test_parallelogram_1.GetEdge(3),
              SegmentEq(Segment{{-37.0f, -17.0f}, {-53.0f, -33.0f}}));

  Parallelogram test_parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {0.0f, 0.0f}, 20.0f, 4.0f, kQuarterTurn, 2.0f);

  EXPECT_THAT(test_parallelogram_2.GetEdge(0),
              SegmentEq(Segment{{2.0f, -14.0f}, {2.0f, 6.0f}}));
  EXPECT_THAT(test_parallelogram_2.GetEdge(1),
              SegmentEq(Segment{{2.0f, 6.0f}, {-2.0f, 14.0f}}));
  EXPECT_THAT(test_parallelogram_2.GetEdge(2),
              SegmentEq(Segment{{-2.0f, 14.0f}, {-2.0f, -6.0f}}));
  EXPECT_THAT(test_parallelogram_2.GetEdge(3),
              SegmentEq(Segment{{-2.0f, -6.0f}, {2.0f, -14.0f}}));
}

TEST(ParallelogramDeathTest, GetEdge) {
  EXPECT_DEATH_IF_SUPPORTED(Parallelogram::FromCenterDimensionsRotationAndSkew(
                                {-40.0f, -25.0f}, 10.0f, 16.0f, kFullTurn, 1.0f)
                                .GetEdge(4),
                            "out of bounds");
  EXPECT_DEATH_IF_SUPPORTED(Parallelogram::FromCenterDimensionsRotationAndSkew(
                                {-40.0f, -25.0f}, 10.0f, 16.0f, kFullTurn, 1.0f)
                                .GetEdge(12),
                            "out of bounds");
  EXPECT_DEATH_IF_SUPPORTED(Parallelogram::FromCenterDimensionsRotationAndSkew(
                                {-40.0f, -25.0f}, 10.0f, 16.0f, kFullTurn, 1.0f)
                                .GetEdge(-1),
                            "out of bounds");
}

TEST(ParallelogramTest, JoinForInteriorPointOnUprightParallelogram) {
  // Inside of the Parallelogram.
  Parallelogram test_parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew({10.0f, 10.0f}, 10.0f,
                                                         16.0f, Angle(), 0.0f);
  test_parallelogram_1.Join({12.0f, 14.0f});
  EXPECT_THAT(
      test_parallelogram_1,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {10.0f, 10.0f}, 10.0f, 16.0f, Angle(), 0.0f)));
  // On the edge of the Parallelogram.
  Parallelogram test_parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew({10.0f, 10.0f}, 10.0f,
                                                         16.0f, Angle(), 0.0f);
  test_parallelogram_2.Join({5.0f, 14.0f});
  EXPECT_THAT(
      test_parallelogram_2,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {10.0f, 10.0f}, 10.0f, 16.0f, Angle(), 0.0f)));
  // At the corner of the Parallelogram.
  Parallelogram test_parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew({10.0f, 10.0f}, 10.0f,
                                                         16.0f, Angle(), 0.0f);
  test_parallelogram_3.Join({15.0f, 18.0f});
  EXPECT_THAT(
      test_parallelogram_3,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {10.0f, 10.0f}, 10.0f, 16.0f, Angle(), 0.0f)));
}

TEST(ParallelogramTest, JoinForExteriorPointOnUprightParallelogram) {
  // Below (smaller y value) the Parallelogram.
  Parallelogram test_parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew({10.0f, 10.0f}, 10.0f,
                                                         16.0f, Angle(), 0.0f);
  test_parallelogram_1.Join({7.0f, -2.0f});
  EXPECT_THAT(
      test_parallelogram_1,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {10.0f, 8.0f}, 10.0f, 20.0f, Angle(), 0.0f)));
  // To the Left (smaller x value) of the Parallelogram.
  Parallelogram test_parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew({10.0f, 10.0f}, 10.0f,
                                                         16.0f, Angle(), 0.0f);
  test_parallelogram_2.Join({0.0f, 14.0f});
  EXPECT_THAT(
      test_parallelogram_2,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {7.5f, 10.0f}, 15.0f, 16.0f, Angle(), 0.0f)));
  // Above (larger y value) & to the right (larger x value) of the
  // Parallelogram.
  Parallelogram test_parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew({10.0f, 10.0f}, 10.0f,
                                                         16.0f, Angle(), 0.0f);
  test_parallelogram_3.Join({20.0f, 22.0f});
  EXPECT_THAT(
      test_parallelogram_3,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {12.5f, 12.0f}, 15.0f, 20.0f, Angle(), 0.0f)));
}

TEST(ParallelogramTest, JoinForInteriorPointOnSlantedRotatedParallelogram) {
  // Inside the Parallelogram.
  Parallelogram test_parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f);
  test_parallelogram_1.Join({-46.0f, -16.0f});
  EXPECT_THAT(
      test_parallelogram_1,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f)));
  // On the side of the Parallelogram.
  Parallelogram test_parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f);
  test_parallelogram_2.Join({-36.0f, -34.0f});
  EXPECT_THAT(
      test_parallelogram_2,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f)));
  // At the corner of the Parallelogram.
  Parallelogram test_parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f);
  test_parallelogram_3.Join({-48.0f, -22.0f});
  EXPECT_THAT(
      test_parallelogram_3,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f)));
}

TEST(ParallelogramTest, JoinForExteriorPointOnSlantedRotatedParallelogram) {
  // Below relative to the center and rotation of the Parallelogram.
  Parallelogram test_parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f);
  test_parallelogram_1.Join({-28.0f, -38.0f});
  EXPECT_THAT(
      test_parallelogram_1,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-38.0f, -27.0f}, 10.0f, 20.0f, kQuarterTurn, 1.0f)));
  // To the Left relative to the center and rotation of the Parallelogram.
  Parallelogram test_parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f);
  test_parallelogram_2.Join({-44.0f, -36.0f});
  EXPECT_THAT(
      test_parallelogram_2,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -30.0f}, 20.0f, 16.0f, kQuarterTurn, 1.0f)));
  // Above & to the right relative to the center and rotation of the
  // Parallelogram.
  Parallelogram test_parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f);
  test_parallelogram_3.Join({-50.0f, -6.0f});
  EXPECT_THAT(
      test_parallelogram_3,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-41.0f, -22.0f}, 14.0f, 18.0f, kQuarterTurn, 1.0f)));
  // Parallelogram with 2 points in Q1, center in Q2, two points in Q3, joining
  // a point in Q4.
  Parallelogram test_parallelogram_4 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-10.0f, 2.0f}, 10.0f, 25.0f, kQuarterTurn + kHalfTurn, -2.0f);
  test_parallelogram_4.Join({20.0f, -20.0f});
  EXPECT_THAT(
      test_parallelogram_4,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-1.25f, -19.0f}, 87.0f, 42.5f, kQuarterTurn + kHalfTurn, -2.0f)));
}

TEST(ParallelogramTest, JoinForInteriorPointOnLineLikeParallelogram) {
  Parallelogram test_parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew({10.0f, 10.0f}, 8.0f,
                                                         0.0f, Angle(), 0.0f);
  test_parallelogram_1.Join({12.0f, 10.0f});
  EXPECT_THAT(
      test_parallelogram_1,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {10.0f, 10.0f}, 8.0f, 0.0f, Angle(), 0.0f)));

  Parallelogram test_parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew({10.0f, 10.0f}, 0.0f,
                                                         16.0f, Angle(), 0.0f);
  test_parallelogram_2.Join({10.0f, 14.0f});
  EXPECT_THAT(
      test_parallelogram_2,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {10.0f, 10.0f}, 0.0f, 16.0f, Angle(), 0.0f)));

  Parallelogram test_parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {10.0f, 10.0f}, 8.0f, 0.0f, kQuarterTurn, 0.0f);
  test_parallelogram_3.Join({10.0f, 14.0f});
  EXPECT_THAT(
      test_parallelogram_3,
      ParallelogramNear(Parallelogram::FromCenterDimensionsRotationAndSkew(
                            {10.0f, 10.0f}, 8.0f, 0.0f, kQuarterTurn, 0.0f),
                        0.001));

  Parallelogram test_parallelogram_4 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {10.0f, 10.0f}, 0.0f, 16.0f, kQuarterTurn, 0.0f);
  test_parallelogram_4.Join({18.0f, 10.0f});
  EXPECT_THAT(
      test_parallelogram_4,
      ParallelogramNear(Parallelogram::FromCenterDimensionsRotationAndSkew(
                            {10.0f, 10.0f}, 0.0f, 16.0f, kQuarterTurn, 0.0f),
                        0.001));
}

TEST(ParallelogramTest, JoinForExteriorPointOnLineLikeParallelogram) {
  Parallelogram test_parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew({10.0f, 10.0f}, 8.0f,
                                                         0.0f, Angle(), 0.0f);
  test_parallelogram_1.Join({12.0f, 14.0f});
  EXPECT_THAT(
      test_parallelogram_1,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {10.0f, 12.0f}, 8.0f, 4.0f, Angle(), 0.0f)));

  Parallelogram test_parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew({10.0f, 10.0f}, 0.0f,
                                                         16.0f, Angle(), 0.0f);
  test_parallelogram_2.Join({12.0f, 14.0f});
  EXPECT_THAT(
      test_parallelogram_2,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {11.0f, 10.0f}, 2.0f, 16.0f, Angle(), 0.0f)));

  Parallelogram test_parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {10.0f, 10.0f}, 8.0f, 0.0f, kQuarterTurn, 0.0f);
  test_parallelogram_3.Join({15.0f, 14.0f});
  EXPECT_THAT(
      test_parallelogram_3,
      ParallelogramNear(Parallelogram::FromCenterDimensionsRotationAndSkew(
                            {12.5f, 10.0f}, 8.0f, 5.0f, kQuarterTurn, 0.0f),
                        0.001));

  Parallelogram test_parallelogram_4 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {10.0f, 10.0f}, 0.0f, 16.0f, kQuarterTurn, 0.0f);
  test_parallelogram_4.Join({18.0f, 4.0f});
  EXPECT_THAT(
      test_parallelogram_4,
      ParallelogramNear(Parallelogram::FromCenterDimensionsRotationAndSkew(
                            {10.0f, 7.0f}, 6.0f, 16.0f, kQuarterTurn, 0.0f),
                        0.001));
}

TEST(ParallelogramTest, JoinPointOnPointLikeParallelogram) {
  // Contained Point.
  Parallelogram test_parallelogram_1 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 0.0f, 0.0f, kQuarterTurn, 1.0f);
  test_parallelogram_1.Join({-40.0f, -25.0f});
  EXPECT_THAT(
      test_parallelogram_1,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 0.0f, 0.0f, kQuarterTurn, 1.0f)));
  // To the Bottom Left relative to the center and rotation of the
  // Parallelogram.
  Parallelogram test_parallelogram_2 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 0.0f, 0.0f, kQuarterTurn, 1.0f);
  test_parallelogram_2.Join({-32.0f, -38.0f});
  EXPECT_THAT(
      test_parallelogram_2,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-36.0f, -31.5f}, 5.0f, 8.0f, kQuarterTurn, 1.0f)));
  // To the Upper Right relative to the center and rotation of the
  // Parallelogram.
  Parallelogram test_parallelogram_3 =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-40.0f, -25.0f}, 0.0f, 0.0f, kQuarterTurn, 1.0f);
  test_parallelogram_3.Join({-48.0f, -12.0f});
  EXPECT_THAT(
      test_parallelogram_3,
      ParallelogramEq(Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-44.0f, -18.5f}, 5.0f, 8.0f, kQuarterTurn, 1.0f)));
}

TEST(ParallelogramTest, ContainsForInteriorPointOnUprightParallelogram) {
  // Inside of the Parallelogram.
  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {10.0f, 10.0f}, 10.0f, 16.0f, Angle(), 0.0f)
                  .Contains({12.0f, 14.0f}));

  // On the edge of the Parallelogram.
  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {10.0f, 10.0f}, 10.0f, 16.0f, Angle(), 0.0f)
                  .Contains({5.0f, 14.0f}));

  // At the corner of the Parallelogram.
  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {10.0f, 10.0f}, 10.0f, 16.0f, Angle(), 0.0f)
                  .Contains({15.0f, 18.0f}));
}

TEST(ParallelogramTest, ContainsForExteriorPointOnUprightParallelogram) {
  // Below (smaller y value) the Parallelogram.
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {10.0f, 10.0f}, 10.0f, 16.0f, Angle(), 0.0f)
                   .Contains({7.0f, -2.0f}));

  // To the Left (smaller x value) of the Parallelogram.
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {10.0f, 10.0f}, 10.0f, 16.0f, Angle(), 0.0f)
                   .Contains({0.0f, 14.0f}));

  // Above (larger y value) & to the right (larger x value) of the
  // Parallelogram.
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {10.0f, 10.0f}, 10.0f, 16.0f, Angle(), 0.0f)
                   .Contains({20.0f, 22.0f}));
}

TEST(ParallelogramTest, ContainsForInteriorPointOnSlantedRotatedParallelogram) {
  // Inside the Parallelogram.
  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f)
                  .Contains({-46.0f, -16.0f}));

  // On the side of the Parallelogram.
  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f)
                  .Contains({-36.01f, -33.98f}));

  // At the corner of the Parallelogram.
  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f)
                  .Contains({-48.0f, -22.0f}));
}

TEST(ParallelogramTest, ContainsForExteriorPointOnSlantedRotatedParallelogram) {
  // Below relative to the center and rotation of the Parallelogram.
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f)
                   .Contains({-28.0f, -38.0f}));

  // To the Left relative to the center and rotation of the Parallelogram.
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f)
                   .Contains({-44.0f, -36.0f}));

  // Above & to the right relative to the center and rotation of the
  // Parallelogram.
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 10.0f, 16.0f, kQuarterTurn, 1.0f)
                   .Contains({-50.0f, -6.0f}));

  // A Parallelogram with 2 points in Q1, center in Q2, 2 points in Q3, and
  // checking containment with a point in Q4.
  EXPECT_FALSE(
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {-10.0f, 2.0f}, 10.0f, 25.0f, kQuarterTurn + kHalfTurn, -2.0f)
          .Contains({20.0f, -20.0f}));
}

TEST(ParallelogramTest, ContainsForInteriorPointOnLineLikeParallelogram) {
  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {10.0f, 10.0f}, 8.0f, 0.0f, Angle(), 0.0f)
                  .Contains({12.0f, 10.0f}));

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {10.0f, 10.0f}, 0.0f, 16.0f, Angle(), 0.0f)
                  .Contains({10.0f, 14.0f}));

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {10.0f, 10.0f}, 8.0f, 0.0f, kQuarterTurn, 0.0f)
                  .Contains({10.0f, 10.0f}));

  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {10.0f, 10.0f}, 0.0f, 16.0f, kQuarterTurn, 0.0f)
                  .Contains({10.0f, 10.0f}));
}

TEST(ParallelogramTest, ContainsForExteriorPointOnLineLikeParallelogram) {
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {10.0f, 10.0f}, 8.0f, 0.0f, Angle(), 0.0f)
                   .Contains({12.0f, 14.0f}));

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {10.0f, 10.0f}, 0.0f, 16.0f, Angle(), 0.0f)
                   .Contains({12.0f, 14.0f}));

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {10.0f, 10.0f}, 8.0f, 0.0f, kQuarterTurn, 0.0f)
                   .Contains({15.0f, 14.0f}));

  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {10.0f, 10.0f}, 0.0f, 16.0f, kQuarterTurn, 0.0f)
                   .Contains({18.0f, 4.0f}));
}

TEST(ParallelogramTest, ContainsPointOnPointLikeParallelogram) {
  // Contained Point.
  EXPECT_TRUE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                  {-40.0f, -25.0f}, 0.0f, 0.0f, kQuarterTurn, 1.0f)
                  .Contains({-40.0f, -25.0f}));

  // To the Bottom Left relative to the center and rotation of the
  // Parallelogram.
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 0.0f, 0.0f, kQuarterTurn, 1.0f)
                   .Contains({-32.0f, -38.0f}));

  // To the Upper Right relative to the center and rotation of the
  // Parallelogram.
  EXPECT_FALSE(Parallelogram::FromCenterDimensionsRotationAndSkew(
                   {-40.0f, -25.0f}, 0.0f, 0.0f, kQuarterTurn, 1.0f)
                   .Contains({-48.0f, -12.0f}));
}

}  // namespace
}  // namespace ink

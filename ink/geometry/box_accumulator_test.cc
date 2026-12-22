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

#include "ink/geometry/box_accumulator.h"

#include <optional>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/strings/str_cat.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/box.h"
#include "ink/geometry/parallelogram.h"
#include "ink/geometry/point.h"
#include "ink/geometry/segment.h"
#include "ink/geometry/triangle.h"
#include "ink/geometry/type_matchers.h"

namespace ink {
namespace {

using ::testing::Optional;

TEST(BoxAccumulatorTest, DefaultConstructor) {
  BoxAccumulator box_accumulator;
  EXPECT_TRUE(box_accumulator.IsEmpty());
  EXPECT_EQ(box_accumulator.AsBox(), std::nullopt);
}

TEST(BoxAccumulatorTest, PointConstructor) {
  BoxAccumulator box_accumulator(Point{3, 4});
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromCenterAndDimensions(Point{3, 4}, 0, 0))));
}

TEST(BoxAccumulatorTest, SegmentConstructor) {
  BoxAccumulator box_accumulator(Segment{Point{3, 4}, Point{-2.5, 0}});
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{3, 4}, Point{-2.5, 0}))));
}

TEST(BoxAccumulatorTest, TriangleConstructor) {
  BoxAccumulator box_accumulator(
      Triangle{Point{1, 2}, Point{0, 0}, Point{-4, 3}});
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{-4, 0}, Point{1, 3}))));
}

TEST(BoxAccumulatorTest, BoxConstructor) {
  BoxAccumulator box_accumulator(
      Box::FromCenterAndDimensions(Point{-1.5, 1.5}, 5, 3));
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{-4, 0}, Point{1, 3}))));
}

TEST(BoxAccumulatorTest, ParallelogramConstructor) {
  BoxAccumulator box_accumulator(
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          Point{0.0f, 0.0f}, 20.0f, 4.0f, kQuarterTurn, 2.0f));
  EXPECT_THAT(
      box_accumulator.AsBox(),
      Optional(BoxEq(Box::FromTwoPoints(Point{-2, -14}, Point{2, 14}))));
}

TEST(BoxAccumulatorTest, IteratorConstructor) {
  std::vector<Point> points = {Point{0, 0}, Point{-2, 4}, Point{6, 3}};
  BoxAccumulator box_accumulator(points.begin(), points.end());
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{-2, 0}, Point{6, 4}))));
}

TEST(BoxAccumulatorTest, ContainerConstructor) {
  std::vector<Point> points = {Point{0, 0}, Point{-2, 4}, Point{6, 3}};
  BoxAccumulator box_accumulator(points);
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{-2, 0}, Point{6, 4}))));
}

TEST(BoxAccumulatorTest, AddPointToEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator_1;
  box_accumulator_1.Add(Point{3, 4});
  EXPECT_FALSE(box_accumulator_1.IsEmpty());
  EXPECT_THAT(box_accumulator_1.AsBox(), Optional(BoxEq(3, 4, 3, 4)));

  BoxAccumulator box_accumulator_2;
  box_accumulator_2.Add(Point{-.05, 34.22});
  EXPECT_FALSE(box_accumulator_2.IsEmpty());
  EXPECT_THAT(box_accumulator_2.AsBox(),
              Optional(BoxEq(-.05, 34.22, -.05, 34.22)));
}

TEST(BoxAccumulatorTest, AddPointToNonEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator_1;
  box_accumulator_1.Add(Point{3, 4});
  EXPECT_FALSE(box_accumulator_1.IsEmpty());
  box_accumulator_1.Add(Point{15, 20});
  EXPECT_THAT(box_accumulator_1.AsBox(), Optional(BoxEq(3, 4, 15, 20)));

  BoxAccumulator box_accumulator_2;
  box_accumulator_2.Add(Point{-.05, 34.22});
  EXPECT_FALSE(box_accumulator_2.IsEmpty());
  box_accumulator_2.Add(Point{-14, 0});
  EXPECT_THAT(box_accumulator_2.AsBox(), Optional(BoxEq(-14, 0, -.05, 34.22)));
}

TEST(BoxAccumulatorTest, AddSegmentToEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator;
  box_accumulator.Add(Segment{Point{3, 4}, Point{-2.5, 0}});
  EXPECT_FALSE(box_accumulator.IsEmpty());
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{3, 4}, Point{-2.5, 0}))));
}

TEST(BoxAccumulatorTest, AddSegmentToNonEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator;
  box_accumulator.Add(Segment{Point{3, 4}, Point{-2.5, 0}});
  EXPECT_FALSE(box_accumulator.IsEmpty());
  box_accumulator.Add(Segment{Point{9, 1}, Point{-1, 6}});
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{9, 6}, Point{-2.5, 0}))));
}

TEST(BoxAccumulatorTest, AddTriangleToEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator;
  box_accumulator.Add(Triangle{Point{1, 2}, Point{0, 0}, Point{-4, 3}});
  EXPECT_FALSE(box_accumulator.IsEmpty());
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{-4, 0}, Point{1, 3}))));
}

TEST(BoxAccumulatorTest, AddTriangleToNonEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator;
  box_accumulator.Add(Triangle{Point{1, 2}, Point{0, 0}, Point{-4, 3}});
  EXPECT_FALSE(box_accumulator.IsEmpty());
  box_accumulator.Add(Triangle{Point{-1, -3}, Point{3, -3}, Point{-3, -1}});
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{-4, -3}, Point{3, 3}))));
}

TEST(BoxAccumulatorTest, AddBoxToEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator_1;
  box_accumulator_1.Add(Box::FromTwoPoints(Point{1, 2}, Point{4, 5}));
  EXPECT_FALSE(box_accumulator_1.IsEmpty());
  EXPECT_THAT(box_accumulator_1.AsBox(), Optional(BoxEq(1, 2, 4, 5)));

  BoxAccumulator box_accumulator_2;
  box_accumulator_2.Add(Box::FromTwoPoints(Point{-32.2, -4}, Point{6.4, 7.5}));
  EXPECT_FALSE(box_accumulator_2.IsEmpty());
  EXPECT_THAT(box_accumulator_2.AsBox(), Optional(BoxEq(-32.2, -4, 6.4, 7.5)));
}

TEST(BoxAccumulatorTest, AddBoxToNonEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator_1;
  box_accumulator_1.Add(Box::FromTwoPoints(Point{1, 2}, Point{4, 5}));
  EXPECT_FALSE(box_accumulator_1.IsEmpty());
  box_accumulator_1.Add(Box::FromTwoPoints(Point{6, 7}, Point{10, 11}));
  EXPECT_THAT(box_accumulator_1.AsBox(), Optional(BoxEq(1, 2, 10, 11)));

  BoxAccumulator box_accumulator_2;
  box_accumulator_2.Add(Box::FromTwoPoints(Point{-32.2, -4}, Point{6.4, 7.5}));
  EXPECT_FALSE(box_accumulator_2.IsEmpty());
  box_accumulator_2.Add(
      Box::FromTwoPoints(Point{10.2, 13.2}, Point{25.1, 33.7}));
  EXPECT_THAT(box_accumulator_2.AsBox(),
              Optional(BoxEq(-32.2, -4, 25.1, 33.7)));
}

TEST(BoxAccumulatorTest, AddParallelogramToEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator;
  box_accumulator.Add(Parallelogram::FromCenterDimensionsRotationAndSkew(
      Point{0.0f, 0.0f}, 20.0f, 4.0f, kQuarterTurn, 2.0f));
  EXPECT_FALSE(box_accumulator.IsEmpty());
  EXPECT_THAT(
      box_accumulator.AsBox(),
      Optional(BoxEq(Box::FromTwoPoints(Point{-2, -14}, Point{2, 14}))));
}

TEST(BoxAccumulatorTest,
     AddParallelogramNotContainingOriginToEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator;
  box_accumulator.Add(
      Parallelogram::FromCenterAndDimensions(Point{10.0f, 20.0f}, 4.0f, 6.0f));
  EXPECT_FALSE(box_accumulator.IsEmpty());
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{8, 17}, Point{12, 23}))));
}

TEST(BoxAccumulatorTest, AddParallelogramToNonEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator;
  box_accumulator.Add(Parallelogram::FromCenterDimensionsRotationAndSkew(
      Point{0.0f, 0.0f}, 20.0f, 4.0f, kQuarterTurn, 2.0f));
  EXPECT_FALSE(box_accumulator.IsEmpty());
  box_accumulator.Add(Parallelogram::FromCenterDimensionsRotationAndSkew(
      Point{-40.0f, -25.0f}, 10.0f, 16.0f, kFullTurn, 1.0f));
  EXPECT_THAT(
      box_accumulator.AsBox(),
      Optional(BoxEq(Box::FromTwoPoints(Point{-53, -33}, Point{2, 14}))));
}

TEST(BoxAccumulatorTest, AddIteratorToEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator;
  std::vector<Point> points = {Point{0, 0}, Point{-2, 4}, Point{6, 3}};
  box_accumulator.Add(points.begin(), points.end());
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{-2, 0}, Point{6, 4}))));
}

TEST(BoxAccumulatorTest, AddIteratorToNonEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator(Point{3, 9});
  std::vector<Point> points = {Point{0, 0}, Point{-2, 4}, Point{6, 3}};
  box_accumulator.Add(points.begin(), points.end());
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{-2, 0}, Point{6, 9}))));
}

TEST(BoxAccumulatorTest, AddContainerToEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator;
  std::vector<Point> points = {Point{0, 0}, Point{-2, 4}, Point{6, 3}};
  box_accumulator.Add(points);
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{-2, 0}, Point{6, 4}))));
}

TEST(BoxAccumulatorTest, AddContainerToNonEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator(Point{3, 9});
  std::vector<Point> points = {Point{0, 0}, Point{-2, 4}, Point{6, 3}};
  box_accumulator.Add(points);
  EXPECT_THAT(box_accumulator.AsBox(),
              Optional(BoxEq(Box::FromTwoPoints(Point{-2, 0}, Point{6, 9}))));
}

TEST(BoxAccumulatorTest, AddEmptyBoxAccumulatorToEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator_1;
  BoxAccumulator box_accumulator_2;

  box_accumulator_1.Add(box_accumulator_2);
  EXPECT_TRUE(box_accumulator_1.IsEmpty());
  EXPECT_EQ(box_accumulator_1.AsBox(), std::nullopt);
}

TEST(BoxAccumulatorTest, AddNonEmptyBoxAccumulatorToEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator_1;
  BoxAccumulator box_accumulator_2;

  box_accumulator_2.Add(Point{3, 4});
  EXPECT_FALSE(box_accumulator_2.IsEmpty());
  EXPECT_THAT(box_accumulator_2.AsBox(), Optional(BoxEq(3, 4, 3, 4)));

  box_accumulator_1.Add(box_accumulator_2);
  EXPECT_FALSE(box_accumulator_1.IsEmpty());
  EXPECT_THAT(box_accumulator_1.AsBox(), Optional(BoxEq(3, 4, 3, 4)));
}

TEST(BoxAccumulatorTest, AddEmptyBoxAccumulatorToNonEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator_1;
  BoxAccumulator box_accumulator_2;

  box_accumulator_2.Add(Point{3, 4});
  EXPECT_FALSE(box_accumulator_2.IsEmpty());
  EXPECT_THAT(box_accumulator_2.AsBox(), Optional(BoxEq(3, 4, 3, 4)));

  box_accumulator_2.Add(box_accumulator_1);
  EXPECT_TRUE(box_accumulator_1.IsEmpty());
  EXPECT_FALSE(box_accumulator_2.IsEmpty());
  EXPECT_THAT(box_accumulator_2.AsBox(), Optional(BoxEq(3, 4, 3, 4)));
}

TEST(BoxAccumulatorTest, AddNonEmptyBoxAccumulatorToNonEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator_1;
  box_accumulator_1.Add(Point{3, 4});
  EXPECT_FALSE(box_accumulator_1.IsEmpty());
  EXPECT_THAT(box_accumulator_1.AsBox(), Optional(BoxEq(3, 4, 3, 4)));

  BoxAccumulator box_accumulator_2;
  box_accumulator_2.Add(Point{7, 8});
  EXPECT_FALSE(box_accumulator_2.IsEmpty());
  EXPECT_THAT(box_accumulator_2.AsBox(), Optional(BoxEq(7, 8, 7, 8)));

  box_accumulator_1.Add(box_accumulator_2);
  EXPECT_FALSE(box_accumulator_1.IsEmpty());
  EXPECT_THAT(box_accumulator_1.AsBox(), Optional(BoxEq(3, 4, 7, 8)));
}

TEST(BoxAccumulatorTest, ResetEmptyBoxAccumulatorRemainsEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator;

  box_accumulator.Reset();
  EXPECT_TRUE(box_accumulator.IsEmpty());
  EXPECT_EQ(box_accumulator.AsBox(), std::nullopt);
}

TEST(BoxAccumulatorTest,
     ResetNonEmptyBoxAccumulatorBecomesEmptyBoxAccumulator) {
  BoxAccumulator box_accumulator_1;

  box_accumulator_1.Add(Point{3, 4});
  EXPECT_FALSE(box_accumulator_1.IsEmpty());
  EXPECT_THAT(box_accumulator_1.AsBox(), Optional(BoxEq(3, 4, 3, 4)));

  box_accumulator_1.Reset();
  EXPECT_TRUE(box_accumulator_1.IsEmpty());
  EXPECT_EQ(box_accumulator_1.AsBox(), std::nullopt);

  BoxAccumulator box_accumulator_2;

  box_accumulator_2.Add(Box::FromTwoPoints(Point{2, 3}, Point{7, 8}));
  EXPECT_FALSE(box_accumulator_2.IsEmpty());
  EXPECT_THAT(box_accumulator_2.AsBox(), Optional(BoxEq(2, 3, 7, 8)));

  box_accumulator_2.Reset();
  EXPECT_TRUE(box_accumulator_2.IsEmpty());
  EXPECT_EQ(box_accumulator_2.AsBox(), std::nullopt);
}

TEST(BoxAccumulatorTest, Stringify) {
  EXPECT_EQ(absl::StrCat(BoxAccumulator()), "BoxAccumulator[<empty>]");
  EXPECT_EQ(
      absl::StrCat(BoxAccumulator(Box::FromTwoPoints({-5, 10}, {-8, 15}))),
      "BoxAccumulator[*Bounds() = Box[3 by 5 from (-8, 10) to (-5, 15)]]");
}

}  // namespace
}  // namespace ink

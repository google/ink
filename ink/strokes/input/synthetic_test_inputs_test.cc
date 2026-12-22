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

#include "ink/strokes/input/synthetic_test_inputs.h"

#include <limits>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "ink/geometry/box.h"
#include "ink/geometry/box_accumulator.h"
#include "ink/geometry/type_matchers.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/types/duration.h"

namespace ink {
namespace {

using ::testing::Optional;

BoxAccumulator CalculateBounds(const StrokeInputBatch& batch) {
  BoxAccumulator bounds;
  for (const StrokeInput& input : batch) {
    bounds.Add(input.position);
  }
  return bounds;
}

TEST(InputGeneratorsTest, CompleteLissajousCurveRespectsDuration) {
  Box bounds = Box::FromTwoPoints({0, 0}, {1, 1});

  EXPECT_FLOAT_EQ(MakeCompleteLissajousCurveInputs(
                      bounds, {.full_stroke_duration = Duration32::Zero()})
                      .GetDuration()
                      .ToSeconds(),
                  0);

  EXPECT_FLOAT_EQ(MakeCompleteLissajousCurveInputs(
                      bounds, {.full_stroke_duration = Duration32::Seconds(5)})
                      .GetDuration()
                      .ToSeconds(),
                  5);
}

TEST(InputGeneratorsTest, CompleteLissajousCurveRespectsBounds) {
  Box bounds = Box::FromTwoPoints({0, 1}, {2, 3});
  EXPECT_THAT(CalculateBounds(MakeCompleteLissajousCurveInputs(bounds)).AsBox(),
              Optional(BoxNear(bounds, 0.001f)));

  bounds = Box::FromTwoPoints({2, 1}, {2, 3});
  EXPECT_THAT(CalculateBounds(MakeCompleteLissajousCurveInputs(bounds)).AsBox(),
              Optional(BoxNear(bounds, 0.001f)));

  bounds = Box::FromTwoPoints({0, 3}, {2, 3});
  EXPECT_THAT(CalculateBounds(MakeCompleteLissajousCurveInputs(bounds)).AsBox(),
              Optional(BoxNear(bounds, 0.001f)));

  bounds = Box::FromTwoPoints({3, 3}, {3, 3});
  EXPECT_THAT(CalculateBounds(MakeCompleteLissajousCurveInputs(bounds)).AsBox(),
              Optional(BoxNear(bounds, 0.001f)));
}

TEST(InputGeneratorsDeathTest, CompleteLissajousCurveInfiniteDuration) {
  EXPECT_DEATH_IF_SUPPORTED(
      MakeCompleteLissajousCurveInputs(
          Box::FromTwoPoints({0, 0}, {1, 1}),
          {.full_stroke_duration = Duration32::Infinite()}),
      "");
}

TEST(InputGeneratorsDeathTest, CompleteLissajousCurveInfiniteBounds) {
  constexpr float kInf = std::numeric_limits<float>::infinity();
  EXPECT_DEATH_IF_SUPPORTED(MakeCompleteLissajousCurveInputs(Box::FromTwoPoints(
                                {-kInf, -kInf}, {kInf, kInf})),
                            "");
}

}  // namespace
}  // namespace ink

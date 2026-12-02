// Copyright 2025 Google LLC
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

#include "ink/strokes/internal/stroke_input_modeler/passthrough_input_modeler.h"

#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/log/absl_check.h"
#include "absl/status/status_matchers.h"
#include "ink/brush/brush_family.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/type_matchers.h"
#include "ink/strokes/input/fuzz_domains.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/internal/modeled_stroke_input.h"
#include "ink/strokes/internal/stroke_input_modeler.h"
#include "ink/strokes/internal/type_matchers.h"
#include "ink/types/duration.h"
#include "ink/types/physical_distance.h"
#include "ink/types/type_matchers.h"

namespace ink::strokes_internal {
namespace {

using ::absl_testing::IsOk;
using ::testing::FloatEq;
using ::testing::Pointwise;
using ::testing::SizeIs;

// Returns a vector of single-input `StrokeInputBatch` that can be used for a
// single synthetic stroke.
std::vector<StrokeInputBatch> MakeStylusInputBatchSequence() {
  StrokeInput::ToolType tool_type = StrokeInput::ToolType::kStylus;
  PhysicalDistance stroke_unit_length = PhysicalDistance::Centimeters(1);
  std::vector<StrokeInput> inputs = {{.tool_type = tool_type,
                                      .position = {10, 20},
                                      .elapsed_time = Duration32::Zero(),
                                      .stroke_unit_length = stroke_unit_length,
                                      .pressure = 0.4,
                                      .tilt = Angle::Radians(1),
                                      .orientation = Angle::Radians(2),
                                      .barrel_twist = Angle::Radians(1.1)},
                                     {.tool_type = tool_type,
                                      .position = {10, 23},
                                      .elapsed_time = Duration32::Seconds(1),
                                      .stroke_unit_length = stroke_unit_length,
                                      .pressure = 0.3,
                                      .tilt = Angle::Radians(0.9),
                                      .orientation = Angle::Radians(0.9),
                                      .barrel_twist = Angle::Radians(1.2)},
                                     {.tool_type = tool_type,
                                      .position = {10, 17},
                                      .elapsed_time = Duration32::Seconds(2),
                                      .stroke_unit_length = stroke_unit_length,
                                      .pressure = 0.5,
                                      .tilt = Angle::Radians(0.8),
                                      .orientation = Angle::Radians(1.1),
                                      .barrel_twist = Angle::Radians(1.3)},
                                     {.tool_type = tool_type,
                                      .position = {5, 5},
                                      .elapsed_time = Duration32::Seconds(3),
                                      .stroke_unit_length = stroke_unit_length,
                                      .pressure = 0.8,
                                      .tilt = Angle::Radians(1.5),
                                      .orientation = Angle::Radians(1.3),
                                      .barrel_twist = Angle::Radians(1.4)},
                                     {.tool_type = tool_type,
                                      .position = {4, 3},
                                      .elapsed_time = Duration32::Seconds(5),
                                      .stroke_unit_length = stroke_unit_length,
                                      .pressure = 1.0,
                                      .tilt = Angle::Radians(1.3),
                                      .orientation = Angle::Radians(1.5),
                                      .barrel_twist = Angle::Radians(1.5)}};

  std::vector<StrokeInputBatch> batches;
  for (const StrokeInput& input : inputs) {
    auto batch = StrokeInputBatch::Create({input});
    ABSL_CHECK_OK(batch);
    batches.push_back(*batch);
  }
  return batches;
}

TEST(PassthroughInputModelerTest, ModeledInputsMatchRawInputs) {
  std::vector<StrokeInputBatch> input_batches = MakeStylusInputBatchSequence();
  StrokeInputBatch synthetic_real_inputs;
  for (const StrokeInputBatch& input_batch : MakeStylusInputBatchSequence()) {
    ASSERT_THAT(synthetic_real_inputs.Append(input_batch), IsOk());
  }

  StrokeInputModeler modeler;
  modeler.StartStroke(BrushFamily::PassthroughModel{},
                      /*brush_epsilon=*/0.001);
  modeler.ExtendStroke(synthetic_real_inputs, {}, Duration32::Seconds(5));

  ASSERT_THAT(modeler.GetModeledInputs(), SizeIs(synthetic_real_inputs.Size()));
  for (int i = 0; i < synthetic_real_inputs.Size(); ++i) {
    StrokeInput raw_input = synthetic_real_inputs.Get(i);
    const ModeledStrokeInput& modeled_input = modeler.GetModeledInputs()[i];
    EXPECT_THAT(modeled_input.position, PointEq(raw_input.position));
    EXPECT_THAT(modeled_input.elapsed_time,
                Duration32Eq(raw_input.elapsed_time));
    EXPECT_THAT(modeled_input.pressure, FloatEq(raw_input.pressure));
    EXPECT_THAT(modeled_input.tilt, AngleEq(raw_input.tilt));
    EXPECT_THAT(modeled_input.orientation, AngleEq(raw_input.orientation));
    EXPECT_THAT(modeled_input.barrel_twist, AngleEq(raw_input.barrel_twist));
  }
}

TEST(PassthroughInputModelerTest, RealAndCompleteElapsedTime) {
  std::vector<StrokeInputBatch> input_batches = MakeStylusInputBatchSequence();

  StrokeInputModeler modeler;
  modeler.StartStroke(BrushFamily::PassthroughModel{},
                      /*brush_epsilon=*/0.001);
  modeler.ExtendStroke(input_batches[1], input_batches[2], Duration32::Zero());

  EXPECT_THAT(modeler.GetState().real_input_metrics.elapsed_time,
              Duration32Eq(Duration32::Seconds(1)));
  EXPECT_THAT(modeler.GetState().full_input_metrics.elapsed_time,
              Duration32Eq(Duration32::Seconds(2)));
  EXPECT_THAT(modeler.GetState().complete_elapsed_time,
              Duration32Eq(Duration32::Seconds(2)));
}

TEST(PassthroughInputModelerTest, TryResetReturnsTrueOnlyForPassthroughModel) {
  PassthroughInputModeler modeler;
  EXPECT_TRUE(modeler.TryReset(BrushFamily::PassthroughModel{},
                               /*brush_epsilon=*/0.01));
  EXPECT_FALSE(modeler.TryReset(BrushFamily::SlidingWindowModel{},
                                /*brush_epsilon=*/0.01));
}

TEST(PassthroughInputModelerTest, TryResetAllowsReusingModelerForNewStroke) {
  std::vector<StrokeInputBatch> input_batches = MakeStylusInputBatchSequence();

  PassthroughInputModeler reused;
  InputModelerState reused_state;
  std::vector<ModeledStrokeInput> reused_modeled_inputs;
  reused.ExtendStroke(reused_state, reused_modeled_inputs, input_batches[0],
                      input_batches[1]);

  ASSERT_TRUE(
      reused.TryReset(BrushFamily::PassthroughModel{}, /*brush_epsilon=*/0.05));
  reused_state = InputModelerState{};
  reused_modeled_inputs.clear();
  reused.ExtendStroke(reused_state, reused_modeled_inputs, input_batches[2],
                      input_batches[3]);
  reused_modeled_inputs.resize(reused_state.real_input_count);
  reused.ExtendStroke(reused_state, reused_modeled_inputs, input_batches[3],
                      input_batches[4]);

  PassthroughInputModeler fresh;
  InputModelerState fresh_state;
  std::vector<ModeledStrokeInput> fresh_modeled_inputs;
  fresh.ExtendStroke(fresh_state, fresh_modeled_inputs, input_batches[2],
                     input_batches[3]);
  fresh_modeled_inputs.resize(fresh_state.real_input_count);
  fresh.ExtendStroke(fresh_state, fresh_modeled_inputs, input_batches[3],
                     input_batches[4]);

  EXPECT_THAT(reused_state, InputModelerStateEq(fresh_state));
  EXPECT_THAT(reused_modeled_inputs,
              Pointwise(ModeledStrokeInputEq(), fresh_modeled_inputs));
}

void CanModelAnyStrokeInputBatch(const StrokeInputBatch& inputs) {
  StrokeInputModeler modeler;
  modeler.StartStroke(BrushFamily::PassthroughModel{},
                      /*brush_epsilon=*/1);
  modeler.ExtendStroke(inputs, {}, Duration32::Zero());
  // The `PassthroughInputModeler` always produces exactly one modeled input for
  // each raw input.
  EXPECT_EQ(modeler.GetModeledInputs().size(), inputs.Size());
  // Since there were no predicted inputs, all modeled inputs should be real.
  EXPECT_EQ(modeler.GetState().real_input_count,
            modeler.GetModeledInputs().size());
  // For the `PassthroughInputModeler`, all real modeled inputs are always
  // stable.
  EXPECT_EQ(modeler.GetState().stable_input_count,
            modeler.GetState().real_input_count);
}
FUZZ_TEST(PassthroughInputModelerTest, CanModelAnyStrokeInputBatch)
    .WithDomains(ArbitraryStrokeInputBatch());

}  // namespace
}  // namespace ink::strokes_internal

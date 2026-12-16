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

#include "ink/strokes/input/stroke_input_batch.h"

#include <cmath>
#include <limits>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/hash/hash.h"
#include "absl/hash/hash_testing.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/types/span.h"
#include "ink/geometry/angle.h"
#include "ink/strokes/input/fuzz_domains.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/type_matchers.h"
#include "ink/types/duration.h"
#include "ink/types/physical_distance.h"

namespace ink {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::StatusIs;
using ::testing::HasSubstr;

std::vector<StrokeInput> MakeValidTestInputSequence(
    StrokeInput::ToolType tool_type = StrokeInput::ToolType::kStylus) {
  return {{.tool_type = tool_type,
           .position = {10, 20},
           .elapsed_time = Duration32::Seconds(5),
           .stroke_unit_length = PhysicalDistance::Centimeters(0.1),
           .pressure = 0.4,
           .tilt = Angle::Radians(1.f),
           .orientation = Angle::Radians(2.f),
           .barrel_twist = Angle::Radians(1.0f)},
          {.tool_type = tool_type,
           .position = {10, 23},
           .elapsed_time = Duration32::Seconds(6),
           .stroke_unit_length = PhysicalDistance::Centimeters(0.1),
           .pressure = 0.3,
           .tilt = Angle::Radians(0.9f),
           .orientation = Angle::Radians(0.9f),
           .barrel_twist = Angle::Radians(1.1f)},
          {.tool_type = tool_type,
           .position = {10, 23},
           .elapsed_time = Duration32::Seconds(7),
           .stroke_unit_length = PhysicalDistance::Centimeters(0.1),
           .pressure = 0.5,
           .tilt = Angle::Radians(0.8),
           .orientation = Angle::Radians(1.1),
           .barrel_twist = Angle::Radians(1.2f)},
          {.tool_type = tool_type,
           .position = {5, 5},
           .elapsed_time = Duration32::Seconds(8),
           .stroke_unit_length = PhysicalDistance::Centimeters(0.1),
           .pressure = 0.8,
           .tilt = Angle::Radians(1.5),
           .orientation = Angle::Radians(1.3),
           .barrel_twist = Angle::Radians(1.3f)},
          {.tool_type = tool_type,
           .position = {4, 3},
           .elapsed_time = Duration32::Seconds(9),
           .stroke_unit_length = PhysicalDistance::Centimeters(0.1),
           .pressure = 1.0,
           .tilt = Angle::Radians(1.3),
           .orientation = Angle::Radians(1.5),
           .barrel_twist = Angle::Radians(1.4f)}};
}

StrokeInput MakeValidTestInput(
    StrokeInput::ToolType tool_type = StrokeInput::ToolType::kStylus) {
  return {.tool_type = tool_type,
          .position = {10, 20},
          .elapsed_time = Duration32::Seconds(5),
          .stroke_unit_length = PhysicalDistance::Centimeters(0.1),
          .pressure = 0.4,
          .tilt = Angle::Radians(1),
          .orientation = Angle::Radians(2),
          .barrel_twist = Angle::Radians(3)};
}

TEST(StrokeInputBatchTest, Stringify) {
  StrokeInputBatch batch;
  EXPECT_EQ(absl::StrCat(batch), "StrokeInputBatch[]");
  ASSERT_THAT(batch.Append(
                  {.position = {1, 2}, .elapsed_time = Duration32::Seconds(1)}),
              IsOk());
  EXPECT_EQ(absl::StrCat(batch),
            "StrokeInputBatch[StrokeInput[Unknown, (1, 2), 1s]]");
  ASSERT_THAT(batch.Append(
                  {.position = {3, 4}, .elapsed_time = Duration32::Seconds(2)}),
              IsOk());
  EXPECT_EQ(absl::StrCat(batch),
            "StrokeInputBatch[StrokeInput[Unknown, (1, 2), 1s],"
            " StrokeInput[Unknown, (3, 4), 2s]]");
  batch.SetBasePaintAnimationPhase(0.25f);
  EXPECT_EQ(
      absl::StrCat(batch),
      "StrokeInputBatch[StrokeInput[Unknown, (1, 2), 1s],"
      " StrokeInput[Unknown, (3, 4), 2s], base_paint_animation_phase=0.25]");
  batch.SetNoiseSeed(12345);
  EXPECT_EQ(absl::StrCat(batch),
            "StrokeInputBatch[StrokeInput[Unknown, (1, 2), 1s],"
            " StrokeInput[Unknown, (3, 4), 2s], noise_seed=12345,"
            " base_paint_animation_phase=0.25]");
}

TEST(StrokeInputBatchTest, DefaultConstructed) {
  StrokeInputBatch batch;
  EXPECT_EQ(batch.Size(), 0);
  EXPECT_TRUE(batch.IsEmpty());
  EXPECT_EQ(batch.GetToolType(), StrokeInput::ToolType::kUnknown);
  EXPECT_FALSE(batch.HasStrokeUnitLength());
  EXPECT_FALSE(batch.HasPressure());
  EXPECT_FALSE(batch.HasTilt());
  EXPECT_FALSE(batch.HasOrientation());
  EXPECT_FALSE(batch.HasBarrelTwist());
}

TEST(StrokeInputBatchTest, CreateFromEmptySpan) {
  auto empty_batch = StrokeInputBatch::Create({});
  ASSERT_THAT(empty_batch, IsOk());
  EXPECT_EQ(empty_batch->Size(), 0);
  EXPECT_TRUE(empty_batch->IsEmpty());
  EXPECT_FALSE(empty_batch->HasStrokeUnitLength());
  EXPECT_FALSE(empty_batch->HasPressure());
  EXPECT_FALSE(empty_batch->HasTilt());
  EXPECT_FALSE(empty_batch->HasOrientation());
  EXPECT_FALSE(empty_batch->HasBarrelTwist());
  EXPECT_EQ(empty_batch->GetToolType(), StrokeInput::ToolType::kUnknown);
}

TEST(StrokeInputBatchTest, CreateFromNonEmptySpan) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();

  auto batch = StrokeInputBatch::Create(input_vector);
  ASSERT_THAT(batch, IsOk());
  EXPECT_THAT(*batch, StrokeInputBatchIsArray(input_vector));
  EXPECT_EQ(batch->Size(), input_vector.size());
  EXPECT_FALSE(batch->IsEmpty());
  EXPECT_TRUE(batch->HasStrokeUnitLength());
  EXPECT_TRUE(batch->HasPressure());
  EXPECT_TRUE(batch->HasTilt());
  EXPECT_TRUE(batch->HasOrientation());
  EXPECT_TRUE(batch->HasBarrelTwist());
  EXPECT_EQ(batch->GetToolType(), input_vector.front().tool_type);
}

TEST(StrokeInputBatchTest, AppendOneToEmpty) {
  StrokeInputBatch batch;

  StrokeInput input = MakeValidTestInput();
  EXPECT_THAT(batch.Append(input), IsOk());

  EXPECT_EQ(batch.Size(), 1);
  EXPECT_FALSE(batch.IsEmpty());
  EXPECT_TRUE(batch.HasStrokeUnitLength());
  EXPECT_TRUE(batch.HasPressure());
  EXPECT_TRUE(batch.HasTilt());
  EXPECT_TRUE(batch.HasOrientation());
  EXPECT_TRUE(batch.HasBarrelTwist());
  EXPECT_THAT(batch, StrokeInputBatchIsArray({input}));
}

TEST(StrokeInputBatchTest, AppendOneToNonEmpty) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();

  absl::StatusOr<StrokeInputBatch> batch = StrokeInputBatch::Create(
      absl::MakeSpan(&input_vector[0], input_vector.size() - 1));
  ASSERT_THAT(batch, IsOk());

  EXPECT_THAT(batch->Append(input_vector.back()), IsOk());
  EXPECT_THAT(*batch, StrokeInputBatchIsArray(input_vector));
}

TEST(StrokeInputBatchTest, AppendSpanToEmpty) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();

  StrokeInputBatch batch;
  EXPECT_THAT(batch.Append(input_vector), IsOk());
  EXPECT_THAT(batch, StrokeInputBatchIsArray(input_vector));
}

TEST(StrokeInputBatchTest, AppendSpanToNonEmpty) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();

  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create({input_vector[0]});
  ASSERT_THAT(batch, IsOk());

  EXPECT_THAT(
      batch->Append(absl::MakeSpan(&input_vector[1], input_vector.size() - 1)),
      IsOk());
  EXPECT_THAT(*batch, StrokeInputBatchIsArray(input_vector));
}

TEST(StrokeInputBatchTest, AppendEmptyToEmpty) {
  StrokeInputBatch batch;

  // Create a vector of StrokeInput but don't add any values.
  std::vector<StrokeInput> input_vector;
  EXPECT_THAT(batch.Append(input_vector), IsOk());
  EXPECT_EQ(batch.Size(), 0);
  EXPECT_TRUE(batch.IsEmpty());

  StrokeInputBatch input_batch;
  EXPECT_THAT(batch.Append(input_batch), IsOk());
  EXPECT_EQ(batch.Size(), 0);
  EXPECT_TRUE(batch.IsEmpty());
}

TEST(StrokeInputBatchTest, AppendEmptyToNonEmpty) {
  StrokeInputBatch batch;

  StrokeInput input = MakeValidTestInput();
  ASSERT_THAT(batch.Append(input), IsOk());

  EXPECT_THAT(batch.Append(absl::Span<const StrokeInput>()), IsOk());
  EXPECT_THAT(batch, StrokeInputBatchIsArray({input}));

  EXPECT_THAT(batch.Append(StrokeInputBatch()), IsOk());
  EXPECT_THAT(batch, StrokeInputBatchIsArray({input}));
}

TEST(StrokeInputBatchTest, AppendNonEmptyToEmpty) {
  StrokeInputBatch batch1;
  batch1.SetNoiseSeed(12345u);
  batch1.SetBasePaintAnimationPhase(0.125f);

  StrokeInputBatch batch2;
  StrokeInput input = MakeValidTestInput();
  ASSERT_THAT(batch2.Append(input), IsOk());
  EXPECT_THAT(batch2, StrokeInputBatchIsArray({input}));

  EXPECT_THAT(batch1.Append(batch2), IsOk());
  EXPECT_THAT(batch1, StrokeInputBatchIsArray({input}));
  EXPECT_EQ(batch1.GetNoiseSeed(), 12345u);
  EXPECT_EQ(batch1.GetBasePaintAnimationPhase(), 0.125f);
}

TEST(StrokeInputBatchTest, SetBasePaintAnimationPhaseWrapsModuloOne) {
  StrokeInputBatch batch;
  batch.SetBasePaintAnimationPhase(0.25f);
  EXPECT_EQ(batch.GetBasePaintAnimationPhase(), 0.25f);

  batch.SetBasePaintAnimationPhase(1.75f);
  EXPECT_EQ(batch.GetBasePaintAnimationPhase(), 0.75f);

  batch.SetBasePaintAnimationPhase(-0.25f);
  EXPECT_EQ(batch.GetBasePaintAnimationPhase(), 0.75f);
}

TEST(StrokeInputBatchTest, SetReplacingOnlyExistingValue) {
  StrokeInputBatch batch;
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  ASSERT_THAT(batch.Append(input_vector[0]), IsOk());
  batch.SetNoiseSeed(12345u);
  batch.SetBasePaintAnimationPhase(0.125f);

  StrokeInput replacement = input_vector[1];
  EXPECT_THAT(batch.Set(0, replacement), IsOk());
  EXPECT_THAT(batch, StrokeInputBatchIsArray({replacement}));
  EXPECT_EQ(batch.GetNoiseSeed(), 12345u);
  EXPECT_EQ(batch.GetBasePaintAnimationPhase(), 0.125f);
}

TEST(StrokeInputBatchTest, Set) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();

  absl::StatusOr<StrokeInputBatch> batch = StrokeInputBatch::Create(
      {input_vector[0], input_vector[1], input_vector[3]});
  ASSERT_THAT(batch, IsOk());

  EXPECT_THAT(batch->Set(1, input_vector[2]), IsOk());
  EXPECT_THAT(*batch, StrokeInputBatchIsArray(
                          {input_vector[0], input_vector[2], input_vector[3]}));
}

TEST(StrokeInputBatchTest, SetReplacingOnlyValueWithDifferentFormat) {
  StrokeInput input = MakeValidTestInput(StrokeInput::ToolType::kStylus);
  absl::StatusOr<StrokeInputBatch> batch = StrokeInputBatch::Create({input});
  ASSERT_THAT(batch, IsOk());

  StrokeInput replacement = input;
  replacement.tool_type = StrokeInput::ToolType::kMouse;
  replacement.tilt = StrokeInput::kNoTilt;

  EXPECT_THAT(batch->Set(0, replacement), IsOk());
  EXPECT_THAT(*batch, StrokeInputBatchIsArray({replacement}));
}

TEST(StrokeInputBatchTest, SetReplacingFirstValueOfMany) {
  std::vector<StrokeInput> input_vector =
      MakeValidTestInputSequence(StrokeInput::ToolType::kTouch);
  auto initial_inputs = absl::MakeSpan(&input_vector[1], 3);

  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(initial_inputs);
    ASSERT_THAT(batch, IsOk());

    StrokeInput replacement = input_vector[0];
    EXPECT_THAT(batch->Set(0, replacement), IsOk());

    EXPECT_THAT(*batch, StrokeInputBatchIsArray({replacement, initial_inputs[1],
                                                 initial_inputs[2]}));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(initial_inputs);
    ASSERT_THAT(batch, IsOk());

    // Attempt to replace first value with an incompatible input because it has
    // no orientation.
    StrokeInput replacement = input_vector[0];
    ASSERT_TRUE(replacement.HasOrientation());
    replacement.orientation = StrokeInput::kNoOrientation;
    EXPECT_THAT(
        batch->Set(0, replacement),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("orientation")));

    EXPECT_THAT(*batch, StrokeInputBatchIsArray(initial_inputs));
  }
}

TEST(StrokeInputBatchTest, SetReplacingLastValueOfMany) {
  std::vector<StrokeInput> input_vector =
      MakeValidTestInputSequence(StrokeInput::ToolType::kStylus);
  auto initial_inputs = absl::MakeSpan(&input_vector[0], 3);

  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(initial_inputs);
    ASSERT_THAT(batch, IsOk());

    StrokeInput replacement = input_vector[initial_inputs.size()];
    EXPECT_THAT(batch->Set(batch->Size() - 1, replacement), IsOk());

    EXPECT_THAT(*batch,
                StrokeInputBatchIsArray(
                    {initial_inputs[0], initial_inputs[1], replacement}));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(initial_inputs);
    ASSERT_THAT(batch, IsOk());

    // Attempt to replace first value with an incompatible input because it has
    // a different tool type.
    StrokeInput replacement = input_vector[initial_inputs.size()];
    replacement.tool_type = StrokeInput::ToolType::kMouse;

    EXPECT_THAT(
        batch->Set(2, replacement),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tool_type")));

    EXPECT_THAT(*batch, StrokeInputBatchIsArray(initial_inputs));
  }
}

TEST(StrokeInputBatchTest, Clear) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  absl::StatusOr<StrokeInputBatch> batch = StrokeInputBatch::Create(
      input_vector, /*noise_seed=*/12345, /*base_paint_animation_phase=*/0.75f);
  ASSERT_THAT(batch, IsOk());

  ASSERT_FALSE(batch->IsEmpty());
  ASSERT_EQ(batch->Size(), input_vector.size());
  ASSERT_TRUE(batch->HasPressure());
  ASSERT_TRUE(batch->HasTilt());
  ASSERT_TRUE(batch->HasOrientation());
  ASSERT_TRUE(batch->HasBarrelTwist());
  ASSERT_EQ(batch->GetToolType(), StrokeInput::ToolType::kStylus);
  EXPECT_EQ(batch->GetNoiseSeed(), 12345u);
  EXPECT_EQ(batch->GetBasePaintAnimationPhase(), 0.75f);

  batch->Clear();
  // Batch should now be empty, the tool type should be unknown, and noise seed
  // and base animation phase should be reset to their default values.
  EXPECT_TRUE(batch->IsEmpty());
  EXPECT_EQ(batch->Size(), 0);
  ASSERT_FALSE(batch->HasPressure());
  ASSERT_FALSE(batch->HasTilt());
  ASSERT_FALSE(batch->HasOrientation());
  ASSERT_FALSE(batch->HasBarrelTwist());
  EXPECT_EQ(batch->GetToolType(), StrokeInput::ToolType::kUnknown);
  EXPECT_EQ(batch->GetNoiseSeed(), 0u);
  EXPECT_EQ(batch->GetBasePaintAnimationPhase(), 0.0f);
}

TEST(StrokeInputBatchTest, AppendAfterClear) {
  std::vector<StrokeInput> input_vector =
      MakeValidTestInputSequence(StrokeInput::ToolType::kStylus);
  auto initial_inputs = absl::MakeSpan(&input_vector[1], 3);

  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(initial_inputs);
    ASSERT_THAT(batch, IsOk());
    ASSERT_FALSE(batch->IsEmpty());

    // Clear and then append with same format
    batch->Clear();
    StrokeInput input = input_vector[0];
    EXPECT_THAT(batch->Append(input), IsOk());
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({input}));
    EXPECT_EQ(batch->GetToolType(), StrokeInput::ToolType::kStylus);
    EXPECT_TRUE(batch->HasPressure());
    EXPECT_TRUE(batch->HasTilt());
    EXPECT_TRUE(batch->HasOrientation());
    EXPECT_TRUE(batch->HasBarrelTwist());
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(input_vector);
    ASSERT_THAT(batch, IsOk());
    ASSERT_FALSE(batch->IsEmpty());

    // Clear and then append with a different format
    batch->Clear();

    StrokeInput input = input_vector[0];
    input.tool_type = StrokeInput::ToolType::kMouse;
    input.tilt = StrokeInput::kNoTilt;
    EXPECT_THAT(batch->Append(input), IsOk());

    EXPECT_THAT(*batch, StrokeInputBatchIsArray({input}));
    EXPECT_EQ(batch->GetToolType(), StrokeInput::ToolType::kMouse);
    EXPECT_TRUE(batch->HasPressure());
    EXPECT_FALSE(batch->HasTilt());
    EXPECT_TRUE(batch->HasOrientation());
    EXPECT_TRUE(batch->HasBarrelTwist());
  }
}

TEST(StrokeInputBatchTest, ClearOnEmpty) {
  StrokeInputBatch batch;
  batch.Clear();
  EXPECT_TRUE(batch.IsEmpty());
}

TEST(StrokeInputBatchTest, ClearAfterCopy) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create(input_vector);
  ASSERT_THAT(batch, IsOk());

  StrokeInputBatch copied_batch = *batch;
  EXPECT_THAT(copied_batch, StrokeInputBatchEq(*batch));

  batch->Clear();
  EXPECT_TRUE(batch->IsEmpty());
  EXPECT_THAT(copied_batch, StrokeInputBatchIsArray(input_vector));
}

TEST(StrokeInputTest, HasOptionalFields) {
  {
    StrokeInputBatch batch;

    // Test HasPressure returns true when first value has pressure
    StrokeInput input = MakeValidTestInput();
    ASSERT_TRUE(input.HasPressure());

    EXPECT_THAT(batch.Append(input), IsOk());
    EXPECT_TRUE(batch.HasPressure());
  }
  {
    StrokeInputBatch batch;

    // Test HasPressure returns false when first value doesn't have pressure
    StrokeInput input = MakeValidTestInput();
    input.pressure = -1;

    EXPECT_THAT(batch.Append(input), IsOk());
    EXPECT_FALSE(batch.HasPressure());
  }
  {
    StrokeInputBatch batch;

    // Test HasTilt returns true when first value has tilt
    StrokeInput input = MakeValidTestInput();
    ASSERT_TRUE(input.HasTilt());

    EXPECT_THAT(batch.Append(input), IsOk());
    EXPECT_TRUE(batch.HasTilt());
  }
  {
    StrokeInputBatch batch;

    // Test HasTilt returns false when first value doesn't have tilt
    StrokeInput input = MakeValidTestInput();
    input.tilt = StrokeInput::kNoTilt;

    EXPECT_THAT(batch.Append(input), IsOk());
    EXPECT_FALSE(batch.HasTilt());
  }
  {
    StrokeInputBatch batch;

    // Test HasOrientation returns true when first value has orientation
    StrokeInput input = MakeValidTestInput();
    ASSERT_TRUE(input.HasOrientation());

    EXPECT_THAT(batch.Append(input), IsOk());
    EXPECT_TRUE(batch.HasOrientation());
  }
  {
    StrokeInputBatch batch;

    // Test HasOrientation returns false when first value doesn't have
    // orientation
    StrokeInput input = MakeValidTestInput();
    input.orientation = StrokeInput::kNoOrientation;

    EXPECT_THAT(batch.Append(input), IsOk());
    EXPECT_FALSE(batch.HasOrientation());
  }
  {
    StrokeInputBatch batch;

    // Test HasBarrelTwist returns true when first value has barrel twist
    StrokeInput input = MakeValidTestInput();
    ASSERT_TRUE(input.HasBarrelTwist());

    EXPECT_THAT(batch.Append(input), IsOk());
    EXPECT_TRUE(batch.HasBarrelTwist());
  }
  {
    StrokeInputBatch batch;

    // Test HasBarrelTwist returns false when first value doesn't have barrel
    // twist
    StrokeInput input = MakeValidTestInput();
    input.barrel_twist = StrokeInput::kNoBarrelTwist;

    EXPECT_THAT(batch.Append(input), IsOk());
    EXPECT_FALSE(batch.HasBarrelTwist());
  }
}

TEST(StrokeInputBatchTest, StrokeUnitLengthBelowValidRange) {
  StrokeInputBatch batch;
  StrokeInput input = MakeValidTestInput();
  input.stroke_unit_length = PhysicalDistance::Centimeters(-1);
  EXPECT_THAT(batch.Append(input), StatusIs(absl::StatusCode::kInvalidArgument,
                                            HasSubstr("stroke_unit_length")));
  EXPECT_TRUE(batch.IsEmpty());
  EXPECT_EQ(batch.GetToolType(), StrokeInput::ToolType::kUnknown);
  EXPECT_FALSE(batch.HasStrokeUnitLength());
}

TEST(StrokeInputBatchTest, PressureAboveValidRange) {
  StrokeInputBatch batch;
  // Valid pressure should be in the range [0, 1], setting to 2.
  StrokeInput input = MakeValidTestInput();
  input.pressure = 2;
  EXPECT_THAT(batch.Append(input), StatusIs(absl::StatusCode::kInvalidArgument,
                                            HasSubstr("pressure")));
  EXPECT_TRUE(batch.IsEmpty());
  EXPECT_EQ(batch.GetToolType(), StrokeInput::ToolType::kUnknown);
}

TEST(StrokeInputBatchTest, PressureBelowValidRange) {
  StrokeInputBatch batch;
  // Valid pressure should be in the range [0, 1], setting to -0.5.
  StrokeInput input = MakeValidTestInput();
  input.pressure = -0.5;

  EXPECT_THAT(batch.Append(input), StatusIs(absl::StatusCode::kInvalidArgument,
                                            HasSubstr("pressure")));
  EXPECT_TRUE(batch.IsEmpty());
  EXPECT_EQ(batch.GetToolType(), StrokeInput::ToolType::kUnknown);
}

TEST(StrokeInputBatchTest, TiltAboveValidRange) {
  StrokeInputBatch batch;
  // Valid tilt should be in the range [0, π/2], setting to 4.
  StrokeInput input = MakeValidTestInput();
  input.tilt = Angle::Radians(4);

  EXPECT_THAT(batch.Append(input),
              StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tilt")));
  EXPECT_TRUE(batch.IsEmpty());
  EXPECT_EQ(batch.GetToolType(), StrokeInput::ToolType::kUnknown);
}

TEST(StrokeInputBatchTest, TiltBelowValidRange) {
  StrokeInputBatch batch;
  // Valid tilt should be in the range [0, π/2], setting to -2.
  StrokeInput input = MakeValidTestInput();
  input.tilt = Angle::Radians(-2);

  EXPECT_THAT(batch.Append(input),
              StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tilt")));
  EXPECT_TRUE(batch.IsEmpty());
  EXPECT_EQ(batch.GetToolType(), StrokeInput::ToolType::kUnknown);
}

TEST(StrokeInputBatchTest, OrientationAboveValidRange) {
  StrokeInputBatch batch;
  // Valid orientation should be in the range [0, 2π), setting to 10.
  StrokeInput input = MakeValidTestInput();
  input.orientation = Angle::Radians(10.f);

  EXPECT_THAT(batch.Append(input), StatusIs(absl::StatusCode::kInvalidArgument,
                                            HasSubstr("orientation")));
  EXPECT_TRUE(batch.IsEmpty());
  EXPECT_EQ(batch.GetToolType(), StrokeInput::ToolType::kUnknown);
}

TEST(StrokeInputBatchTest, OrientationBelowValidRange) {
  StrokeInputBatch batch;
  // Valid orientation should be in the range [0, 2π), setting to -3.
  StrokeInput input = MakeValidTestInput();
  input.orientation = Angle::Radians(-3.f);

  EXPECT_THAT(batch.Append(input), StatusIs(absl::StatusCode::kInvalidArgument,
                                            HasSubstr("orientation")));
  EXPECT_TRUE(batch.IsEmpty());
  EXPECT_EQ(batch.GetToolType(), StrokeInput::ToolType::kUnknown);
}

TEST(StrokeInputBatchTest, BarrelTwistAboveValidRange) {
  StrokeInputBatch batch;
  // Valid barrel twist should be in the range [0, 2π), setting to 10.
  StrokeInput input = MakeValidTestInput();
  input.barrel_twist = Angle::Radians(10.f);

  EXPECT_THAT(batch.Append(input), StatusIs(absl::StatusCode::kInvalidArgument,
                                            HasSubstr("barrel_twist")));
  EXPECT_TRUE(batch.IsEmpty());
  EXPECT_EQ(batch.GetToolType(), StrokeInput::ToolType::kUnknown);
}

TEST(StrokeInputBatchTest, BarrelTwistBelowValidRange) {
  StrokeInputBatch batch;
  // Valid barrel twist should be in the range [0, 2π), setting to -3.
  StrokeInput input = MakeValidTestInput();
  input.barrel_twist = Angle::Radians(-3.f);

  EXPECT_THAT(batch.Append(input), StatusIs(absl::StatusCode::kInvalidArgument,
                                            HasSubstr("barrel_twist")));
  EXPECT_TRUE(batch.IsEmpty());
  EXPECT_EQ(batch.GetToolType(), StrokeInput::ToolType::kUnknown);
}

TEST(StrokeInputBatchTest, ToolTypeNonEnumeratorValue) {
  StrokeInputBatch batch;
  // Valid tool type must be one of the enumerator values.
  StrokeInput input = MakeValidTestInput();
  input.tool_type = static_cast<StrokeInput::ToolType>(99);

  EXPECT_THAT(batch.Append(input), StatusIs(absl::StatusCode::kInvalidArgument,
                                            HasSubstr("tool_type")));
  EXPECT_TRUE(batch.IsEmpty());
  EXPECT_EQ(batch.GetToolType(), StrokeInput::ToolType::kUnknown);
}

TEST(StrokeInputBatchTest, AppendWithOnlyXChange) {
  StrokeInputBatch batch;
  StrokeInput first = MakeValidTestInput();

  ASSERT_THAT(batch.Append(first), IsOk());
  // Make sure that we still pass if at least one of xyt changes.
  StrokeInput second = first;
  second.position.x += 1;
  EXPECT_THAT(batch.Append(second), IsOk());
  EXPECT_THAT(batch, StrokeInputBatchIsArray({first, second}));
}

TEST(StrokeInputBatchTest, AppendWithOnlyYChange) {
  StrokeInputBatch batch;
  StrokeInput first = MakeValidTestInput();

  ASSERT_THAT(batch.Append(first), IsOk());
  // Make sure that we still pass if at least one of xyt changes.
  StrokeInput second = first;
  second.position.y += 1;
  EXPECT_THAT(batch.Append(second), IsOk());
  EXPECT_THAT(batch, StrokeInputBatchIsArray({first, second}));
}

TEST(StrokeInputBatchTest, AppendWithOnlyTChange) {
  StrokeInputBatch batch;
  StrokeInput first = MakeValidTestInput();

  ASSERT_THAT(batch.Append(first), IsOk());
  // Make sure that we still pass if at least one of xyt changes.
  StrokeInput second = first;
  second.elapsed_time = first.elapsed_time + Duration32::Seconds(1);
  EXPECT_THAT(batch.Append(second), IsOk());
  EXPECT_THAT(batch, StrokeInputBatchIsArray({first, second}));
}

void CanAppendAnyValidStrokeInputToAnEmptyBatch(const StrokeInput& input) {
  StrokeInputBatch batch;
  EXPECT_THAT(batch.Append(input), IsOk());
  EXPECT_EQ(batch.Size(), 1);
  EXPECT_THAT(batch.First(), StrokeInputEq(input));
  EXPECT_THAT(batch.Last(), StrokeInputEq(input));
}
FUZZ_TEST(StrokeInputBatchTest, CanAppendAnyValidStrokeInputToAnEmptyBatch)
    .WithDomains(ValidStrokeInput());

TEST(StrokeInputBatchTest, SetNonFiniteValueOnSingleInputBatch) {
  StrokeInput input = MakeValidTestInput();

  absl::StatusOr<StrokeInputBatch> batch = StrokeInputBatch::Create({input});
  ASSERT_THAT(batch, IsOk());
  ASSERT_THAT(*batch, StrokeInputBatchIsArray({input}));

  EXPECT_THAT(
      batch->Set(0, {.position = {std::numeric_limits<float>::infinity(), 0}}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("must be finite")));
  EXPECT_THAT(*batch, StrokeInputBatchIsArray({input}));
}

TEST(StrokeInputBatchTest, SetCausingDecreasingTime) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  auto initial_inputs = absl::MakeSpan(&input_vector[1], 3);

  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(initial_inputs);
    ASSERT_THAT(batch, IsOk());
    ASSERT_GT(input_vector[4].elapsed_time, batch->Last().elapsed_time);

    EXPECT_THAT(batch->Set(1, input_vector[4]),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("elapsed_time")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray(initial_inputs));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(initial_inputs);
    ASSERT_THAT(batch, IsOk());
    ASSERT_LT(input_vector[0].elapsed_time, batch->Get(0).elapsed_time);

    EXPECT_THAT(batch->Set(1, input_vector[0]),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("elapsed_time")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray(initial_inputs));
  }
}

TEST(StrokeInputBatchTest, AppendDecreasingTime) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();

  absl::StatusOr<StrokeInputBatch> batch = StrokeInputBatch::Create(
      {input_vector[0], input_vector[1], input_vector[3]});
  ASSERT_THAT(batch, IsOk());

  ASSERT_GT(batch->Last().elapsed_time, input_vector[2].elapsed_time);
  EXPECT_THAT(
      batch->Append(input_vector[2]),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("elapsed_time")));
  EXPECT_THAT(*batch, StrokeInputBatchIsArray(
                          {input_vector[0], input_vector[1], input_vector[3]}));
}

TEST(StrokeInputBatchTest, NonFiniteValues) {
  {
    // Passing in an infinite value for x should fail.
    StrokeInput input = MakeValidTestInput();
    input.position.x = std::numeric_limits<float>::infinity();

    EXPECT_THAT(StrokeInputBatch::Create({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("StrokeInput::position")));

    StrokeInputBatch batch;
    EXPECT_THAT(batch.Append(input),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("StrokeInput::position")));
    EXPECT_TRUE(batch.IsEmpty());

    EXPECT_THAT(batch.Append({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("StrokeInput::position")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    // Passing in a NaN value for x should fail.
    StrokeInput input = MakeValidTestInput();
    input.position.x = std::nanf("");

    EXPECT_THAT(StrokeInputBatch::Create({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("StrokeInput::position")));

    StrokeInputBatch batch;
    EXPECT_THAT(batch.Append(input),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("StrokeInput::position")));
    EXPECT_TRUE(batch.IsEmpty());

    EXPECT_THAT(batch.Append({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("StrokeInput::position")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    // Passing in an infinite value for y should fail.
    StrokeInput input = MakeValidTestInput();
    input.position.y = std::numeric_limits<float>::infinity();

    EXPECT_THAT(StrokeInputBatch::Create({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("StrokeInput::position")));

    StrokeInputBatch batch;
    EXPECT_THAT(batch.Append(input),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("StrokeInput::position")));
    EXPECT_TRUE(batch.IsEmpty());

    EXPECT_THAT(batch.Append({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("StrokeInput::position")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    // Passing in a NaN value for y should fail.
    StrokeInput input = MakeValidTestInput();
    input.position.y = std::nanf("");

    EXPECT_THAT(StrokeInputBatch::Create({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("StrokeInput::position")));

    StrokeInputBatch batch;
    EXPECT_THAT(batch.Append(input),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("StrokeInput::position")));
    EXPECT_TRUE(batch.IsEmpty());

    EXPECT_THAT(batch.Append({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("StrokeInput::position")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    // Passing in an infinite value for elapsed_time should fail.
    StrokeInput input = MakeValidTestInput();
    input.elapsed_time = Duration32::Infinite();

    EXPECT_THAT(StrokeInputBatch::Create({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("elapsed_time")));

    StrokeInputBatch batch;
    EXPECT_THAT(batch.Append(input),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("elapsed_time")));
    EXPECT_TRUE(batch.IsEmpty());

    EXPECT_THAT(batch.Append({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("elapsed_time")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    // Passing in an infinite value for stroke_unit_length should fail.
    StrokeInput input = MakeValidTestInput();
    input.stroke_unit_length =
        PhysicalDistance::Centimeters(std::numeric_limits<float>::infinity());

    EXPECT_THAT(StrokeInputBatch::Create({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("stroke_unit_length")));

    StrokeInputBatch batch;
    EXPECT_THAT(batch.Append(input),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("stroke_unit_length")));
    EXPECT_TRUE(batch.IsEmpty());

    EXPECT_THAT(batch.Append({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("stroke_unit_length")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    StrokeInputBatch batch;
    // Passing in a NaN value for stroke_unit_length should fail.
    StrokeInput input = MakeValidTestInput();
    input.stroke_unit_length = PhysicalDistance::Centimeters(std::nanf(""));
    EXPECT_THAT(batch.Append(input),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("stroke_unit_length")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    // Passing in an infinite value for pressure should fail.
    StrokeInput input = MakeValidTestInput();
    input.pressure = std::numeric_limits<float>::infinity();

    EXPECT_THAT(
        StrokeInputBatch::Create({input}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("pressure")));

    StrokeInputBatch batch;
    EXPECT_THAT(
        batch.Append(input),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("pressure")));
    EXPECT_TRUE(batch.IsEmpty());

    EXPECT_THAT(
        batch.Append({input}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("pressure")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    StrokeInputBatch batch;
    // Passing in a NaN value for pressure should fail.
    StrokeInput input = MakeValidTestInput();
    input.pressure = std::nanf("");
    EXPECT_THAT(
        batch.Append(input),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("pressure")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    // Passing in an infinite value for tilt should fail.
    StrokeInput input = MakeValidTestInput();
    input.tilt = Angle::Radians(std::numeric_limits<float>::infinity());

    EXPECT_THAT(
        StrokeInputBatch::Create({input}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tilt")));

    StrokeInputBatch batch;
    EXPECT_THAT(
        batch.Append(input),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tilt")));
    EXPECT_TRUE(batch.IsEmpty());

    EXPECT_THAT(
        batch.Append({input}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tilt")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    // Passing in a NaN value for tilt should fail.
    StrokeInput input = MakeValidTestInput();
    input.tilt = Angle::Radians(std::nanf(""));

    EXPECT_THAT(
        StrokeInputBatch::Create({input}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tilt")));

    StrokeInputBatch batch;
    EXPECT_THAT(
        batch.Append(input),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tilt")));
    EXPECT_TRUE(batch.IsEmpty());

    EXPECT_THAT(
        batch.Append({input}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tilt")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    // Passing in an infinite value for orientation should fail.
    StrokeInput input = MakeValidTestInput();
    input.orientation = Angle::Radians(std::numeric_limits<float>::infinity());

    EXPECT_THAT(
        StrokeInputBatch::Create({input}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("orientation")));

    StrokeInputBatch batch;
    EXPECT_THAT(
        batch.Append(input),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("orientation")));
    EXPECT_TRUE(batch.IsEmpty());

    EXPECT_THAT(
        batch.Append({input}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("orientation")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    // Passing in a NaN value for orientation should fail.
    StrokeInput input = MakeValidTestInput();
    input.orientation = Angle::Radians(std::nanf(""));

    EXPECT_THAT(
        StrokeInputBatch::Create({input}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("orientation")));

    StrokeInputBatch batch;
    EXPECT_THAT(
        batch.Append(input),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("orientation")));
    EXPECT_TRUE(batch.IsEmpty());

    EXPECT_THAT(
        batch.Append({input}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("orientation")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    // Passing in an infinite value for barrel twist should fail.
    StrokeInput input = MakeValidTestInput();
    input.barrel_twist = Angle::Radians(std::numeric_limits<float>::infinity());

    EXPECT_THAT(StrokeInputBatch::Create({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("barrel_twist")));

    StrokeInputBatch batch;
    EXPECT_THAT(batch.Append(input),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("barrel_twist")));
    EXPECT_TRUE(batch.IsEmpty());

    EXPECT_THAT(batch.Append({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("barrel_twist")));
    EXPECT_TRUE(batch.IsEmpty());
  }
  {
    // Passing in a NaN value for barrel twist should fail.
    StrokeInput input = MakeValidTestInput();
    input.barrel_twist = Angle::Radians(std::nanf(""));

    EXPECT_THAT(StrokeInputBatch::Create({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("barrel_twist")));

    StrokeInputBatch batch;
    EXPECT_THAT(batch.Append(input),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("barrel_twist")));
    EXPECT_TRUE(batch.IsEmpty());

    EXPECT_THAT(batch.Append({input}),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("barrel_twist")));
    EXPECT_TRUE(batch.IsEmpty());
  }
}

TEST(StrokeInputBatchTest, AppendSpanWithChangedFormatFails) {
  {
    std::vector<StrokeInput> input_vector =
        MakeValidTestInputSequence(StrokeInput::ToolType::kMouse);
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0]});
    ASSERT_THAT(batch, IsOk());

    // Next input has a different tool type:
    StrokeInput changed_tool_type = input_vector[1];
    changed_tool_type.tool_type = StrokeInput::ToolType::kTouch;

    EXPECT_THAT(
        batch->Append(changed_tool_type),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tool_type")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({input_vector[0]}));
  }
  {
    std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0]});
    ASSERT_THAT(batch, IsOk());

    // Next input has a different stroke_unit_length:
    StrokeInput changed_stroke_unit_length = input_vector[1];
    changed_stroke_unit_length.stroke_unit_length +=
        PhysicalDistance::Centimeters(0.1);

    EXPECT_THAT(batch->Append(changed_stroke_unit_length),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("stroke_unit_length")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({input_vector[0]}));
  }
  {
    // Original input has pressure set
    std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
    ASSERT_TRUE(input_vector[0].HasPressure());
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0]});
    ASSERT_THAT(batch, IsOk());

    // Next input has no value for pressure, append should fail.
    StrokeInput no_pressure = input_vector[1];
    no_pressure.pressure = -1;

    EXPECT_THAT(
        batch->Append(no_pressure),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("pressure")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({input_vector[0]}));
  }
  {
    std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
    input_vector[0].pressure = -1;
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0]});
    ASSERT_THAT(batch, IsOk());

    // Next input has a value for pressure, append should fail.
    StrokeInput with_pressure = input_vector[1];
    ASSERT_TRUE(with_pressure.HasPressure());

    EXPECT_THAT(
        batch->Append(with_pressure),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("pressure")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({input_vector[0]}));
  }
  {
    // Original input has tilt set
    std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
    ASSERT_TRUE(input_vector[0].HasTilt());
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0]});
    ASSERT_THAT(batch, IsOk());

    // Next input has no value for tilt, append should fail.
    StrokeInput no_tilt = input_vector[1];
    no_tilt.tilt = StrokeInput::kNoTilt;

    EXPECT_THAT(
        batch->Append(no_tilt),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tilt")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({input_vector[0]}));
  }
  {
    std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
    input_vector[0].tilt = StrokeInput::kNoTilt;
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0]});
    ASSERT_THAT(batch, IsOk());

    // Next input has a value for tilt, append should fail.
    StrokeInput with_tilt = input_vector[1];
    ASSERT_TRUE(with_tilt.HasTilt());

    EXPECT_THAT(
        batch->Append(with_tilt),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tilt")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({input_vector[0]}));
  }
  {
    // Original input has orientation set
    std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
    ASSERT_TRUE(input_vector[0].HasOrientation());
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0]});
    ASSERT_THAT(batch, IsOk());

    // Next input has no value for orientation, append should fail.
    StrokeInput no_orientation = input_vector[1];
    no_orientation.orientation = StrokeInput::kNoOrientation;

    EXPECT_THAT(
        batch->Append(no_orientation),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("orientation")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({input_vector[0]}));
  }
  {
    // Original input doesn't have orientation set
    std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
    input_vector[0].orientation = StrokeInput::kNoOrientation;
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0]});
    ASSERT_THAT(batch, IsOk());

    // Next input has a value for orientation, append should fail.
    StrokeInput with_orientation = input_vector[1];
    ASSERT_TRUE(with_orientation.HasOrientation());

    EXPECT_THAT(
        batch->Append(with_orientation),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("orientation")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({input_vector[0]}));
  }
  {
    // Original input has barrel twist set
    std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
    ASSERT_TRUE(input_vector[0].HasBarrelTwist());
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0]});
    ASSERT_THAT(batch, IsOk());

    // Next input has no value for barrel twist, append should fail.
    StrokeInput no_barrel_twist = input_vector[1];
    no_barrel_twist.barrel_twist = StrokeInput::kNoBarrelTwist;

    EXPECT_THAT(batch->Append(no_barrel_twist),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("barrel_twist")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({input_vector[0]}));
  }
  {
    // Original input doesn't have barrel twist set
    std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
    input_vector[0].barrel_twist = StrokeInput::kNoBarrelTwist;
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0]});
    ASSERT_THAT(batch, IsOk());

    // Next input has a value for barrel twist, append should fail.
    StrokeInput with_barrel_twist = input_vector[1];
    ASSERT_TRUE(with_barrel_twist.HasBarrelTwist());

    EXPECT_THAT(batch->Append(with_barrel_twist),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("barrel_twist")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({input_vector[0]}));
  }
}

TEST(StrokeInputBatchTest, AppendRepeatedPositionAndTime) {
  StrokeInputBatch batch;

  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  ASSERT_THAT(batch.Append(input_vector), IsOk());

  // Adding the last input again, thus repeating an xyt triplet should fail.
  EXPECT_THAT(
      batch.Append(input_vector.back()),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("duplicate")));
  EXPECT_THAT(batch, StrokeInputBatchIsArray(input_vector));
}

TEST(StrokeInputBatchTest, SetCausingRepeatedPositionAndTime) {
  StrokeInputBatch batch;
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();

  ASSERT_THAT(batch.Append(input_vector), IsOk());

  // Replacing the second value with the third or first would create a
  // duplicated triplet and thus should fail.
  EXPECT_THAT(
      batch.Set(1, input_vector[2]),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("duplicate")));
  EXPECT_THAT(batch, StrokeInputBatchIsArray(input_vector));

  EXPECT_THAT(
      batch.Set(1, input_vector[0]),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("duplicate")));
  EXPECT_THAT(batch, StrokeInputBatchIsArray(input_vector));
}

TEST(StrokeInputBatchTest, AppendInvalidSpan) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0], input_vector[1]});
    ASSERT_THAT(batch, IsOk());
    // Append Span where first StrokeInput repeats last existing x, y,
    // elapsed_time
    EXPECT_THAT(
        batch->Append({input_vector[1], input_vector[1], input_vector[2]}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("duplicate")));
    EXPECT_THAT(*batch,
                StrokeInputBatchIsArray({input_vector[0], input_vector[1]}));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0], input_vector[1]});
    ASSERT_THAT(batch, IsOk());
    // Append Span where two StrokeInputBatch repeat x, y, elapsed_time
    EXPECT_THAT(
        batch->Append({input_vector[2], input_vector[3], input_vector[3],
                       input_vector[4]}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("duplicate")));
    EXPECT_THAT(*batch,
                StrokeInputBatchIsArray({input_vector[0], input_vector[1]}));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0], input_vector[2]});
    ASSERT_THAT(batch, IsOk());
    // Append Span where first StrokeInput has decreasing elapsed_time to
    // existing last entry
    EXPECT_THAT(
        batch->Append({input_vector[1], input_vector[3], input_vector[4]}),
        StatusIs(absl::StatusCode::kInvalidArgument,
                 HasSubstr("non-decreasing `elapsed_time`")));
    EXPECT_THAT(*batch,
                StrokeInputBatchIsArray({input_vector[0], input_vector[2]}));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0], input_vector[1]});
    ASSERT_THAT(batch, IsOk());
    // Append Span containing decreasing `elapsed_time`.
    EXPECT_THAT(
        batch->Append({input_vector[3], input_vector[2], input_vector[4]}),
        StatusIs(absl::StatusCode::kInvalidArgument,
                 HasSubstr("non-decreasing `elapsed_time`")));
    EXPECT_THAT(*batch,
                StrokeInputBatchIsArray({input_vector[0], input_vector[1]}));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0], input_vector[1]});
    ASSERT_THAT(batch, IsOk());
    // Append Span with different optional fields from what is in the batch.
    StrokeInput no_pressure[2] = {input_vector[2], input_vector[3]};
    no_pressure[0].pressure = -1;
    no_pressure[1].pressure = -1;

    EXPECT_THAT(
        batch->Append(no_pressure),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("all or none")));
    EXPECT_THAT(*batch,
                StrokeInputBatchIsArray({input_vector[0], input_vector[1]}));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({input_vector[0], input_vector[1]});
    ASSERT_THAT(batch, IsOk());
    // Append Span with inconsistent optional fields.
    StrokeInput no_pressure = input_vector[3];
    no_pressure.pressure = -1;

    EXPECT_THAT(
        batch->Append({input_vector[2], no_pressure, input_vector[4]}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("all or none")));
    EXPECT_THAT(*batch,
                StrokeInputBatchIsArray({input_vector[0], input_vector[1]}));
  }
}

TEST(StrokeInputBatchTest, AppendBatch) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();

  absl::StatusOr<StrokeInputBatch> first_batch =
      StrokeInputBatch::Create(absl::MakeSpan(&input_vector[0], 3));
  ASSERT_THAT(first_batch, IsOk());

  StrokeInputBatch batch;
  EXPECT_THAT(batch.Append(*first_batch), IsOk());
  EXPECT_THAT(batch, StrokeInputBatchEq(*first_batch));
  EXPECT_THAT(batch,
              StrokeInputBatchIsArray(absl::MakeSpan(&input_vector[0], 3)));

  absl::StatusOr<StrokeInputBatch> second_batch = StrokeInputBatch::Create(
      absl::MakeSpan(&input_vector[3], input_vector.size() - 3));
  ASSERT_THAT(second_batch, IsOk());

  EXPECT_THAT(batch.Append(*second_batch), IsOk());
  EXPECT_THAT(batch, StrokeInputBatchIsArray(input_vector));
}

TEST(StrokeInputBatchTest, AppendSelfEmpty) {
  StrokeInputBatch batch;
  EXPECT_THAT(batch.Append(batch), IsOk());
  EXPECT_TRUE(batch.IsEmpty());
}

TEST(StrokeInputBatchTest, AppendSelf) {
  StrokeInput first = MakeValidTestInput();
  StrokeInput second = first;
  second.position.x += 5;

  absl::StatusOr<StrokeInputBatch> batch = StrokeInputBatch::Create(
      {first, second}, /*noise_seed=*/42, /*base_paint_animation_phase=*/0.25f);
  ASSERT_THAT(batch, IsOk());

  // `Create` reserves exact capacity, so appending itself forces reallocation.
  EXPECT_THAT(batch->Append(*batch), IsOk());
  EXPECT_THAT(*batch, StrokeInputBatchIsArray({first, second, first, second}));
  EXPECT_EQ(batch->GetNoiseSeed(), 42u);
  EXPECT_EQ(batch->GetBasePaintAnimationPhase(), 0.25f);

  // Appending to itself while sharing copy-on-write storage leaves the copy
  // unchanged.
  StrokeInputBatch shared_copy = *batch;
  EXPECT_THAT(batch->Append(*batch), IsOk());
  EXPECT_THAT(shared_copy,
              StrokeInputBatchIsArray({first, second, first, second}));
  EXPECT_THAT(*batch, StrokeInputBatchIsArray({first, second, first, second,
                                               first, second, first, second}));
}

TEST(StrokeInputBatchTest, AppendSelfInvalid) {
  {
    StrokeInput input = MakeValidTestInput();
    absl::StatusOr<StrokeInputBatch> batch = StrokeInputBatch::Create({input});
    ASSERT_THAT(batch, IsOk());
    EXPECT_THAT(
        batch->Append(*batch),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("duplicate")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({input}));
  }
  {
    std::vector<StrokeInput> inputs = MakeValidTestInputSequence();
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({inputs[0], inputs[1]});
    ASSERT_THAT(batch, IsOk());
    EXPECT_THAT(batch->Append(*batch),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("non-decreasing `elapsed_time`")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({inputs[0], inputs[1]}));
  }
}

TEST(StrokeInputBatchTest, AppendIncompatibleBatch) {
  std::vector<StrokeInput> input_vector =
      MakeValidTestInputSequence(StrokeInput::ToolType::kTouch);
  auto initial_inputs = absl::MakeSpan(&input_vector[0], 3);

  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(initial_inputs);
    ASSERT_THAT(batch, IsOk());

    // Try to append a batch with a different tool type.
    StrokeInput changed_tool_type = input_vector[3];
    changed_tool_type.tool_type = StrokeInput::ToolType::kUnknown;
    absl::StatusOr<StrokeInputBatch> batch_to_append =
        StrokeInputBatch::Create({changed_tool_type});
    ASSERT_THAT(batch_to_append, IsOk());

    EXPECT_THAT(
        batch->Append(*batch_to_append),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tool_type")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray(initial_inputs));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(initial_inputs);
    ASSERT_THAT(batch, IsOk());
    ASSERT_TRUE(batch->HasPressure());

    // Try to append a batch without pressure
    StrokeInput no_pressure = input_vector[3];
    no_pressure.pressure = -1;
    absl::StatusOr<StrokeInputBatch> batch_to_append =
        StrokeInputBatch::Create({no_pressure});
    ASSERT_THAT(batch_to_append, IsOk());

    EXPECT_THAT(
        batch->Append(*batch_to_append),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("all or none")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray(initial_inputs));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(initial_inputs);
    ASSERT_THAT(batch, IsOk());
    ASSERT_TRUE(batch->HasTilt());

    // Try to append a batch without tilt
    StrokeInput no_tilt = input_vector[3];
    no_tilt.tilt = StrokeInput::kNoTilt;
    absl::StatusOr<StrokeInputBatch> batch_to_append =
        StrokeInputBatch::Create({no_tilt});
    ASSERT_THAT(batch_to_append, IsOk());

    EXPECT_THAT(
        batch->Append(*batch_to_append),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("all or none")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray(initial_inputs));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(initial_inputs);
    ASSERT_THAT(batch, IsOk());
    ASSERT_TRUE(batch->HasOrientation());

    // Try to append a batch without orientation
    StrokeInput no_orientation = input_vector[3];
    no_orientation.orientation = StrokeInput::kNoOrientation;
    absl::StatusOr<StrokeInputBatch> batch_to_append =
        StrokeInputBatch::Create({no_orientation});
    ASSERT_THAT(batch_to_append, IsOk());

    EXPECT_THAT(
        batch->Append(*batch_to_append),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("all or none")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray(initial_inputs));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(initial_inputs);
    ASSERT_THAT(batch, IsOk());
    ASSERT_TRUE(batch->HasBarrelTwist());

    // Try to append a batch without barrel twist
    StrokeInput no_barrel_twist = input_vector[3];
    no_barrel_twist.barrel_twist = StrokeInput::kNoBarrelTwist;
    absl::StatusOr<StrokeInputBatch> batch_to_append =
        StrokeInputBatch::Create({no_barrel_twist});
    ASSERT_THAT(batch_to_append, IsOk());

    EXPECT_THAT(
        batch->Append(*batch_to_append),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("all or none")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray(initial_inputs));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch = StrokeInputBatch::Create(
        {input_vector[0], input_vector[1], input_vector[3]});
    ASSERT_THAT(batch, IsOk());

    // Try to append a batch with lower initial `elapsed_time`.
    absl::StatusOr<StrokeInputBatch> batch_to_append =
        StrokeInputBatch::Create({input_vector[2]});
    ASSERT_THAT(batch_to_append, IsOk());

    EXPECT_THAT(batch->Append(*batch_to_append),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("non-decreasing `elapsed_time`")));
    EXPECT_THAT(*batch,
                StrokeInputBatchIsArray(
                    {input_vector[0], input_vector[1], input_vector[3]}));
  }
}

TEST(StrokeInputBatchTest, EraseWithZeroCount) {
  std::vector<StrokeInput> test_inputs = MakeValidTestInputSequence();
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create(test_inputs);
  ASSERT_THAT(batch, IsOk());
  batch->Erase(1, 0);
  EXPECT_THAT(*batch, StrokeInputBatchIsArray(test_inputs));
}

TEST(StrokeInputBatchTest, EraseWithStartPlusCountLessThanSize) {
  std::vector<StrokeInput> test_inputs = MakeValidTestInputSequence();
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create(test_inputs);
  ASSERT_THAT(batch, IsOk());
  batch->Erase(1, 2);
  EXPECT_THAT(*batch, StrokeInputBatchIsArray(
                          {test_inputs[0], test_inputs[3], test_inputs[4]}));
}

TEST(StrokeInputBatchTest, EraseWithStartPlusCountGreaterThanSize) {
  std::vector<StrokeInput> test_inputs = MakeValidTestInputSequence();
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(test_inputs);
    ASSERT_THAT(batch, IsOk());
    batch->Erase(1, batch->Size());
    EXPECT_THAT(*batch, StrokeInputBatchIsArray({test_inputs[0]}));
  }

  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create(test_inputs);
    ASSERT_THAT(batch, IsOk());
    batch->Erase(3);
    EXPECT_THAT(*batch, StrokeInputBatchIsArray(
                            {test_inputs[0], test_inputs[1], test_inputs[2]}));
  }
}

TEST(StrokeInputBatchTest, EraseWithStartEqualToSize) {
  std::vector<StrokeInput> test_inputs = MakeValidTestInputSequence();
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create(test_inputs);
  ASSERT_THAT(batch, IsOk());

  batch->Erase(test_inputs.size(), 0);
  EXPECT_THAT(*batch, StrokeInputBatchIsArray(test_inputs));

  batch->Erase(test_inputs.size(), 4);
  EXPECT_THAT(*batch, StrokeInputBatchIsArray(test_inputs));

  batch->Erase(test_inputs.size());
  EXPECT_THAT(*batch, StrokeInputBatchIsArray(test_inputs));
}

TEST(StrokeInputBatchTest, EraseAll) {
  absl::StatusOr<StrokeInputBatch> batch = StrokeInputBatch::Create(
      MakeValidTestInputSequence(StrokeInput::ToolType::kStylus),
      /*noise_seed=*/12345, /*base_paint_animation_phase=*/0.75f);
  ASSERT_THAT(batch, IsOk());
  batch->Erase(0, batch->Size());
  EXPECT_TRUE(batch->IsEmpty());
  EXPECT_EQ(batch->GetToolType(), StrokeInput::ToolType::kUnknown);
  // Unlike `Clear()`, `Erase()` does not reset the noise seed or base animation
  // phase, even if all inputs get erased.
  EXPECT_EQ(batch->GetNoiseSeed(), 12345u);
  EXPECT_EQ(batch->GetBasePaintAnimationPhase(), 0.75f);
}

TEST(StrokeInputBatchTest, EraseWithNoPressure) {
  std::vector<StrokeInput> test_inputs = {
      {.position = {10, 20},
       .elapsed_time = Duration32::Seconds(5),
       .pressure = StrokeInput::kNoPressure,
       .tilt = Angle::Radians(1),
       .orientation = Angle::Radians(2),
       .barrel_twist = Angle::Radians(3)},
      {.position = {10, 23},
       .elapsed_time = Duration32::Seconds(6),
       .pressure = StrokeInput::kNoPressure,
       .tilt = Angle::Radians(0.9),
       .orientation = Angle::Radians(0.9),
       .barrel_twist = Angle::Radians(2)},
      {.position = {10, 23},
       .elapsed_time = Duration32::Seconds(7),
       .pressure = StrokeInput::kNoPressure,
       .tilt = Angle::Radians(0.8),
       .orientation = Angle::Radians(1.1),
       .barrel_twist = Angle::Radians(1)}};
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create(test_inputs);
  ASSERT_THAT(batch, IsOk());
  batch->Erase(0, 1);
  EXPECT_THAT(*batch,
              StrokeInputBatchIsArray({test_inputs[1], test_inputs[2]}));
}

TEST(StrokeInputBatchTest, EraseWithNoTilt) {
  std::vector<StrokeInput> test_inputs = {
      {.position = {10, 20},
       .elapsed_time = Duration32::Seconds(5),
       .pressure = 0.4,
       .tilt = StrokeInput::kNoTilt,
       .orientation = Angle::Radians(2),
       .barrel_twist = Angle::Radians(3)},
      {.position = {10, 23},
       .elapsed_time = Duration32::Seconds(6),
       .pressure = 0.3,
       .tilt = StrokeInput::kNoTilt,
       .orientation = Angle::Radians(0.9),
       .barrel_twist = Angle::Radians(2)},
      {.position = {10, 23},
       .elapsed_time = Duration32::Seconds(7),
       .pressure = 0.5,
       .tilt = StrokeInput::kNoTilt,
       .orientation = Angle::Radians(1.1),
       .barrel_twist = Angle::Radians(1)},
  };
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create(test_inputs);
  ASSERT_THAT(batch, IsOk());
  batch->Erase(1, 1);
  EXPECT_THAT(*batch,
              StrokeInputBatchIsArray({test_inputs[0], test_inputs[2]}));
}

TEST(StrokeInputBatchTest, EraseWithNoOrientation) {
  std::vector<StrokeInput> test_inputs = {
      {.position = {10, 20},
       .elapsed_time = Duration32::Seconds(5),
       .pressure = 0.4,
       .tilt = Angle::Radians(1),
       .orientation = StrokeInput::kNoOrientation,
       .barrel_twist = Angle::Radians(3)},
      {.position = {10, 23},
       .elapsed_time = Duration32::Seconds(6),
       .pressure = 0.3,
       .tilt = Angle::Radians(0.9),
       .orientation = StrokeInput::kNoOrientation,
       .barrel_twist = Angle::Radians(2)},
      {.position = {10, 23},
       .elapsed_time = Duration32::Seconds(7),
       .pressure = 0.5,
       .tilt = Angle::Radians(0.8),
       .orientation = StrokeInput::kNoOrientation,
       .barrel_twist = Angle::Radians(1)}};
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create(test_inputs);
  ASSERT_THAT(batch, IsOk());
  batch->Erase(2, 1);
  EXPECT_THAT(*batch,
              StrokeInputBatchIsArray({test_inputs[0], test_inputs[1]}));
}

TEST(StrokeInputBatchTest, EraseWithNoBarrelTwist) {
  std::vector<StrokeInput> test_inputs = {
      {.position = {10, 20},
       .elapsed_time = Duration32::Seconds(5),
       .pressure = 0.4,
       .tilt = Angle::Radians(1),
       .orientation = Angle::Radians(2),
       .barrel_twist = StrokeInput::kNoBarrelTwist},
      {.position = {10, 23},
       .elapsed_time = Duration32::Seconds(6),
       .pressure = 0.3,
       .tilt = Angle::Radians(0.9),
       .orientation = Angle::Radians(0.9),
       .barrel_twist = StrokeInput::kNoBarrelTwist},
      {.position = {10, 23},
       .elapsed_time = Duration32::Seconds(7),
       .pressure = 0.5,
       .tilt = Angle::Radians(0.8),
       .orientation = Angle::Radians(1.1),
       .barrel_twist = StrokeInput::kNoBarrelTwist}};
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create(test_inputs);
  ASSERT_THAT(batch, IsOk());
  batch->Erase(1, 1);
  EXPECT_THAT(*batch,
              StrokeInputBatchIsArray({test_inputs[0], test_inputs[2]}));
}

TEST(StrokeInputBatch, GetDurationOnEmptyInput) {
  StrokeInputBatch batch;
  EXPECT_EQ(batch.GetDuration(), Duration32::Zero());
}

TEST(StrokeInputBatch, GetDuration) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  auto batch = StrokeInputBatch::Create(input_vector);
  ASSERT_THAT(batch, IsOk());

  EXPECT_EQ(batch->GetDuration(), input_vector.back().elapsed_time -
                                      input_vector.front().elapsed_time);
}

TEST(StrokeInputBatch, DeepCopy) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  auto batch = StrokeInputBatch::Create(input_vector);
  ASSERT_THAT(batch, IsOk());
  // Make the copy
  StrokeInputBatch copied_batch = batch->MakeDeepCopy();

  // Initially the two batches contain the same thing
  EXPECT_THAT(copied_batch, StrokeInputBatchEq(*batch));

  // Empty the original batch
  batch->Clear();

  // Clearing the original should not have changed the copied batch
  EXPECT_THAT(copied_batch, Not(StrokeInputBatchEq(*batch)));
  EXPECT_THAT(copied_batch, StrokeInputBatchIsArray(input_vector));

  // Adding another item to the copied batch
  ASSERT_THAT(copied_batch.Append(
                  {.tool_type = StrokeInput::ToolType::kStylus,
                   .position = {4, 3.2},
                   .elapsed_time = Duration32::Seconds(10),
                   .stroke_unit_length = PhysicalDistance::Centimeters(0.1),
                   .pressure = 1.0,
                   .tilt = Angle::Radians(1.3),
                   .orientation = Angle::Radians(1.5),
                   .barrel_twist = Angle::Radians(1.7)}),
              IsOk());

  // The original batch should still be empty
  EXPECT_TRUE(batch->IsEmpty());
}

TEST(StrokeInputBatchDeathTest, SetWithIndexOutOfBounds) {
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create(MakeValidTestInputSequence());
  ASSERT_THAT(batch, IsOk());
  EXPECT_DEATH_IF_SUPPORTED(auto status = batch->Set(batch->Size(), {}), "");
}

TEST(StrokeInputBatchDeathTest, GetWithIndexOutOfBounds) {
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create(MakeValidTestInputSequence());
  ASSERT_THAT(batch, IsOk());
  EXPECT_DEATH_IF_SUPPORTED(batch->Get(batch->Size()), "");
}

TEST(StrokeInputBatchDeathTest, FirstOnEmptyBatch) {
  StrokeInputBatch batch;
  EXPECT_DEATH_IF_SUPPORTED(batch.First(), "");
}

TEST(StrokeInputBatchDeathTest, LastOnEmptyBatch) {
  StrokeInputBatch batch;
  EXPECT_DEATH_IF_SUPPORTED(batch.Last(), "");
}

TEST(StrokeInputBatchDeathTest, EraseWithStartOutOfBounds) {
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create(MakeValidTestInputSequence());
  ASSERT_THAT(batch, IsOk());
  EXPECT_DEATH_IF_SUPPORTED(batch->Erase(batch->Size() + 1, 1), "");
}

TEST(StrokeInputBatchDeathTest, EraseWithNegativeStart) {
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create(MakeValidTestInputSequence());
  ASSERT_THAT(batch, IsOk());
  EXPECT_DEATH_IF_SUPPORTED(batch->Erase(-1, 1), "");
}

TEST(StrokeInputBatchDeathTest, EraseWithNegativeCount) {
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create(MakeValidTestInputSequence());
  ASSERT_THAT(batch, IsOk());
  EXPECT_DEATH_IF_SUPPORTED(batch->Erase(1, -1), "");
}

TEST(StrokeInputBatchTest, AppendRangeToEmptyBatch) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  absl::StatusOr<StrokeInputBatch> source_batch =
      StrokeInputBatch::Create(input_vector);
  ASSERT_THAT(source_batch, IsOk());

  StrokeInputBatch batch;
  EXPECT_THAT(batch.Append(*source_batch, 1, 4), IsOk());
  EXPECT_THAT(batch,
              StrokeInputBatchIsArray(absl::MakeSpan(&input_vector[1], 3)));
}

TEST(StrokeInputBatchTest, AppendRangeToNonEmptyBatch) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  absl::StatusOr<StrokeInputBatch> source_batch =
      StrokeInputBatch::Create(input_vector);
  ASSERT_THAT(source_batch, IsOk());

  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create({input_vector[0]});
  ASSERT_THAT(batch, IsOk());
  EXPECT_THAT(batch->Append(*source_batch, 1, 3), IsOk());
  EXPECT_THAT(*batch,
              StrokeInputBatchIsArray(absl::MakeSpan(&input_vector[0], 3)));
}

TEST(StrokeInputBatchTest, AppendEmptyRange) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  absl::StatusOr<StrokeInputBatch> source_batch =
      StrokeInputBatch::Create(input_vector);
  ASSERT_THAT(source_batch, IsOk());

  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create({input_vector[0]});
  ASSERT_THAT(batch, IsOk());
  EXPECT_THAT(batch->Append(*source_batch, 2, 2), IsOk());
  EXPECT_THAT(*batch, StrokeInputBatchIsArray({input_vector[0]}));
}

TEST(StrokeInputBatchTest, AppendFullRange) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  absl::StatusOr<StrokeInputBatch> source_batch =
      StrokeInputBatch::Create(input_vector);
  ASSERT_THAT(source_batch, IsOk());

  StrokeInputBatch batch;
  EXPECT_THAT(batch.Append(*source_batch, 0, source_batch->Size()), IsOk());
  EXPECT_THAT(batch, StrokeInputBatchEq(*source_batch));
}

TEST(StrokeInputBatchTest, AppendSelfRange) {
  StrokeInputBatch empty;
  EXPECT_THAT(empty.Append(empty, 0, 0), IsOk());
  EXPECT_TRUE(empty.IsEmpty());

  StrokeInput earlier = MakeValidTestInput();
  StrokeInput first_same_time = earlier;
  first_same_time.elapsed_time = earlier.elapsed_time + Duration32::Seconds(1);
  StrokeInput second_same_time = first_same_time;
  second_same_time.position.x += 5;

  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({earlier, first_same_time, second_same_time});
    ASSERT_THAT(batch, IsOk());
    EXPECT_THAT(batch->Append(*batch, 1, 2), IsOk());
    EXPECT_THAT(*batch,
                StrokeInputBatchIsArray({earlier, first_same_time,
                                         second_same_time, first_same_time}));
    EXPECT_THAT(batch->Append(*batch, 2, 2), IsOk());
    EXPECT_THAT(*batch,
                StrokeInputBatchIsArray({earlier, first_same_time,
                                         second_same_time, first_same_time}));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({earlier, first_same_time, second_same_time});
    ASSERT_THAT(batch, IsOk());
    EXPECT_THAT(batch->Append(*batch, 1, 3), IsOk());
    EXPECT_THAT(*batch, StrokeInputBatchIsArray(
                            {earlier, first_same_time, second_same_time,
                             first_same_time, second_same_time}));
  }
  {
    absl::StatusOr<StrokeInputBatch> batch =
        StrokeInputBatch::Create({earlier, first_same_time, second_same_time});
    ASSERT_THAT(batch, IsOk());
    EXPECT_THAT(batch->Append(*batch, 0, 2),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("non-decreasing `elapsed_time`")));
    EXPECT_THAT(
        batch->Append(*batch, 2, 3),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("duplicate")));
    EXPECT_THAT(*batch, StrokeInputBatchIsArray(
                            {earlier, first_same_time, second_same_time}));
  }
}

TEST(StrokeInputBatchTest, AppendRangeWithoutOptionalAttributes) {
  StrokeInputBatch batch;
  absl::StatusOr<StrokeInputBatch> source_batch =
      StrokeInputBatch::Create({{.tool_type = StrokeInput::ToolType::kStylus,
                                 .position = {10, 20},
                                 .elapsed_time = Duration32::Seconds(5)},
                                {.tool_type = StrokeInput::ToolType::kStylus,
                                 .position = {20, 30},
                                 .elapsed_time = Duration32::Seconds(5)},
                                {.tool_type = StrokeInput::ToolType::kStylus,
                                 .position = {30, 40},
                                 .elapsed_time = Duration32::Seconds(5)}});
  ASSERT_THAT(source_batch, IsOk());
  EXPECT_THAT(batch.Append(*source_batch, 1, 2), IsOk());
  EXPECT_THAT(batch, StrokeInputBatchIsArray({source_batch->Get(1)}));
}

TEST(StrokeInputBatchTest, AppendRangeWithDecreasingTime) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  absl::StatusOr<StrokeInputBatch> source_batch =
      StrokeInputBatch::Create(input_vector);
  ASSERT_THAT(source_batch, IsOk());

  // Attempt to append a range that fails validation due to non-decreasing
  // `elapsed_time`.
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create({input_vector[3]});
  ASSERT_THAT(batch, IsOk());
  EXPECT_THAT(batch->Append(*source_batch, 1, 3),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("non-decreasing `elapsed_time`")));
  EXPECT_THAT(*batch, StrokeInputBatchIsArray({input_vector[3]}));
}

TEST(StrokeInputBatchTest, AppendRangeWithIncompatibleFormat) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  absl::StatusOr<StrokeInputBatch> source_batch =
      StrokeInputBatch::Create(input_vector);
  ASSERT_THAT(source_batch, IsOk());

  // Append a range with an incompatible format.
  absl::StatusOr<StrokeInputBatch> batch =
      StrokeInputBatch::Create({input_vector[0]});
  ASSERT_THAT(batch, IsOk());

  std::vector<StrokeInput> different_format_vector =
      MakeValidTestInputSequence(StrokeInput::ToolType::kMouse);
  absl::StatusOr<StrokeInputBatch> different_format_batch =
      StrokeInputBatch::Create(different_format_vector);
  ASSERT_THAT(different_format_batch, IsOk());

  EXPECT_THAT(
      batch->Append(*different_format_batch, 1, 3),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tool_type")));
  EXPECT_THAT(*batch, StrokeInputBatchIsArray({input_vector[0]}));
}

TEST(StrokeInputBatchTest, AppendRangeWithIndexOutOfBounds) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  absl::StatusOr<StrokeInputBatch> source_batch =
      StrokeInputBatch::Create(input_vector);
  ASSERT_THAT(source_batch, IsOk());

  StrokeInputBatch batch;
  EXPECT_DEATH_IF_SUPPORTED(auto status = batch.Append(*source_batch, -1, 1),
                            "");
  EXPECT_DEATH_IF_SUPPORTED(
      auto status = batch.Append(*source_batch, 0, source_batch->Size() + 1),
      "");
  EXPECT_DEATH_IF_SUPPORTED(auto status = batch.Append(*source_batch, 5, 0),
                            "");
}

TEST(StrokeInputBatchTest, AbslHash) {
  StrokeInputBatch empty_batch;
  StrokeInputBatch one_input_batch;
  ASSERT_THAT(one_input_batch.Append(MakeValidTestInput()), IsOk());

  absl::StatusOr<StrokeInputBatch> multi_input_batch =
      StrokeInputBatch::Create(MakeValidTestInputSequence());
  ASSERT_THAT(multi_input_batch, IsOk());

  absl::StatusOr<StrokeInputBatch> different_tool_batch =
      StrokeInputBatch::Create(
          MakeValidTestInputSequence(StrokeInput::ToolType::kMouse));
  ASSERT_THAT(different_tool_batch, IsOk());

  std::vector<StrokeInput> no_pressure_inputs = MakeValidTestInputSequence();
  for (auto& input : no_pressure_inputs) {
    input.pressure = StrokeInput::kNoPressure;
  }
  absl::StatusOr<StrokeInputBatch> no_pressure_batch =
      StrokeInputBatch::Create(no_pressure_inputs);
  ASSERT_THAT(no_pressure_batch, IsOk());

  std::vector<StrokeInput> no_tilt_inputs = MakeValidTestInputSequence();
  for (auto& input : no_tilt_inputs) {
    input.tilt = StrokeInput::kNoTilt;
  }
  absl::StatusOr<StrokeInputBatch> no_tilt_batch =
      StrokeInputBatch::Create(no_tilt_inputs);
  ASSERT_THAT(no_tilt_batch, IsOk());

  std::vector<StrokeInput> no_orientation_inputs = MakeValidTestInputSequence();
  for (auto& input : no_orientation_inputs) {
    input.orientation = StrokeInput::kNoOrientation;
  }
  absl::StatusOr<StrokeInputBatch> no_orientation_batch =
      StrokeInputBatch::Create(no_orientation_inputs);
  ASSERT_THAT(no_orientation_batch, IsOk());

  std::vector<StrokeInput> no_barrel_twist_inputs =
      MakeValidTestInputSequence();
  for (auto& input : no_barrel_twist_inputs) {
    input.barrel_twist = StrokeInput::kNoBarrelTwist;
  }
  absl::StatusOr<StrokeInputBatch> no_barrel_twist_batch =
      StrokeInputBatch::Create(no_barrel_twist_inputs);
  ASSERT_THAT(no_barrel_twist_batch, IsOk());

  std::vector<StrokeInput> different_stroke_unit_length_inputs =
      MakeValidTestInputSequence();
  for (auto& input : different_stroke_unit_length_inputs) {
    input.stroke_unit_length = PhysicalDistance::Centimeters(0.2);
  }
  absl::StatusOr<StrokeInputBatch> different_stroke_unit_length_batch =
      StrokeInputBatch::Create(different_stroke_unit_length_inputs);
  ASSERT_THAT(different_stroke_unit_length_batch, IsOk());

  EXPECT_TRUE(absl::VerifyTypeImplementsAbslHashCorrectly(
      {empty_batch, one_input_batch, *multi_input_batch, *different_tool_batch,
       *no_pressure_batch, *no_tilt_batch, *no_orientation_batch,
       *no_barrel_twist_batch, *different_stroke_unit_length_batch}));
}

TEST(StrokeInputBatchTest, EqualityAndHashing) {
  std::vector<StrokeInput> input_vector = MakeValidTestInputSequence();
  absl::StatusOr<StrokeInputBatch> batch1 =
      StrokeInputBatch::Create(input_vector);
  ASSERT_THAT(batch1, IsOk());

  // Copy constructor should share data.
  StrokeInputBatch batch2 = *batch1;
  EXPECT_EQ(*batch1, batch2);
  EXPECT_EQ(absl::HashOf(*batch1), absl::HashOf(batch2));

  // Deep copy should NOT share data.
  StrokeInputBatch batch3 = batch1->MakeDeepCopy();
  EXPECT_NE(*batch1, batch3);

  // Modification should trigger copy-on-write and make them unequal.
  StrokeInput input = MakeValidTestInput();
  input.elapsed_time =
      input_vector.back().elapsed_time + Duration32::Seconds(1);
  ASSERT_THAT(batch2.Append(input), IsOk());
  EXPECT_NE(*batch1, batch2);
}

}  // namespace
}  // namespace ink

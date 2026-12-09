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

#include "ink/storage/stroke_input_batch.h"

#include <cmath>
#include <limits>
#include <utility>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/log/absl_check.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/types/span.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/point.h"
#include "ink/storage/numeric_run.h"
#include "ink/storage/proto/stroke_input_batch.pb.h"
#include "ink/strokes/input/fuzz_domains.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/input/type_matchers.h"
#include "ink/types/duration.h"
#include "ink/types/iterator_range.h"
#include "ink/types/physical_distance.h"

namespace ink {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::ink::proto::CodedStrokeInputBatch;
using ::testing::ElementsAre;
using ::testing::FloatEq;
using ::testing::FloatNear;

class StrokeInputBatchTest : public ::testing::Test {
 public:
  void SetUp() override {
    input_proto_.mutable_x_stroke_space()->set_offset(10);
    input_proto_.mutable_x_stroke_space()->add_deltas(0);
    input_proto_.mutable_x_stroke_space()->add_deltas(-3);
    input_proto_.mutable_x_stroke_space()->add_deltas(1);
    input_proto_.mutable_y_stroke_space()->set_offset(3);
    input_proto_.mutable_y_stroke_space()->add_deltas(0);
    input_proto_.mutable_y_stroke_space()->add_deltas(1);
    input_proto_.mutable_y_stroke_space()->add_deltas(-2);
    input_proto_.mutable_elapsed_time_seconds()->set_scale(
        1e-3);  // deltas are millis
    input_proto_.mutable_elapsed_time_seconds()->add_deltas(0);
    input_proto_.mutable_elapsed_time_seconds()->add_deltas(500);
    input_proto_.mutable_elapsed_time_seconds()->add_deltas(500);
    input_proto_.mutable_pressure()->set_offset(0.0f);
    input_proto_.mutable_pressure()->set_scale(0.1f);
    input_proto_.mutable_pressure()->add_deltas(2);
    input_proto_.mutable_pressure()->add_deltas(1);
    input_proto_.mutable_pressure()->add_deltas(3);
    input_proto_.mutable_tilt()->set_offset(0.0f);
    input_proto_.mutable_tilt()->set_scale(0.1f);
    input_proto_.mutable_tilt()->add_deltas(4);
    input_proto_.mutable_tilt()->add_deltas(0);
    input_proto_.mutable_tilt()->add_deltas(1);
    input_proto_.mutable_orientation()->set_offset(0.0f);
    input_proto_.mutable_orientation()->set_scale(0.1f);
    input_proto_.mutable_orientation()->add_deltas(5);
    input_proto_.mutable_orientation()->add_deltas(1);
    input_proto_.mutable_orientation()->add_deltas(1);
    input_proto_.mutable_barrel_twist()->set_offset(0.0f);
    input_proto_.mutable_barrel_twist()->set_scale(0.1f);
    input_proto_.mutable_barrel_twist()->add_deltas(1);
    input_proto_.mutable_barrel_twist()->add_deltas(2);
    input_proto_.mutable_barrel_twist()->add_deltas(3);
    input_proto_.set_tool_type(CodedStrokeInputBatch::STYLUS);
    input_proto_.set_stroke_unit_length_in_centimeters(0.1);

    absl::StatusOr<StrokeInputBatch> input_batch = StrokeInputBatch::Create(
        {{.tool_type = StrokeInput::ToolType::kStylus,
          .position = {10, 3},
          .elapsed_time = Duration32::Zero(),
          .stroke_unit_length = PhysicalDistance::Centimeters(0.1),
          .pressure = 0.2,
          .tilt = Angle::Radians(0.4),
          .orientation = Angle::Radians(0.5),
          .barrel_twist = Angle::Radians(0.1)},
         {.tool_type = StrokeInput::ToolType::kStylus,
          .position = {7, 4},
          .elapsed_time = Duration32::Seconds(0.5f),
          .stroke_unit_length = PhysicalDistance::Centimeters(0.1),
          .pressure = 0.3,
          .tilt = Angle::Radians(0.4),
          .orientation = Angle::Radians(0.6),
          .barrel_twist = Angle::Radians(0.3)},
         {.tool_type = StrokeInput::ToolType::kStylus,
          .position = {8, 2},
          .elapsed_time = Duration32::Seconds(1.0f),
          .stroke_unit_length = PhysicalDistance::Centimeters(0.1),
          .pressure = 0.6,
          .tilt = Angle::Radians(0.5),
          .orientation = Angle::Radians(0.7),
          .barrel_twist = Angle::Radians(0.6)}});
    ABSL_CHECK_OK(input_batch);
    input_batch_ = *std::move(input_batch);
  }

 protected:
  CodedStrokeInputBatch input_proto_;
  StrokeInputBatch input_batch_;
};

TEST_F(StrokeInputBatchTest, DecodeInputs) {
  EXPECT_THAT(DecodeStrokeInputBatch(input_proto_),
              IsOkAndHolds(StrokeInputBatchEq(input_batch_)));
}

TEST_F(StrokeInputBatchTest, DecodeEmptyInputs) {
  CodedStrokeInputBatch empty_proto;
  EXPECT_THAT(DecodeStrokeInputBatch(empty_proto),
              IsOkAndHolds(StrokeInputBatchEq(StrokeInputBatch())));
}

TEST_F(StrokeInputBatchTest, EncodeInputs) {
  CodedStrokeInputBatch encoded_input_proto;
  EncodeStrokeInputBatch(input_batch_, encoded_input_proto);

  const float epsilon = 1e-3;
  EXPECT_THAT(
      DecodeFloatNumericRun(encoded_input_proto.x_stroke_space()),
      IsOkAndHolds(ElementsAre(FloatNear(10, epsilon), FloatNear(7, epsilon),
                               FloatNear(8, epsilon))));
  EXPECT_THAT(
      DecodeFloatNumericRun(encoded_input_proto.y_stroke_space()),
      IsOkAndHolds(ElementsAre(FloatNear(3, epsilon), FloatNear(4, epsilon),
                               FloatNear(2, epsilon))));
  EXPECT_THAT(DecodeFloatNumericRun(encoded_input_proto.elapsed_time_seconds()),
              IsOkAndHolds(ElementsAre(0.0f, 0.5f, 1.0f)));
  EXPECT_THAT(DecodeFloatNumericRun(encoded_input_proto.pressure()),
              IsOkAndHolds(ElementsAre(FloatNear(0.2f, epsilon),
                                       FloatNear(0.3f, epsilon),
                                       FloatNear(0.6f, epsilon))));
  EXPECT_THAT(DecodeFloatNumericRun(encoded_input_proto.tilt()),
              IsOkAndHolds(ElementsAre(FloatNear(0.4f, epsilon),
                                       FloatNear(0.4f, epsilon),
                                       FloatNear(0.5f, epsilon))));
  EXPECT_THAT(DecodeFloatNumericRun(encoded_input_proto.orientation()),
              IsOkAndHolds(ElementsAre(FloatNear(0.5f, epsilon),
                                       FloatNear(0.6f, epsilon),
                                       FloatNear(0.7f, epsilon))));
  EXPECT_THAT(DecodeFloatNumericRun(encoded_input_proto.barrel_twist()),
              IsOkAndHolds(ElementsAre(FloatNear(0.1f, epsilon),
                                       FloatNear(0.3f, epsilon),
                                       FloatNear(0.6f, epsilon))));

  EXPECT_NE(encoded_input_proto.x_stroke_space().scale(), 1.0f);
  EXPECT_NE(encoded_input_proto.y_stroke_space().scale(), 1.0f);
}

TEST_F(StrokeInputBatchTest, EncodeLargishPositions) {
  absl::StatusOr<StrokeInputBatch> input_batch =
      StrokeInputBatch::Create({{.tool_type = StrokeInput::ToolType::kStylus,
                                 .position = {0, 0},
                                 .elapsed_time = Duration32::Zero()},
                                {.tool_type = StrokeInput::ToolType::kStylus,
                                 .position = {4000, 0},
                                 .elapsed_time = Duration32::Seconds(0.5)},
                                {.tool_type = StrokeInput::ToolType::kStylus,
                                 .position = {0, 4000},
                                 .elapsed_time = Duration32::Seconds(1.0)}});
  ASSERT_THAT(input_batch, IsOk());

  CodedStrokeInputBatch encoded_input_proto;
  EncodeStrokeInputBatch(*input_batch, encoded_input_proto);

  EXPECT_THAT(DecodeFloatNumericRun(encoded_input_proto.x_stroke_space()),
              IsOkAndHolds(ElementsAre(FloatEq(0), FloatEq(4000), FloatEq(0))));
  EXPECT_THAT(DecodeFloatNumericRun(encoded_input_proto.y_stroke_space()),
              IsOkAndHolds(ElementsAre(FloatEq(0), FloatEq(0), FloatEq(4000))));
}

TEST_F(StrokeInputBatchTest, EncodeEmptyInputs) {
  // Start with a non-empty CodedStrokeInputBatch.
  CodedStrokeInputBatch input_proto;
  input_proto.mutable_x_stroke_space()->add_deltas(1);
  // Encoding an empty StrokeInputBatch should clear the CodedStrokeInputBatch.
  StrokeInputBatch empty_input_batch;
  EncodeStrokeInputBatch(empty_input_batch, input_proto);
  EXPECT_FALSE(input_proto.has_x_stroke_space());
}

TEST_F(StrokeInputBatchTest, EncodeEmptyInputsWithNoiseSeed) {
  CodedStrokeInputBatch input_proto;
  StrokeInputBatch empty_input_batch;
  empty_input_batch.SetNoiseSeed(12345);
  EncodeStrokeInputBatch(empty_input_batch, input_proto);
  EXPECT_FALSE(input_proto.has_x_stroke_space());
  EXPECT_EQ(input_proto.noise_seed(), 12345);
}

TEST_F(StrokeInputBatchTest, EncodeSingleInputPosition) {
  // Create a stroke with a single input point.
  absl::StatusOr<StrokeInputBatch> single_input_batch =
      StrokeInputBatch::Create(
          {{.position = {1.75, 2.25}, .elapsed_time = Duration32::Zero()}});
  ASSERT_THAT(single_input_batch, IsOk());

  // Encode the input.
  CodedStrokeInputBatch input_proto;
  EncodeStrokeInputBatch(*single_input_batch, input_proto);
  // The CodedStrokeInputBatch should be valid even though the envelope of input
  // positions is empty (we should avoid calculating an infinite scale).
  EXPECT_THAT(DecodeFloatNumericRun(input_proto.x_stroke_space()),
              IsOkAndHolds(ElementsAre(1.75f)));
  EXPECT_THAT(DecodeFloatNumericRun(input_proto.y_stroke_space()),
              IsOkAndHolds(ElementsAre(2.25f)));
  EXPECT_THAT(DecodeFloatNumericRun(input_proto.elapsed_time_seconds()),
              IsOkAndHolds(ElementsAre(0.f)));
  EXPECT_EQ(input_proto.x_stroke_space().scale(), 1.0f);
  EXPECT_EQ(input_proto.y_stroke_space().scale(), 1.0f);
}

TEST_F(StrokeInputBatchTest, EncodeLargeTimeValues) {
  absl::StatusOr<StrokeInputBatch> input_batch = StrokeInputBatch::Create(
      {{.tool_type = StrokeInput::ToolType::kStylus,
        .position = {10, 3},
        .elapsed_time = Duration32::Zero()},
       {.tool_type = StrokeInput::ToolType::kStylus,
        .position = {7, 4},
        .elapsed_time = Duration32::Seconds(20000.f)},
       {.tool_type = StrokeInput::ToolType::kStylus,
        .position = {8, 2},
        .elapsed_time = Duration32::Seconds(40000.f)}});
  ASSERT_THAT(input_batch, IsOk());

  CodedStrokeInputBatch input_proto;
  EncodeStrokeInputBatch(*input_batch, input_proto);

  EXPECT_THAT(DecodeFloatNumericRun(input_proto.elapsed_time_seconds()),
              IsOkAndHolds(ElementsAre(0.f, 20000.f, 40000.f)));
}

// Regression test for b/349965543
TEST_F(StrokeInputBatchTest, RoundTripInputsThatQuantizeTheSame) {
  // Create an input batch with all positions the same, but with distinct
  // timestamps, with the first two timestamps very close to each other, and the
  // third very far away.
  StrokeInput input1 = {.tool_type = StrokeInput::ToolType::kStylus,
                        .position = {0, 0},
                        .elapsed_time = Duration32::Seconds(0.f),
                        .pressure = 0.5};
  StrokeInput input2 = {.tool_type = StrokeInput::ToolType::kStylus,
                        .position = {0, 0},
                        .elapsed_time = Duration32::Seconds(1e-30f),
                        .pressure = 0.25};
  StrokeInput input3 = {.tool_type = StrokeInput::ToolType::kStylus,
                        .position = {0, 0},
                        .elapsed_time = Duration32::Seconds(1e30f),
                        .pressure = 0.75};
  absl::StatusOr<StrokeInputBatch> input_batch =
      StrokeInputBatch::Create({input1, input2, input3});
  ASSERT_THAT(input_batch, IsOk());

  CodedStrokeInputBatch input_proto;
  EncodeStrokeInputBatch(*input_batch, input_proto);

  // Because of quantization in the encoding, the first two timestamps will be
  // encoded as the same value.
  EXPECT_THAT(DecodeFloatNumericRun(input_proto.elapsed_time_seconds()),
              IsOkAndHolds(ElementsAre(0.f, 0.f, 1e30f)));

  // Duplicate XYT triples are forbidden by `StrokeInputBatch::Create` (it will
  // return an error), so in order to decode the whole `CodedStrokeInputBatch`
  // successfully, we instead drop the duplicate entry (even though it has a
  // different pressure value). This is unfortunate, but it's better than
  // completely failing to decode a proto that originated from a valid
  // `StrokeInputBatch`, and the encoding is already lossy.
  EXPECT_THAT(
      DecodeStrokeInputBatch(input_proto),
      IsOkAndHolds(ElementsAre(StrokeInputEq(input1), StrokeInputEq(input3))));
}

TEST_F(StrokeInputBatchTest, ClearPressureTiltOrientationTwist) {
  // Start the CodedStrokeInputBatch with non-empty
  // pressure/tilt/orientation/twist, so we can test that those get cleared.
  CodedStrokeInputBatch input_batch;
  input_batch.mutable_pressure()->add_deltas(1);
  input_batch.mutable_tilt()->add_deltas(1);
  input_batch.mutable_orientation()->add_deltas(1);
  input_batch.mutable_barrel_twist()->add_deltas(1);

  // Encode an StrokeInputBatch with no pressure/tilt/orientation/twist data.
  absl::StatusOr<StrokeInputBatch> inputs =
      StrokeInputBatch::Create({{.position = {1.75, 2.25},
                                 .elapsed_time = Duration32::Zero(),
                                 .pressure = StrokeInput::kNoPressure,
                                 .tilt = StrokeInput::kNoTilt,
                                 .orientation = StrokeInput::kNoOrientation,
                                 .barrel_twist = StrokeInput::kNoBarrelTwist}});
  ASSERT_THAT(inputs, IsOk());
  EncodeStrokeInputBatch(*inputs, input_batch);

  // The CodedStrokeInputBatch should now have position data, but the
  // pressure/tilt/orientation/twist data should have been cleared.
  EXPECT_TRUE(input_batch.has_x_stroke_space());
  EXPECT_TRUE(input_batch.has_y_stroke_space());
  EXPECT_TRUE(input_batch.has_elapsed_time_seconds());
  EXPECT_FALSE(input_batch.has_pressure());
  EXPECT_FALSE(input_batch.has_tilt());
  EXPECT_FALSE(input_batch.has_orientation());
  EXPECT_FALSE(input_batch.has_barrel_twist());
}

TEST_F(StrokeInputBatchTest, EncodeTinyPositionSpanRoundTripsWithoutOverflow) {
  constexpr float kMinNormal = std::numeric_limits<float>::min();
  constexpr float kDenormMin = std::numeric_limits<float>::denorm_min();
  for (const auto& [p0, p1] : std::vector<std::pair<Point, Point>>{
           {{0.f, 0.f}, {1e-37f, 1e-37f}},
           {{1e-37f, -2e-37f}, {2e-37f, -1e-37f}},
           {{0.f, 0.f}, {kDenormMin, kDenormMin}},
       }) {
    absl::StatusOr<StrokeInputBatch> batch = StrokeInputBatch::Create({
        {.position = p0, .elapsed_time = Duration32::Zero()},
        {.position = p1, .elapsed_time = Duration32::Seconds(1.f)},
    });
    ASSERT_THAT(batch, IsOk());

    CodedStrokeInputBatch proto;
    EncodeStrokeInputBatch(*batch, proto);
    EXPECT_TRUE(std::isfinite(proto.x_stroke_space().scale()));
    EXPECT_GE(proto.x_stroke_space().scale(), kMinNormal);
    EXPECT_TRUE(std::isfinite(proto.y_stroke_space().scale()));
    EXPECT_GE(proto.y_stroke_space().scale(), kMinNormal);

    absl::StatusOr<StrokeInputBatch> first = DecodeStrokeInputBatch(proto);
    ASSERT_THAT(first, IsOk());
    EncodeStrokeInputBatch(*first, proto);
    absl::StatusOr<StrokeInputBatch> second = DecodeStrokeInputBatch(proto);
    ASSERT_THAT(second, IsOk());
    EXPECT_THAT(*first, StrokeInputBatchEq(*second));
  }
}

TEST_F(StrokeInputBatchTest,
       EncodePositionsNearFloatMaxRoundTripsWithoutDecodeOverflow) {
  constexpr float kMax = std::numeric_limits<float>::max();
  absl::StatusOr<StrokeInputBatch> batch = StrokeInputBatch::Create({
      {.position = {9.864649e37f, 9.864649e37f},
       .elapsed_time = Duration32::Zero()},
      {.position = {kMax, kMax}, .elapsed_time = Duration32::Seconds(1.f)},
  });
  ASSERT_THAT(batch, IsOk());

  CodedStrokeInputBatch proto;
  EncodeStrokeInputBatch(*batch, proto);
  absl::StatusOr<StrokeInputBatch> first = DecodeStrokeInputBatch(proto);
  ASSERT_THAT(first, IsOk());

  EncodeStrokeInputBatch(*first, proto);
  absl::StatusOr<StrokeInputBatch> second = DecodeStrokeInputBatch(proto);
  ASSERT_THAT(second, IsOk());
  EXPECT_THAT(*first, StrokeInputBatchEq(*second));
}

TEST_F(StrokeInputBatchTest, EncodeLargeOffsetSmallSpanPreservesPrecision) {
  absl::StatusOr<StrokeInputBatch> batch = StrokeInputBatch::Create({
      {.position = {1e6f, 1e6f}, .elapsed_time = Duration32::Zero()},
      {.position = {1e6f + 0.0625f, 1e6f + 0.0625f},
       .elapsed_time = Duration32::Seconds(0.1f)},
      {.position = {1e6f + 0.125f, 1e6f + 0.125f},
       .elapsed_time = Duration32::Seconds(0.2f)},
      {.position = {1e6f + 0.1875f, 1e6f + 0.1875f},
       .elapsed_time = Duration32::Seconds(0.3f)},
  });
  ASSERT_THAT(batch, IsOk());

  CodedStrokeInputBatch proto;
  EncodeStrokeInputBatch(*batch, proto);
  EXPECT_THAT(DecodeFloatNumericRun(proto.x_stroke_space()),
              IsOkAndHolds(ElementsAre(FloatEq(1e6f), FloatEq(1e6f + 0.0625f),
                                       FloatEq(1e6f + 0.125f),
                                       FloatEq(1e6f + 0.1875f))));
  EXPECT_THAT(DecodeFloatNumericRun(proto.y_stroke_space()),
              IsOkAndHolds(ElementsAre(FloatEq(1e6f), FloatEq(1e6f + 0.0625f),
                                       FloatEq(1e6f + 0.125f),
                                       FloatEq(1e6f + 0.1875f))));
}

void DecodeStrokeInputBatchDoesNotCrashOnArbitraryInput(
    const CodedStrokeInputBatch& proto) {
  DecodeStrokeInputBatch(proto).IgnoreError();
}
FUZZ_TEST(StrokeInputBatchFuzzTest,
          DecodeStrokeInputBatchDoesNotCrashOnArbitraryInput);

void EncodeStrokeInputBatchDoesNotCrashOnArbitraryInput(
    const StrokeInputBatch& inputs) {
  CodedStrokeInputBatch proto;
  EncodeStrokeInputBatch(inputs, proto);
}
FUZZ_TEST(StrokeInputBatchFuzzTest,
          EncodeStrokeInputBatchDoesNotCrashOnArbitraryInput)
    .WithDomains(ArbitraryStrokeInputBatch());

void StrokeInputBatchRoundTrip(const StrokeInputBatch& inputs) {
  CodedStrokeInputBatch proto;
  EncodeStrokeInputBatch(inputs, proto);

  // Any proto that is the result of encoding a valid `StrokeInputBatch` should
  // decode successfully.
  absl::StatusOr<StrokeInputBatch> decoded = DecodeStrokeInputBatch(proto);
  ASSERT_THAT(decoded, IsOk());
  // Because of quantization, the decoded batch is not guaranteed to exactly
  // match the original.  However, some data should match exactly:
  EXPECT_EQ(decoded->GetToolType(), inputs.GetToolType());
  EXPECT_EQ(decoded->GetStrokeUnitLength(), inputs.GetStrokeUnitLength());
  EXPECT_EQ(decoded->GetNoiseSeed(), inputs.GetNoiseSeed());
}
FUZZ_TEST(StrokeInputBatchFuzzTest, StrokeInputBatchRoundTrip)
    .WithDomains(ArbitraryStrokeInputBatch());

void EncodeDecodeRoundtripIsIdempotent(const StrokeInputBatch& input) {
  CodedStrokeInputBatch proto;
  EncodeStrokeInputBatch(input, proto);
  absl::StatusOr<StrokeInputBatch> first_roundtrip =
      DecodeStrokeInputBatch(proto);
  ASSERT_THAT(first_roundtrip, IsOk());

  // While the first encoding may be lossy, the subsequent encoding/decoding
  // roundtrips should stabilize.

  EncodeStrokeInputBatch(*first_roundtrip, proto);
  absl::StatusOr<StrokeInputBatch> second_roundtrip =
      DecodeStrokeInputBatch(proto);
  ASSERT_THAT(second_roundtrip, IsOk());
  EXPECT_THAT(*first_roundtrip, StrokeInputBatchEq(*second_roundtrip));
}
FUZZ_TEST(StrokeInputBatchFuzzTest, EncodeDecodeRoundtripIsIdempotent)
    .WithDomains(ArbitraryStrokeInputBatch());

}  // namespace
}  // namespace ink

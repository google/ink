// Copyright 2026 Google LLC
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

#include "ink/strokes/internal/jni/stroke_input_batch_native.h"

#include <cstdint>
#include <limits>
#include <utility>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/status/status_matchers.h"
#include "ink/jni/internal/native_object_helper.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/internal/jni/strokes_types_native.h"
#include "ink/types/duration.h"

namespace ink::native {
namespace {

using ::absl_testing::IsOk;

void RecordThrow(void* pass_through, const void*) {
  *static_cast<bool*>(pass_through) = true;
}

TEST(StrokeInputBatchNativeTest, DurationAndElapsedTimeRoundTripTypicalValues) {
  ScopedNativePointer<StrokeInputBatch> batch(StrokeInputBatchNative_create());
  EXPECT_EQ(StrokeInputBatchNative_getDurationMillis(batch.Get()), 0);

  bool threw = false;
  ASSERT_TRUE(MutableStrokeInputBatchNative_appendSingle(
      &threw, batch.Get(), static_cast<int>(StrokeInput::ToolType::kStylus),
      /*x=*/0.0f, /*y=*/0.0f, /*elapsed_time_millis=*/0,
      /*stroke_unit_length_cm=*/0.0f, /*pressure=*/-1.0f, /*tilt=*/-1.0f,
      /*orientation=*/-1.0f, /*barrel_twist=*/-1.0f, &RecordThrow));
  ASSERT_TRUE(MutableStrokeInputBatchNative_appendSingle(
      &threw, batch.Get(), static_cast<int>(StrokeInput::ToolType::kStylus),
      /*x=*/1.0f, /*y=*/0.0f, /*elapsed_time_millis=*/33,
      /*stroke_unit_length_cm=*/0.0f, /*pressure=*/-1.0f, /*tilt=*/-1.0f,
      /*orientation=*/-1.0f, /*barrel_twist=*/-1.0f, &RecordThrow));
  ASSERT_FALSE(threw);

  EXPECT_EQ(
      StrokeInputBatchNative_getStrokeInput(batch.Get(), 1).elapsed_time_millis,
      33);
  EXPECT_EQ(StrokeInputBatchNative_getDurationMillis(batch.Get()), 33);
}

TEST(StrokeInputBatchNativeTest, DurationAndElapsedTimeSaturateOnInt64Max) {
  ScopedNativePointer<StrokeInputBatch> batch(StrokeInputBatchNative_create());
  bool threw = false;
  ASSERT_TRUE(MutableStrokeInputBatchNative_appendSingle(
      &threw, batch.Get(), static_cast<int>(StrokeInput::ToolType::kStylus),
      /*x=*/0.0f, /*y=*/0.0f, /*elapsed_time_millis=*/0,
      /*stroke_unit_length_cm=*/0.0f, /*pressure=*/-1.0f, /*tilt=*/-1.0f,
      /*orientation=*/-1.0f, /*barrel_twist=*/-1.0f, &RecordThrow));
  ASSERT_TRUE(MutableStrokeInputBatchNative_appendSingle(
      &threw, batch.Get(), static_cast<int>(StrokeInput::ToolType::kStylus),
      /*x=*/1.0f, /*y=*/0.0f,
      /*elapsed_time_millis=*/std::numeric_limits<int64_t>::max(),
      /*stroke_unit_length_cm=*/0.0f, /*pressure=*/-1.0f, /*tilt=*/-1.0f,
      /*orientation=*/-1.0f, /*barrel_twist=*/-1.0f, &RecordThrow));
  ASSERT_FALSE(threw);

  EXPECT_EQ(
      StrokeInputBatchNative_getStrokeInput(batch.Get(), 1).elapsed_time_millis,
      std::numeric_limits<int64_t>::max());
  EXPECT_EQ(StrokeInputBatchNative_getDurationMillis(batch.Get()),
            std::numeric_limits<int64_t>::max());
}

TEST(StrokeInputBatchNativeTest, DurationAndElapsedTimeSaturateOnMaxFloat) {
  StrokeInputBatch raw_batch;
  ASSERT_THAT(raw_batch.Append(StrokeInput{
                  .tool_type = StrokeInput::ToolType::kStylus,
                  .position = {0.0f, 0.0f},
                  .elapsed_time = Duration32::Zero(),
              }),
              IsOk());
  ASSERT_THAT(raw_batch.Append(StrokeInput{
                  .tool_type = StrokeInput::ToolType::kStylus,
                  .position = {1.0f, 0.0f},
                  .elapsed_time =
                      Duration32::Seconds(std::numeric_limits<float>::max()),
              }),
              IsOk());

  auto batch =
      ScopedNativePointer<StrokeInputBatch>::Create(std::move(raw_batch));
  EXPECT_EQ(
      StrokeInputBatchNative_getStrokeInput(batch.Get(), 1).elapsed_time_millis,
      std::numeric_limits<int64_t>::max());
  EXPECT_EQ(StrokeInputBatchNative_getDurationMillis(batch.Get()),
            std::numeric_limits<int64_t>::max());
}

}  // namespace
}  // namespace ink::native

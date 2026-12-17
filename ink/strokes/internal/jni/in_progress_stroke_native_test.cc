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

#include "ink/strokes/internal/jni/in_progress_stroke_native.h"

#include <cstdint>
#include <limits>
#include <utility>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_coat.h"
#include "ink/brush/brush_family.h"
#include "ink/color/color.h"
#include "ink/jni/internal/native_object_helper.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/internal/jni/in_progress_stroke_native_helper.h"
#include "ink/strokes/internal/jni/strokes_types_native.h"
#include "ink/types/duration.h"

namespace ink::native {
namespace {

using ::absl_testing::IsOk;

void RecordThrow(void* pass_through, const void*) {
  *static_cast<bool*>(pass_through) = true;
}

TEST(InProgressStrokeNativeTest, GetInputElapsedTimeSaturatesOnOverflow) {
  absl::StatusOr<BrushFamily> family =
      BrushFamily::Create({BrushCoat{}}, BrushFamily::PassthroughModel());
  ASSERT_THAT(family, IsOk());
  absl::StatusOr<Brush> brush =
      Brush::Create(*family, Color::Black(), /*size=*/10.0f, /*epsilon=*/0.1f);
  ASSERT_THAT(brush, IsOk());

  auto brush_handle = ScopedNativePointer<Brush>::Create(*brush);
  ScopedNativePointer<InProgressStrokeWrapper> stroke(
      InProgressStrokeNative_create());
  auto empty_inputs = ScopedNativePointer<StrokeInputBatch>::Create();

  for (const auto& [elapsed_time, expected_millis] : {
           std::pair{Duration32::Millis(33), int64_t{33}},
           std::pair{Duration32::Millis(std::numeric_limits<int64_t>::max()),
                     std::numeric_limits<int64_t>::max()},
           std::pair{Duration32::Seconds(std::numeric_limits<float>::max()),
                     std::numeric_limits<int64_t>::max()},
       }) {
    InProgressStrokeNative_start(stroke.Get(), brush_handle.Get(),
                                 /*noise_seed=*/0,
                                 /*base_animation_phase=*/0.0f);
    StrokeInputBatch real_inputs;
    ASSERT_THAT(real_inputs.Append(StrokeInput{
                    .tool_type = StrokeInput::ToolType::kStylus,
                    .position = {0.0f, 0.0f},
                    .elapsed_time = elapsed_time,
                }),
                IsOk());
    auto real_handle =
        ScopedNativePointer<StrokeInputBatch>::Create(std::move(real_inputs));

    bool threw = false;
    ASSERT_TRUE(InProgressStrokeNative_enqueueInputs(
        &threw, stroke.Get(), real_handle.Get(), empty_inputs.Get(),
        &RecordThrow));
    ASSERT_FALSE(threw);
    ASSERT_TRUE(InProgressStrokeNative_updateShape(
        &threw, stroke.Get(), std::numeric_limits<int64_t>::max(),
        &RecordThrow));
    ASSERT_FALSE(threw);
    ASSERT_EQ(InProgressStrokeNative_getInputCount(stroke.Get()), 1);
    EXPECT_EQ(
        InProgressStrokeNative_getInput(stroke.Get(), 0).elapsed_time_millis,
        expected_millis);
  }
}

}  // namespace
}  // namespace ink::native

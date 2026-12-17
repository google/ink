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

#include "ink/brush/internal/jni/brush_tip_native.h"

#include <cstdint>
#include <limits>

#include "gtest/gtest.h"
#include "ink/brush/brush_tip.h"
#include "ink/jni/internal/native_object_helper.h"
#include "ink/types/duration.h"

namespace ink::native {
namespace {

void RecordThrow(void* pass_through, const void*) {
  *static_cast<bool*>(pass_through) = true;
}

TEST(BrushTipNativeTest, ParticleGapDurationRoundTripsTypicalValues) {
  for (int64_t millis : {int64_t{0}, int64_t{33}}) {
    bool threw = false;
    int64_t tip_ptr = BrushTipNative_create(
        &threw, /*scale_x=*/1.0f, /*scale_y=*/1.0f, /*corner_rounding=*/1.0f,
        /*slant_degrees=*/0.0f, /*pinch=*/0.0f, /*rotation_degrees=*/0.0f,
        /*particle_gap_distance_scale=*/0.0f, millis,
        /*behavior_native_pointers=*/nullptr, /*num_behaviors=*/0,
        &RecordThrow);
    ASSERT_FALSE(threw);
    ScopedNativePointer<BrushTip> tip(tip_ptr);
    EXPECT_EQ(BrushTipNative_getParticleGapDurationMillis(tip.Get()), millis);
  }
}

TEST(BrushTipNativeTest, ParticleGapDurationSaturatesOnOverflow) {
  bool threw = false;
  int64_t tip_ptr = BrushTipNative_create(
      &threw, /*scale_x=*/1.0f, /*scale_y=*/1.0f, /*corner_rounding=*/1.0f,
      /*slant_degrees=*/0.0f, /*pinch=*/0.0f, /*rotation_degrees=*/0.0f,
      /*particle_gap_distance_scale=*/0.0f, std::numeric_limits<int64_t>::max(),
      /*behavior_native_pointers=*/nullptr, /*num_behaviors=*/0, &RecordThrow);
  ASSERT_FALSE(threw);
  ScopedNativePointer<BrushTip> tip(tip_ptr);
  EXPECT_EQ(BrushTipNative_getParticleGapDurationMillis(tip.Get()),
            std::numeric_limits<int64_t>::max());

  for (Duration32 duration :
       {Duration32::Seconds(1e20f),
        Duration32::Seconds(std::numeric_limits<float>::max()),
        Duration32::Infinite()}) {
    auto raw_tip = ScopedNativePointer<BrushTip>::Create(
        BrushTip{.particle_gap_duration = duration});
    EXPECT_EQ(BrushTipNative_getParticleGapDurationMillis(raw_tip.Get()),
              std::numeric_limits<int64_t>::max());
  }

  auto negative_tip = ScopedNativePointer<BrushTip>::Create(
      BrushTip{.particle_gap_duration = -Duration32::Infinite()});
  EXPECT_EQ(BrushTipNative_getParticleGapDurationMillis(negative_tip.Get()),
            std::numeric_limits<int64_t>::min());
}

}  // namespace
}  // namespace ink::native

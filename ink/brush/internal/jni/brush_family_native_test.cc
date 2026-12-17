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

#include "ink/brush/internal/jni/brush_family_native.h"

#include <cstdint>
#include <limits>

#include "gtest/gtest.h"
#include "ink/brush/brush_family.h"
#include "ink/jni/internal/native_object_helper.h"
#include "ink/types/duration.h"

namespace ink::native {
namespace {

TEST(BrushFamilyNativeTest, SlidingWindowRoundTripsTypicalValues) {
  ScopedNativePointer<BrushFamily::InputModel> model(
      InputModelNative_createSlidingWindowModel(
          /*window_size_millis=*/33, /*upsampling_frequency_hz=*/150));
  EXPECT_EQ(InputModelNative_getSlidingWindowDurationMillis(model.Get()), 33);
  EXPECT_EQ(InputModelNative_getSlidingUpsamplingFrequencyHz(model.Get()), 150);

  ScopedNativePointer<BrushFamily::InputModel> no_upsampling(
      InputModelNative_createSlidingWindowModel(
          /*window_size_millis=*/250, /*upsampling_frequency_hz=*/0));
  EXPECT_EQ(
      InputModelNative_getSlidingWindowDurationMillis(no_upsampling.Get()),
      250);
  EXPECT_EQ(
      InputModelNative_getSlidingUpsamplingFrequencyHz(no_upsampling.Get()), 0);
}

TEST(BrushFamilyNativeTest, SlidingWindowSaturatesMaxIntegerInputs) {
  ScopedNativePointer<BrushFamily::InputModel> model(
      InputModelNative_createSlidingWindowModel(
          std::numeric_limits<int64_t>::max(),
          std::numeric_limits<int>::max()));
  EXPECT_EQ(InputModelNative_getSlidingWindowDurationMillis(model.Get()),
            std::numeric_limits<int64_t>::max());
  EXPECT_EQ(InputModelNative_getSlidingUpsamplingFrequencyHz(model.Get()),
            std::numeric_limits<int>::max());

  ScopedNativePointer<BrushFamily::InputModel> min_window(
      InputModelNative_createSlidingWindowModel(
          std::numeric_limits<int64_t>::min(), 0));
  EXPECT_EQ(InputModelNative_getSlidingWindowDurationMillis(min_window.Get()),
            std::numeric_limits<int64_t>::min());
}

TEST(BrushFamilyNativeTest, SlidingWindowDurationSaturatesExtremeDurations) {
  constexpr float kMaxFloat = std::numeric_limits<float>::max();
  for (Duration32 duration :
       {Duration32::Seconds(1e20f), Duration32::Seconds(kMaxFloat),
        Duration32::Infinite()}) {
    auto model = ScopedNativePointer<BrushFamily::InputModel>::Create(
        BrushFamily::SlidingWindowModel{.window_size = duration});
    EXPECT_EQ(InputModelNative_getSlidingWindowDurationMillis(model.Get()),
              std::numeric_limits<int64_t>::max());
  }

  for (Duration32 duration :
       {Duration32::Seconds(-1e20f), Duration32::Seconds(-kMaxFloat),
        -Duration32::Infinite()}) {
    auto model = ScopedNativePointer<BrushFamily::InputModel>::Create(
        BrushFamily::SlidingWindowModel{.window_size = duration});
    EXPECT_EQ(InputModelNative_getSlidingWindowDurationMillis(model.Get()),
              std::numeric_limits<int64_t>::min());
  }
}

TEST(BrushFamilyNativeTest, SlidingUpsamplingFrequencySaturatesExtremePeriods) {
  for (Duration32 period :
       {Duration32::Seconds(1e-10f),
        Duration32::Seconds(std::numeric_limits<float>::denorm_min()),
        Duration32::Zero()}) {
    auto model = ScopedNativePointer<BrushFamily::InputModel>::Create(
        BrushFamily::SlidingWindowModel{.upsampling_period = period});
    EXPECT_EQ(InputModelNative_getSlidingUpsamplingFrequencyHz(model.Get()),
              std::numeric_limits<int>::max());
  }

  auto infinite_period = ScopedNativePointer<BrushFamily::InputModel>::Create(
      BrushFamily::SlidingWindowModel{.upsampling_period =
                                          Duration32::Infinite()});
  EXPECT_EQ(
      InputModelNative_getSlidingUpsamplingFrequencyHz(infinite_period.Get()),
      0);

  auto negative_period = ScopedNativePointer<BrushFamily::InputModel>::Create(
      BrushFamily::SlidingWindowModel{.upsampling_period =
                                          Duration32::Seconds(-1e-10f)});
  EXPECT_EQ(
      InputModelNative_getSlidingUpsamplingFrequencyHz(negative_period.Get()),
      std::numeric_limits<int>::min());
}

}  // namespace
}  // namespace ink::native

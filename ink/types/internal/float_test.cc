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

#include "ink/types/internal/float.h"

#include <cmath>
#include <cstdint>
#include <limits>

#include "gtest/gtest.h"

namespace ink_internal {
namespace {

constexpr float kInf = std::numeric_limits<float>::infinity();
constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
constexpr float kDenormMin = std::numeric_limits<float>::denorm_min();
constexpr float kFloatMax = std::numeric_limits<float>::max();
constexpr float kFloatLowest = std::numeric_limits<float>::lowest();

TEST(FloatTest, SaturatingFloatToIntZeroAndSubnormals) {
  for (float value : {0.0f, -0.0f, kDenormMin, -kDenormMin}) {
    EXPECT_EQ(SaturatingFloatToInt<int32_t>(value), 0);
    EXPECT_EQ(SaturatingFloatToInt<int64_t>(value), 0);
  }
}

TEST(FloatTest, SaturatingFloatToIntTruncatesTowardZero) {
  EXPECT_EQ(SaturatingFloatToInt<int32_t>(0.9f), 0);
  EXPECT_EQ(SaturatingFloatToInt<int32_t>(-0.9f), 0);
  EXPECT_EQ(SaturatingFloatToInt<int32_t>(47.9f), 47);
  EXPECT_EQ(SaturatingFloatToInt<int32_t>(-47.9f), -47);
  EXPECT_EQ(SaturatingFloatToInt<int64_t>(12345.75f), 12345);
  EXPECT_EQ(SaturatingFloatToInt<int64_t>(-12345.75f), -12345);
}

TEST(FloatTest, SaturatingFloatToInt32Boundaries) {
  constexpr int32_t kMin = std::numeric_limits<int32_t>::min();
  constexpr int32_t kMax = std::numeric_limits<int32_t>::max();
  constexpr float kMinFloat = static_cast<float>(kMin);  // -2^31
  constexpr float kMaxPlusOneFloat = -kMinFloat;         // 2^31

  EXPECT_EQ(SaturatingFloatToInt<int32_t>(std::nextafter(kMinFloat, -kInf)),
            kMin);
  EXPECT_EQ(SaturatingFloatToInt<int32_t>(kMinFloat), kMin);
  EXPECT_EQ(SaturatingFloatToInt<int32_t>(std::nextafter(kMinFloat, 0.0f)),
            -2147483520);
  EXPECT_EQ(
      SaturatingFloatToInt<int32_t>(std::nextafter(kMaxPlusOneFloat, 0.0f)),
      2147483520);
  EXPECT_EQ(SaturatingFloatToInt<int32_t>(kMaxPlusOneFloat), kMax);
  EXPECT_EQ(SaturatingFloatToInt<int32_t>(static_cast<float>(kMax)), kMax);
  EXPECT_EQ(
      SaturatingFloatToInt<int32_t>(std::nextafter(kMaxPlusOneFloat, kInf)),
      kMax);
}

TEST(FloatTest, SaturatingFloatToInt64Boundaries) {
  constexpr int64_t kMin = std::numeric_limits<int64_t>::min();
  constexpr int64_t kMax = std::numeric_limits<int64_t>::max();
  constexpr float kMinFloat = static_cast<float>(kMin);  // -2^63
  constexpr float kMaxPlusOneFloat = -kMinFloat;         // 2^63

  EXPECT_EQ(SaturatingFloatToInt<int64_t>(std::nextafter(kMinFloat, -kInf)),
            kMin);
  EXPECT_EQ(SaturatingFloatToInt<int64_t>(kMinFloat), kMin);
  EXPECT_EQ(SaturatingFloatToInt<int64_t>(std::nextafter(kMinFloat, 0.0f)),
            int64_t{-9223371487098961920});
  EXPECT_EQ(
      SaturatingFloatToInt<int64_t>(std::nextafter(kMaxPlusOneFloat, 0.0f)),
      int64_t{9223371487098961920});
  EXPECT_EQ(SaturatingFloatToInt<int64_t>(kMaxPlusOneFloat), kMax);
  EXPECT_EQ(SaturatingFloatToInt<int64_t>(static_cast<float>(kMax)), kMax);
  EXPECT_EQ(
      SaturatingFloatToInt<int64_t>(std::nextafter(kMaxPlusOneFloat, kInf)),
      kMax);
}

TEST(FloatTest, SaturatingFloatToIntInfiniteAndExtremeValues) {
  EXPECT_EQ(SaturatingFloatToInt<int32_t>(kInf),
            std::numeric_limits<int32_t>::max());
  EXPECT_EQ(SaturatingFloatToInt<int32_t>(-kInf),
            std::numeric_limits<int32_t>::min());
  EXPECT_EQ(SaturatingFloatToInt<int32_t>(kFloatMax),
            std::numeric_limits<int32_t>::max());
  EXPECT_EQ(SaturatingFloatToInt<int32_t>(kFloatLowest),
            std::numeric_limits<int32_t>::min());

  EXPECT_EQ(SaturatingFloatToInt<int64_t>(kInf),
            std::numeric_limits<int64_t>::max());
  EXPECT_EQ(SaturatingFloatToInt<int64_t>(-kInf),
            std::numeric_limits<int64_t>::min());
  EXPECT_EQ(SaturatingFloatToInt<int64_t>(kFloatMax),
            std::numeric_limits<int64_t>::max());
  EXPECT_EQ(SaturatingFloatToInt<int64_t>(kFloatLowest),
            std::numeric_limits<int64_t>::min());
}

TEST(FloatDeathTest, SaturatingFloatToIntNanFailsCheck) {
  EXPECT_DEATH_IF_SUPPORTED(SaturatingFloatToInt<int32_t>(kNan), "");
  EXPECT_DEATH_IF_SUPPORTED(SaturatingFloatToInt<int32_t>(-kNan), "");
  EXPECT_DEATH_IF_SUPPORTED(SaturatingFloatToInt<int64_t>(kNan), "");
  EXPECT_DEATH_IF_SUPPORTED(SaturatingFloatToInt<int64_t>(-kNan), "");
}

}  // namespace
}  // namespace ink_internal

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

#include "ink/rendering/common/srgb_texture_helpers.h"

#include <cstdint>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"

namespace ink::rendering {
namespace {

using ::testing::ElementsAre;

TEST(PremultiplySrgbRgba8Test, TransparentZeroesRgbAndOpaquePreservesExact) {
  std::vector<uint8_t> pixels = {
      200, 100, 50, 0,    // Fully transparent -> all zeroes
      200, 100, 50, 255,  // Fully opaque -> exact bytes preserved
  };
  EXPECT_THAT(PremultiplySrgbRgba8(pixels),
              ElementsAre(0, 0, 0, 0, 200, 100, 50, 255));
}

TEST(PremultiplySrgbRgba8Test, PremultipliesInLinearSpaceNotSrgbSpace) {
  // Straight white (sRGB 255 => linear 1.0) at ~50% alpha (128 / 255 = 0.50196)
  // produces linear 0.50196, which re-encodes to sRGB ~188 (whereas naive
  // sRGB-space premultiplication would produce 128).
  std::vector<uint8_t> pixels = {255, 255, 255, 128};
  EXPECT_THAT(PremultiplySrgbRgba8(pixels), ElementsAre(188, 188, 188, 128));
}

TEST(PremultiplySrgbRgba8Test, HandlesDarkLowLinearBranch) {
  // Low sRGB values fall on the linear-slope segment (<= 0.04045).
  std::vector<uint8_t> pixels = {8, 128, 0, 128};
  // sRGB 128 -> linear ~0.21586; * (128/255) = ~0.10835 -> sRGB ~92.74 -> 93.
  EXPECT_THAT(PremultiplySrgbRgba8(pixels), ElementsAre(4, 93, 0, 128));
}

TEST(EncodePremultipliedLinearRgbaToSrgbRgba8Test,
     EncodesLinearRgbAndLinearAlphaAndClamps) {
  constexpr float kHalfAlpha = 128.0f / 255.0f;
  std::vector<float> pixels = {
      kHalfAlpha, 0.0f,  0.0f,  kHalfAlpha,  // Linear premul red -> sRGB 188
      0.5f,       0.5f,  0.5f,  0.0f,        // Zero alpha -> zeroed RGB
      -0.25f,     1.5f,  0.0f,  2.0f,        // Out-of-range clamped to [0, 1]
      0.0012f,    0.25f, 0.75f, 1.0f,        // Linear toe and midtones
  };
  // 0.0012 * 12.92 * 255 = 3.95 -> 4.
  EXPECT_THAT(EncodePremultipliedLinearRgbaToSrgbRgba8(pixels),
              ElementsAre(188, 0, 0, 128, 0, 0, 0, 0, 0, 255, 0, 255, 4, 137,
                          225, 255));
}

TEST(EncodePremultipliedLinearRgbaToSrgbRgba8Test,
     MatchesPremultiplySrgbRgba8ForFullRedAtHalfAlpha) {
  constexpr float kAlpha = 128.0f / 255.0f;
  std::vector<uint8_t> straight = {255, 0, 0, 128};
  std::vector<float> premul_linear = {kAlpha, 0.0f, 0.0f, kAlpha};
  EXPECT_EQ(EncodePremultipliedLinearRgbaToSrgbRgba8(premul_linear),
            PremultiplySrgbRgba8(straight));
}

}  // namespace
}  // namespace ink::rendering

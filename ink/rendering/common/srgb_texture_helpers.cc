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

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "absl/types/span.h"
#include "ink/color/color_space.h"

namespace ink::rendering {
namespace {

uint8_t EncodeLinearToSrgbByte(float linear) {
  float srgb = GammaEncode(std::clamp(linear, 0.0f, 1.0f), ColorSpace::kSrgb);
  return static_cast<uint8_t>(
      std::lround(std::clamp(srgb, 0.0f, 1.0f) * 255.0f));
}

}  // namespace

std::vector<uint8_t> PremultiplySrgbRgba8(
    absl::Span<const uint8_t> straight_rgba8) {
  std::vector<uint8_t> out(straight_rgba8.size());
  for (size_t i = 0; i + 3 < straight_rgba8.size(); i += 4) {
    uint8_t a_u8 = straight_rgba8[i + 3];
    // NOMUTANTS -- Short-circuit transparent pixels (`out` is zero-initialized)
    // to avoid per-channel gamma math during texture upload.
    if (a_u8 == 0) {
      continue;
    }
    if (a_u8 == 255) {
      out[i + 0] = straight_rgba8[i + 0];
      out[i + 1] = straight_rgba8[i + 1];
      out[i + 2] = straight_rgba8[i + 2];
      out[i + 3] = 255;
      continue;
    }
    float a = static_cast<float>(a_u8) / 255.0f;
    for (size_t c = 0; c < 3; ++c) {
      float lin =
          GammaDecode(static_cast<float>(straight_rgba8[i + c]) / 255.0f,
                      ColorSpace::kSrgb);
      out[i + c] = EncodeLinearToSrgbByte(lin * a);
    }
    out[i + 3] = a_u8;
  }
  return out;
}

std::vector<uint8_t> EncodePremultipliedLinearRgbaToSrgbRgba8(
    absl::Span<const float> premul_linear_rgba) {
  std::vector<uint8_t> out(premul_linear_rgba.size());
  for (size_t i = 0; i + 3 < premul_linear_rgba.size(); i += 4) {
    float a = std::clamp(premul_linear_rgba[i + 3], 0.0f, 1.0f);
    uint8_t a_u8 = static_cast<uint8_t>(std::lround(a * 255.0f));
    if (a_u8 == 0) {
      continue;
    }
    for (size_t c = 0; c < 3; ++c) {
      out[i + c] = EncodeLinearToSrgbByte(premul_linear_rgba[i + c]);
    }
    out[i + 3] = a_u8;
  }
  return out;
}

}  // namespace ink::rendering

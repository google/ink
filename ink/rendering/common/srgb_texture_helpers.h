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

#ifndef INK_RENDERING_COMMON_SRGB_TEXTURE_HELPERS_H_
#define INK_RENDERING_COMMON_SRGB_TEXTURE_HELPERS_H_

#include <cstdint>
#include <vector>

#include "absl/types/span.h"

namespace ink::rendering {

// Converts straight-alpha sRGB RGBA8 pixels into premultiplied sRGB RGBA8 bytes
// by linearizing RGB, multiplying by linear alpha, and re-encoding to sRGB so
// hardware sRGB texture sampling (e.g., `GL_SRGB8_ALPHA8`,
// `MTLPixelFormatRGBA8Unorm_sRGB`, or `RGBA8UnormSrgb`) decodes directly to
// premultiplied linear RGB.
std::vector<uint8_t> PremultiplySrgbRgba8(
    absl::Span<const uint8_t> straight_rgba8);

// Encodes tightly packed premultiplied linear sRGB RGBA float pixels into RGBA8
// bytes for an sRGB-decoded texture (such as `MTLPixelFormatRGBA8Unorm_sRGB`).
// RGB channels are clamped to [0, 1] and sRGB-encoded while remaining
// premultiplied in linear light, so hardware sRGB sampling recovers the
// premultiplied linear RGB values. Alpha is clamped to [0, 1] and encoded
// linearly.
std::vector<uint8_t> EncodePremultipliedLinearRgbaToSrgbRgba8(
    absl::Span<const float> premul_linear_rgba);

}  // namespace ink::rendering

#endif  // INK_RENDERING_COMMON_SRGB_TEXTURE_HELPERS_H_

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

#include "ink/rendering/opengl/opengl_texture_store.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "ink/color/color_space.h"

namespace ink::rendering::opengl {

OpenGlTextureStore::OpenGlTextureStore(TextureProvider provider)
    : provider_(std::move(provider)) {}

void OpenGlTextureStore::SetTextureId(absl::string_view id,
                                      uint32_t gl_texture_id) {
  OpenGlTextureData data;
  data.gl_texture_id = gl_texture_id;
  textures_.insert_or_assign(id, std::move(data));
}

void OpenGlTextureStore::SetTextureData(absl::string_view id,
                                        OpenGlTextureData data) {
  textures_.insert_or_assign(id, std::move(data));
}

std::optional<OpenGlTextureData> OpenGlTextureStore::GetTexture(
    absl::string_view id) const {
  if (auto it = textures_.find(id); it != textures_.end()) {
    return it->second;
  }
  if (provider_ != nullptr) {
    return provider_(id);
  }
  return std::nullopt;
}

}  // namespace ink::rendering::opengl

namespace ink::rendering::opengl_internal {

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
      float premul_srgb =
          GammaEncode(std::clamp(lin * a, 0.0f, 1.0f), ColorSpace::kSrgb);
      out[i + c] = static_cast<uint8_t>(
          std::lround(std::clamp(premul_srgb, 0.0f, 1.0f) * 255.0f));
    }
    out[i + 3] = a_u8;
  }
  return out;
}

}  // namespace ink::rendering::opengl_internal

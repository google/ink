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

#ifndef INK_RENDERING_OPENGL_OPENGL_TEXTURE_STORE_H_
#define INK_RENDERING_OPENGL_OPENGL_TEXTURE_STORE_H_

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"

namespace ink::rendering::opengl {

// Image data or pre-created GL texture ID returned by `OpenGlTextureStore`.
struct OpenGlTextureData {
  // Optional pre-created caller-owned `GL_TEXTURE_2D` object name. When
  // non-zero, `OpenGlRenderer` binds it directly and does not take ownership
  // (it will not be deleted by `OpenGlRenderer::Destroy()`). The texture
  // should hold premultiplied colors (e.g., `GL_SRGB8_ALPHA8` containing
  // premultiplied sRGB texels) for consistent blending with other Ink
  // renderers.
  uint32_t gl_texture_id = 0;

  // Dimensions in pixels when supplying `rgba8_pixels` (`gl_texture_id == 0`).
  int width = 0;
  int height = 0;

  // Tightly packed top-down RGBA8 pixel bytes (`width * height * 4`), where
  // row 0 is the top edge of the texture (`v = 0`).
  std::vector<uint8_t> rgba8_pixels;

  // When false (default), `rgba8_pixels` are treated as straight-alpha sRGB
  // bytes and converted on CPU (sRGB -> linear -> premultiply -> sRGB) before
  // uploading to `GL_SRGB8_ALPHA8`. When true, `rgba8_pixels` are uploaded
  // directly to `GL_SRGB8_ALPHA8` without re-premultiplying.
  bool is_premultiplied = false;
};

// Stores or lazily provides textures mapped by client texture ID for use by
// `OpenGlRenderer`.
class OpenGlTextureStore {
 public:
  using TextureProvider =
      std::function<std::optional<OpenGlTextureData>(absl::string_view)>;

  OpenGlTextureStore() = default;
  explicit OpenGlTextureStore(TextureProvider provider);

  // Registers a pre-created caller-owned `GL_TEXTURE_2D` object name for `id`.
  void SetTextureId(absl::string_view id, uint32_t gl_texture_id);

  // Registers RGBA8 pixel data to be lazily uploaded by `OpenGlRenderer` on
  // the GL thread.
  void SetTextureData(absl::string_view id, OpenGlTextureData data);

  // Returns texture data for `id`, or `std::nullopt` if not found.
  std::optional<OpenGlTextureData> GetTexture(absl::string_view id) const;

 private:
  absl::flat_hash_map<std::string, OpenGlTextureData> textures_;
  TextureProvider provider_;
};

}  // namespace ink::rendering::opengl

namespace ink::rendering::opengl_internal {

// Converts straight-alpha sRGB RGBA8 pixels into premultiplied sRGB RGBA8
// bytes by linearizing RGB, multiplying by linear alpha, and re-encoding to
// sRGB so hardware `GL_SRGB8_ALPHA8` sampling decodes directly to
// premultiplied linear RGB.
std::vector<uint8_t> PremultiplySrgbRgba8(
    absl::Span<const uint8_t> straight_rgba8);

}  // namespace ink::rendering::opengl_internal

#endif  // INK_RENDERING_OPENGL_OPENGL_TEXTURE_STORE_H_

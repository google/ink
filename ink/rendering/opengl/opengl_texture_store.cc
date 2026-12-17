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

#include <cstdint>
#include <optional>
#include <utility>

#include "absl/strings/string_view.h"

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

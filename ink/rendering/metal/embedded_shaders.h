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

#ifndef INK_RENDERING_METAL_EMBEDDED_SHADERS_H_
#define INK_RENDERING_METAL_EMBEDDED_SHADERS_H_

#include <cstdint>

namespace ink::rendering::metal_objc {

// Vertex and fragment shaders are compiled into separate Metal libraries so
// non-static helper functions emitted independently per entry point by Tint do
// not collide at metallib link time.
inline constexpr uint8_t kCompiledMetalVertexShaderBytes[] = {
#include "ink/rendering/metal/ink_metal_vertex_shader.bytes"
};

inline constexpr uint8_t kCompiledMetalFragmentShaderBytes[] = {
#include "ink/rendering/metal/ink_metal_fragment_shader.bytes"
};

}  // namespace ink::rendering::metal_objc

#endif  // INK_RENDERING_METAL_EMBEDDED_SHADERS_H_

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

#ifndef INK_RENDERING_OPENGL_EMBEDDED_SHADERS_H_
#define INK_RENDERING_OPENGL_EMBEDDED_SHADERS_H_

namespace ink::rendering::opengl_internal {

inline constexpr const char* kGlslVertexShaderSource =
#include "ink/rendering/opengl/StrokeShader_vertex.glsl.string"
    ;  // NOLINT

inline constexpr const char* kGlslFragmentShaderSource =
#include "ink/rendering/opengl/StrokeShader_fragment.glsl.string"
    ;  // NOLINT

}  // namespace ink::rendering::opengl_internal

#endif  // INK_RENDERING_OPENGL_EMBEDDED_SHADERS_H_

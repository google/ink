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

#ifndef INK_RENDERING_OPENGL_SHADER_UNIFORMS_H_
#define INK_RENDERING_OPENGL_SHADER_UNIFORMS_H_

#include <cstddef>

#include "ink/brush/brush_paint.h"
#include "ink/rendering/opengl/gl_functions.h"

namespace ink::rendering::opengl_internal {

// Number of `BrushPaint::TextureWrap` modes (`kRepeat`, `kMirror`, `kClamp`).
// LINT.IfChange(texture_wrap)
inline constexpr size_t kWrapModeCount = 3;
// LINT.ThenChange(
//   ../../brush/brush_paint.h:texture_wrap,
//   shader_uniforms.cc:texture_wrap
// )

// Maps `BrushPaint::TextureWrap` to a dense `[0, kWrapModeCount)` index.
size_t WrapModeIndex(BrushPaint::TextureWrap wrap);

// Maps `BrushPaint::TextureWrap` to the corresponding OpenGL ES 3.0 wrap enum.
GlInt WrapModeToGl(BrushPaint::TextureWrap wrap);

}  // namespace ink::rendering::opengl_internal

#endif  // INK_RENDERING_OPENGL_SHADER_UNIFORMS_H_

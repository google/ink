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

#include "ink/rendering/opengl/shader_uniforms.h"

#include <cstddef>

#include "ink/brush/brush_paint.h"
#include "ink/rendering/opengl/gl_functions.h"

namespace ink::rendering::opengl_internal {

// LINT.IfChange(texture_wrap)
size_t WrapModeIndex(BrushPaint::TextureWrap wrap) {
  switch (wrap) {
    case BrushPaint::TextureWrap::kRepeat:
      return 0;
    case BrushPaint::TextureWrap::kMirror:
      return 1;
    case BrushPaint::TextureWrap::kClamp:
      return 2;
  }
  return 0;
}

GlInt WrapModeToGl(BrushPaint::TextureWrap wrap) {
  switch (wrap) {
    case BrushPaint::TextureWrap::kRepeat:
      return static_cast<GlInt>(kGlRepeat);
    case BrushPaint::TextureWrap::kMirror:
      return static_cast<GlInt>(kGlMirroredRepeat);
    case BrushPaint::TextureWrap::kClamp:
      return static_cast<GlInt>(kGlClampToEdge);
  }
  return static_cast<GlInt>(kGlRepeat);
}
// LINT.ThenChange(
//   ../../brush/brush_paint.h:texture_wrap,
//   shader_uniforms.h:texture_wrap
// )

}  // namespace ink::rendering::opengl_internal

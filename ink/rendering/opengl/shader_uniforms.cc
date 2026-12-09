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

#include <array>
#include <cstddef>
#include <cstdint>

#include "absl/base/attributes.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_paint.h"
#include "ink/brush/color_function.h"
#include "ink/color/color.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/mesh.h"
#include "ink/geometry/mesh_packing_types.h"
#include "ink/rendering/opengl/gl_functions.h"

namespace ink::rendering::opengl_internal {
namespace {

// LINT.IfChange(texture_mapping_modes)
constexpr uint32_t kTextureMappingModeTiling = 0;
constexpr uint32_t kTextureMappingModeStamping = 1;
// LINT.ThenChange(
//   ../webgpu/StrokeShader.wgsl:texture_mapping_modes,
//   ../webgpu/webgpu_renderer.cc:texture_mapping_modes,
//   ../metal/metal_renderer.cc:texture_mapping_modes
// )

}  // namespace

std::array<float, 16> AffineTransformToMat4(const AffineTransform& t) {
  return {
      t.M00(), t.M01(), 0.0f, 0.0f,  // Column 0
      t.M10(), t.M11(), 0.0f, 0.0f,  // Column 1
      0.0f,    0.0f,    1.0f, 0.0f,  // Column 2
      t.M20(), t.M21(), 0.0f, 1.0f,  // Column 3
  };
}

// Naga's generated GLSL vertex shader ends with an `ADJUST_COORDINATE_SPACE`
// epilogue that outputs `gl_Position.yz = vec2(-gl_Position.y, gl_Position.z *
// 2.0 - gl_Position.w)`. Negating row 1 cancels Naga's Y-flip so top-of-canvas
// maps to `gl_Position.y = +1`, and translating Z to `0.5` maps `z = 0` to
// `gl_Position.z = 0.0`.
std::array<float, 16> CanvasToNdcForGlsl(const AffineTransform& t) {
  return {
      t.M00(), -t.M01(), 0.0f, 0.0f,  // Column 0
      t.M10(), -t.M11(), 0.0f, 0.0f,  // Column 1
      0.0f,    0.0f,     1.0f, 0.0f,  // Column 2
      t.M20(), -t.M21(), 0.5f, 1.0f,  // Column 3
  };
}

Color EvaluateCoatColor(const Brush& brush, const BrushPaint& paint) {
  return ColorFunction::ApplyAll(paint.color_functions, brush.GetColor());
}

std::array<float, 4> MakeColorOklabUniform(const Color& color) {
  Color::OklabFloat oklab = color.AsOklab();
  return {oklab.ok_L, oklab.ok_a, oklab.ok_b, oklab.alpha};
}

std::array<float, 4> GetMeshUnpackingTransform(const Mesh& mesh,
                                               int attribute_index) {
  if (attribute_index < 0) return {0.0f, 0.0f, 0.0f, 0.0f};
  const MeshAttributeCodingParams& params =
      mesh.VertexAttributeUnpackingParams(attribute_index);
  if (params.components.Size() < 2) return {0.0f, 0.0f, 0.0f, 0.0f};
  return {
      params.components[0].offset,
      params.components[0].scale,
      params.components[1].offset,
      params.components[1].scale,
  };
}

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

TextureLayerParams TextureToLayoutParams(
    const BrushPaint::TilingTexture& tiling ABSL_ATTRIBUTE_LIFETIME_BOUND) {
  return {
      .client_id = tiling.client_texture_id,
      .wrap_x = tiling.wrap_x,
      .wrap_y = tiling.wrap_y,
      .shader_params = {
          .mapping_mode = kTextureMappingModeTiling,
          .blend_mode = static_cast<uint32_t>(tiling.blend_mode),
          .tiling_origin = static_cast<uint32_t>(tiling.origin),
          .tiling_size_unit = static_cast<uint32_t>(tiling.size_unit),
          .tiling_size = {tiling.size.x, tiling.size.y},
          .tiling_offset = {tiling.offset.x, tiling.offset.y},
          .tiling_rotation = tiling.rotation.ValueInRadians(),
      },
  };
}

TextureLayerParams TextureToLayoutParams(
    const BrushPaint::StampingTexture& stamping ABSL_ATTRIBUTE_LIFETIME_BOUND) {
  return {
      .client_id = stamping.client_texture_id,
      .wrap_x = BrushPaint::TextureWrap::kClamp,
      .wrap_y = BrushPaint::TextureWrap::kClamp,
      .shader_params = {
          .mapping_mode = kTextureMappingModeStamping,
          .blend_mode = static_cast<uint32_t>(stamping.blend_mode),
          .stamping_animation_frames =
              static_cast<uint32_t>(stamping.animation_frames),
          .stamping_animation_rows =
              static_cast<uint32_t>(stamping.animation_rows),
          .stamping_animation_columns =
              static_cast<uint32_t>(stamping.animation_columns),
          .stamping_animation_repeat_mode =
              static_cast<uint32_t>(stamping.animation_repeat_mode),
      },
  };
}

}  // namespace ink::rendering::opengl_internal

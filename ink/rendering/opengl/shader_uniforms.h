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

#include <array>
#include <cstddef>
#include <cstdint>

#include "absl/base/attributes.h"
#include "absl/strings/string_view.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_paint.h"
#include "ink/color/color.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/mesh.h"
#include "ink/rendering/opengl/gl_functions.h"

namespace ink::rendering::opengl_internal {

// Per-layer texture metadata matching `struct TextureLayer` in
// `StrokeShader.wgsl` (`std140` uniform block layout).
// LINT.IfChange(texture_layer)
struct alignas(16) ShaderTextureLayer {
  uint32_t mapping_mode = 0;
  uint32_t blend_mode = 0;
  uint32_t tiling_origin = 0;
  uint32_t tiling_size_unit = 0;
  std::array<float, 2> tiling_size = {1.0f, 1.0f};
  std::array<float, 2> tiling_offset = {0.0f, 0.0f};
  float tiling_rotation = 0.0f;
  uint32_t stamping_animation_frames = 1;
  uint32_t stamping_animation_rows = 1;
  uint32_t stamping_animation_columns = 1;
  uint32_t stamping_animation_repeat_mode =
      static_cast<uint32_t>(BrushPaint::AnimationRepeatMode::kRestart);
  uint32_t padding0 = 0;
  uint32_t padding1 = 0;
  uint32_t padding2 = 0;

  friend bool operator==(const ShaderTextureLayer&,
                         const ShaderTextureLayer&) = default;
};
// LINT.ThenChange(
//   ../webgpu/StrokeShader.wgsl:texture_layer,
//   ../webgpu/webgpu_renderer.h:texture_layer,
//   ../metal/metal_renderer.h:texture_layer
// )

// LINT.IfChange(max_texture_layers)
inline constexpr uint32_t kMaxTextureLayers = 4;
// LINT.ThenChange(
//   scoped_gl_state.h:max_texture_layers,
//   ../webgpu/StrokeShader.wgsl:max_texture_layers,
//   ../webgpu/webgpu_renderer.h:max_texture_layers,
//   ../metal/metal_renderer.h:max_texture_layers
// )

// Uniform block matching `struct Uniforms` in `StrokeShader.wgsl` (`std140`
// layout).
// LINT.IfChange(uniforms)
struct alignas(16) Uniforms {
  std::array<float, 16> object_to_canvas_transform = {};
  std::array<float, 16> projection_transform = {};
  std::array<float, 4> color_oklab = {};
  std::array<float, 4> position_unpacking_transform = {};
  std::array<float, 4> side_derivative_unpacking_transform = {};
  std::array<float, 4> forward_derivative_unpacking_transform = {};
  int32_t vertex_stride = 0;
  uint32_t position_and_opacity_shift_offset = 0;
  int32_t hcl_shift_offset = -1;
  int32_t side_derivative_and_label_offset = -1;
  int32_t forward_derivative_and_label_offset = -1;
  int32_t surface_uv_and_paint_animation_offset_offset = -1;
  float brush_size = 0.0f;
  uint32_t texture_layer_count = 0;
  std::array<float, 2> first_input_pos = {0.0f, 0.0f};
  std::array<float, 2> last_input_pos = {0.0f, 0.0f};
  float paint_animation_progress = 0.0f;
  uint32_t encode_output_as_srgb = 0;
  uint32_t padding1 = 0;
  uint32_t padding2 = 0;
  std::array<ShaderTextureLayer, kMaxTextureLayers> layers = {};
};
// LINT.ThenChange(
//   ../webgpu/StrokeShader.wgsl:uniforms,
//   ../webgpu/webgpu_renderer.h:uniforms,
//   ../metal/metal_renderer.h:uniforms
// )

// Number of `BrushPaint::TextureWrap` modes (`kRepeat`, `kMirror`, `kClamp`).
// LINT.IfChange(texture_wrap)
inline constexpr size_t kWrapModeCount = 3;
// LINT.ThenChange(
//   ../../brush/brush_paint.h:texture_wrap,
//   shader_uniforms.cc:texture_wrap
// )

// CPU-side texture layer lookup metadata paired with its GPU uniform block.
struct TextureLayerParams {
  // Non-owning view into the source `BrushPaint::TilingTexture` or
  // `BrushPaint::StampingTexture`'s `client_texture_id`; must not outlive that
  // source texture object.
  absl::string_view client_id;
  BrushPaint::TextureWrap wrap_x = BrushPaint::TextureWrap::kRepeat;
  BrushPaint::TextureWrap wrap_y = BrushPaint::TextureWrap::kRepeat;
  ShaderTextureLayer shader_params{};

  friend bool operator==(const TextureLayerParams&,
                         const TextureLayerParams&) = default;
};

// Converts a 2D `AffineTransform` into a column-major 4x4 matrix.
std::array<float, 16> AffineTransformToMat4(const AffineTransform& t);

// Converts a Y-up NDC projection transform (`y=0 -> +1`, `y=height -> -1`) for
// the GLSL vertex shader.
std::array<float, 16> CanvasToNdcForGlsl(const AffineTransform& t);

// Applies `paint.color_functions` to `brush.GetColor()`.
Color EvaluateCoatColor(const Brush& brush, const BrushPaint& paint);

// Packs `color` into `[ok_L, ok_a, ok_b, alpha]` for `Uniforms::color_oklab`.
std::array<float, 4> MakeColorOklabUniform(const Color& color);

// Returns `[offset_x, scale_x, offset_y, scale_y]` for a packed 2D mesh
// attribute, or zeros when `attribute_index < 0` or has fewer than 2
// components.
std::array<float, 4> GetMeshUnpackingTransform(const Mesh& mesh,
                                               int attribute_index);

// Maps `BrushPaint::TextureWrap` to a dense `[0, kWrapModeCount)` index.
size_t WrapModeIndex(BrushPaint::TextureWrap wrap);

// Maps `BrushPaint::TextureWrap` to the corresponding OpenGL ES 3.0 wrap enum.
GlInt WrapModeToGl(BrushPaint::TextureWrap wrap);

// Packs a `BrushPaint::TilingTexture` or `BrushPaint::StampingTexture` layer
// into `TextureLayerParams`. The returned `client_id` borrows from `tiling` or
// `stamping`.
TextureLayerParams TextureToLayoutParams(
    const BrushPaint::TilingTexture& tiling ABSL_ATTRIBUTE_LIFETIME_BOUND);
TextureLayerParams TextureToLayoutParams(
    const BrushPaint::StampingTexture& stamping ABSL_ATTRIBUTE_LIFETIME_BOUND);

}  // namespace ink::rendering::opengl_internal

#endif  // INK_RENDERING_OPENGL_SHADER_UNIFORMS_H_

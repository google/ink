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

#ifndef INK_RENDERING_COMMON_WGSL_SHADER_HELPERS_H_
#define INK_RENDERING_COMMON_WGSL_SHADER_HELPERS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>

#include "absl/base/attributes.h"
#include "absl/base/nullability.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_coat.h"
#include "ink/brush/brush_paint.h"
#include "ink/color/color.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/mesh.h"
#include "ink/geometry/point.h"
#include "ink/rendering/common/stroke_attribute_helpers.h"
#include "ink/strokes/internal/stroke_vertex.h"

namespace ink::rendering {

// Shared uniform structs and pure draw-setup helpers for renderers targeting
// `third_party/ink/rendering/webgpu/StrokeShader.wgsl` (Metal, WebGPU, and
// OpenGL).

// LINT.IfChange(max_texture_layers)
inline constexpr uint32_t kMaxTextureLayers = 4;
// LINT.ThenChange(
//   ../../brush/brush_paint.cc:max_texture_layers,
//   ../metal/metal_renderer.h:max_texture_layers,
//   ../opengl/scoped_gl_state.h:max_texture_layers,
//   ../webgpu/StrokeShader.wgsl:max_texture_layers,
//   ../webgpu/webgpu_renderer.h:max_texture_layers
// )

// Per-layer texture metadata matching `struct TextureLayer` in
// `StrokeShader.wgsl`. Grouped into 16-byte chunks for WGSL, MSL, and `std140`
// uniform buffer layout compatibility.
// LINT.IfChange(texture_layer)
struct alignas(16) ShaderTextureLayer {
  uint32_t mapping_mode = 0;
  uint32_t blend_mode = static_cast<uint32_t>(BrushPaint::BlendMode::kModulate);
  uint32_t tiling_origin =
      static_cast<uint32_t>(BrushPaint::TextureOrigin::kStrokeSpaceOrigin);
  uint32_t tiling_size_unit =
      static_cast<uint32_t>(BrushPaint::TextureSizeUnit::kBrushSize);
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
//   ../metal/metal_renderer.h:texture_layer,
//   ../webgpu/StrokeShader.wgsl:texture_layer,
//   ../webgpu/webgpu_renderer.h:texture_layer
// )

// `ShaderTextureLayer` and `Uniforms` are uploaded as raw bytes to GPU uniform
// buffers, where WGSL uniform-address-space, Metal MSL, and GLSL `std140`
// layout rules require stricter alignment than C++ `std::array<float, N>`
// (which is only 4-byte aligned):
// - 8-byte alignment for `vec2` fields
// - 16-byte alignment for `vec3`, `vec4`, `mat4x4`, and nested struct fields
// - 16-byte alignment and 16-byte-multiple size/stride for uniform structs and
//   uniform array elements
// These assertions catch missing padding if fields are added or reordered.
static_assert(std::is_standard_layout_v<ShaderTextureLayer>);
static_assert(std::is_trivially_copyable_v<ShaderTextureLayer>);
static_assert(sizeof(ShaderTextureLayer) % 16 == 0);
static_assert(alignof(ShaderTextureLayer) == 16);
static_assert(offsetof(ShaderTextureLayer, tiling_size) % 8 == 0);
static_assert(offsetof(ShaderTextureLayer, tiling_offset) % 8 == 0);

// Uniform block matching `struct Uniforms` in `StrokeShader.wgsl`. Grouped into
// 16-byte chunks for WGSL, MSL, and `std140` uniform buffer layout
// compatibility.
// LINT.IfChange(uniforms)
struct alignas(16) Uniforms {
  std::array<float, 16> object_to_ndc_transform = {};
  // Column-major upper-left 2x2 of the affine object-to-canvas transform:
  // (m00, m01, m10, m11).
  std::array<float, 4> object_to_canvas_linear = {};
  std::array<float, 4> color_oklab = {};
  std::array<float, 4> position_unpacking_transform = {};
  std::array<float, 4> side_derivative_unpacking_transform = {};
  std::array<float, 4> forward_derivative_unpacking_transform = {};
  // Stride in bytes: positive for packed vertex data (`Stroke`), negative for
  // unpacked vertex data (`InProgressStroke`).
  int32_t vertex_stride = 0;
  uint32_t position_and_opacity_shift_offset = 0;
  // Optional attribute byte offsets; `-1` indicates absence (or disabled
  // shader-based anti-aliasing for the derivative attributes).
  int32_t hcl_shift_offset = -1;
  int32_t side_derivative_and_label_offset = -1;
  int32_t forward_derivative_and_label_offset = -1;
  int32_t surface_uv_and_paint_animation_offset_offset = -1;
  float brush_size = 0.0f;
  uint32_t texture_layer_count = 0;
  std::array<float, 2> first_input_pos = {0.0f, 0.0f};
  std::array<float, 2> last_input_pos = {0.0f, 0.0f};
  float paint_animation_progress = 0.0f;
  // Non-zero when rendering to a non-sRGB framebuffer (used by OpenGL).
  uint32_t encode_output_as_srgb = 0;
  uint32_t padding1 = 0;
  uint32_t padding2 = 0;
  // LINT.IfChange(texture_layers_array)
  std::array<ShaderTextureLayer, kMaxTextureLayers> layers = {};
  // LINT.ThenChange(:max_texture_layers)
};
// LINT.ThenChange(
//   ../metal/metal_renderer.h:uniforms,
//   ../webgpu/StrokeShader.wgsl:uniforms,
//   ../webgpu/webgpu_renderer.h:uniforms
// )

// Verify WGSL, MSL, and GLSL `std140` uniform-buffer layout invariants for
// `Uniforms` (see the alignment rules above the `ShaderTextureLayer` checks).
static_assert(std::is_standard_layout_v<Uniforms>);
static_assert(std::is_trivially_copyable_v<Uniforms>);
static_assert(sizeof(Uniforms) % 16 == 0);
static_assert(alignof(Uniforms) == 16);
static_assert(offsetof(Uniforms, object_to_ndc_transform) % 16 == 0);
static_assert(offsetof(Uniforms, object_to_canvas_linear) % 16 == 0);
static_assert(offsetof(Uniforms, color_oklab) % 16 == 0);
static_assert(offsetof(Uniforms, position_unpacking_transform) % 16 == 0);
static_assert(offsetof(Uniforms, side_derivative_unpacking_transform) % 16 ==
              0);
static_assert(offsetof(Uniforms, forward_derivative_unpacking_transform) % 16 ==
              0);
static_assert(offsetof(Uniforms, first_input_pos) % 8 == 0);
static_assert(offsetof(Uniforms, last_input_pos) % 8 == 0);
static_assert(offsetof(Uniforms, layers) % 16 == 0);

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

// Whether a single coat draw pass uses shader-based anti-aliasing.
enum class ShaderAntiAliasing {
  kDisabled,
  kEnabled,
};

// Selected paint preference and pass sequence for rendering a single brush
// coat.
class CoatDrawPlan {
 public:
  // Renderer capabilities and anti-aliasing mode for planning a coat draw.
  struct Options {
    bool supports_self_overlap_discard = false;
    bool request_shader_aa = false;
  };

  // Selects the first paint preference in `coat` compatible with
  // `options.supports_self_overlap_discard` and returns the required draw
  // passes, or `std::nullopt` if no preference is compatible. The returned plan
  // borrows from `coat`, which must outlive the plan.
  static std::optional<CoatDrawPlan> Create(
      const BrushCoat& coat ABSL_ATTRIBUTE_LIFETIME_BOUND, Options options);

  CoatDrawPlan(const CoatDrawPlan&) = default;
  CoatDrawPlan& operator=(const CoatDrawPlan&) = default;

  // Selected entry from `BrushCoat::paint_preferences`.
  const BrushPaint& Paint() const { return *paint_; }

  // True when `Paint().self_overlap == BrushPaint::SelfOverlap::kDiscard`.
  bool UseDiscardStencil() const { return use_discard_stencil_; }

  // Ordered shader anti-aliasing modes for each draw pass of this coat.
  // Contains `{kDisabled, kEnabled}` when both `UseDiscardStencil()` and
  // shader-based AA are active; otherwise contains a single entry matching
  // `options.request_shader_aa`.
  absl::Span<const ShaderAntiAliasing> ShaderAaPasses() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return absl::MakeConstSpan(pass_shader_aa_).first(pass_count_);
  }

 private:
  CoatDrawPlan(const BrushPaint* absl_nonnull paint, bool use_discard_stencil,
               std::array<ShaderAntiAliasing, 2> pass_shader_aa,
               size_t pass_count)
      : paint_(paint),
        use_discard_stencil_(use_discard_stencil),
        pass_shader_aa_(pass_shader_aa),
        pass_count_(pass_count) {}

  // Non-owning pointer to the selected `BrushPaint` (stored as a pointer rather
  // than a reference so `CoatDrawPlan` remains assignable inside
  // `std::optional`).
  const BrushPaint* absl_nonnull paint_;
  bool use_discard_stencil_ = false;
  // Backing storage for `ShaderAaPasses()`.
  std::array<ShaderAntiAliasing, 2> pass_shader_aa_ = {
      ShaderAntiAliasing::kDisabled, ShaderAntiAliasing::kDisabled};
  // Number of valid entries in `pass_shader_aa_` (1 or 2).
  size_t pass_count_ = 1;
};

// Inputs used by `MakeCoatUniforms` to populate coat-wide `Uniforms` fields.
struct CoatUniformParams {
  const Brush& brush;
  const BrushPaint& paint;
  const StrokeAttributeTypesAndOffsets& attribute_offsets;
  // Positive for packed vertex data (`Stroke`), negative for unpacked vertex
  // data (`InProgressStroke`).
  int32_t vertex_stride = 0;
  std::array<float, 16> object_to_ndc_transform = {};
  std::array<float, 4> object_to_canvas_linear = {};
  Point first_input_pos;
  Point last_input_pos;
  float paint_animation_progress = 0.0f;
  // True when rendering to a non-sRGB framebuffer (used by OpenGL).
  bool encode_output_as_srgb = false;
  bool request_shader_aa = false;
};

// Populates coat-wide `Uniforms` fields with derivative offsets initialized to
// `-1` (call `SetShaderAntiAliasingOffsets` for each draw pass). Returns
// `std::nullopt` if `position_and_opacity_shift.offset < 0`, or logs a warning
// and returns `std::nullopt` if `request_shader_aa` is true and either
// derivative attribute offset is negative.
std::optional<Uniforms> MakeCoatUniforms(const CoatUniformParams& params);

// Sets or clears (`-1`) the shader anti-aliasing derivative attribute offsets
// on `uniforms` according to `shader_aa`.
void SetShaderAntiAliasingOffsets(
    const StrokeAttributeTypesAndOffsets& attribute_offsets,
    ShaderAntiAliasing shader_aa, Uniforms& uniforms);

// Populates packed vertex attribute unpacking transforms on `uniforms` from
// `mesh`. Derivative unpacking transforms are zeroed when `shader_aa` is
// `kDisabled` or the corresponding attribute index is negative.
void SetPackedMeshUnpackingTransforms(
    const Mesh& mesh,
    const strokes_internal::StrokeVertex::FormatAttributeIndices&
        attribute_indices,
    ShaderAntiAliasing shader_aa, Uniforms& uniforms);

// Converts a 2D `AffineTransform` into a column-major 4x4 matrix.
std::array<float, 16> AffineTransformToMat4(const AffineTransform& t);

// Extracts the column-major upper-left 2x2 of `t` as `[m00, m01, m10, m11]`.
std::array<float, 4> AffineTransformLinearToVec4(const AffineTransform& t);

// Applies `paint.color_functions` to `brush.GetColor()`.
Color EvaluateCoatColor(const Brush& brush, const BrushPaint& paint);

// Packs `color` into `[ok_L, ok_a, ok_b, alpha]` for `Uniforms::color_oklab`.
std::array<float, 4> MakeColorOklabUniform(const Color& color);

// Returns `[offset_x, scale_x, offset_y, scale_y]` for a packed 2D mesh
// attribute, or zeros when `attribute_index < 0` or has fewer than 2
// components.
std::array<float, 4> GetMeshUnpackingTransform(const Mesh& mesh,
                                               int attribute_index);

// Packs a brush paint texture layer into `TextureLayerParams`. The returned
// `client_id` borrows from the input texture object.
TextureLayerParams TextureToLayoutParams(
    const BrushPaint::TilingTexture& tiling ABSL_ATTRIBUTE_LIFETIME_BOUND);
TextureLayerParams TextureToLayoutParams(
    const BrushPaint::StampingTexture& stamping ABSL_ATTRIBUTE_LIFETIME_BOUND);
TextureLayerParams TextureToLayoutParams(
    const BrushPaint::TextureLayer& layer ABSL_ATTRIBUTE_LIFETIME_BOUND);

}  // namespace ink::rendering

#endif  // INK_RENDERING_COMMON_WGSL_SHADER_HELPERS_H_

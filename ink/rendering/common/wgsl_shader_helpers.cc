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

#include "ink/rendering/common/wgsl_shader_helpers.h"

#include <array>
#include <cstdint>
#include <optional>
#include <variant>

#include "absl/base/attributes.h"
#include "absl/functional/overload.h"
#include "absl/log/absl_log.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_coat.h"
#include "ink/brush/brush_paint.h"
#include "ink/brush/color_function.h"
#include "ink/color/color.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/mesh.h"
#include "ink/geometry/mesh_packing_types.h"
#include "ink/geometry/point.h"
#include "ink/rendering/common/stroke_attribute_helpers.h"
#include "ink/rendering/common/tiling_texture_transform.h"
#include "ink/strokes/internal/stroke_vertex.h"

namespace ink::rendering {
namespace {

// LINT.IfChange(texture_mapping_modes)
constexpr uint32_t kTextureMappingModeTiling = 0;
constexpr uint32_t kTextureMappingModeStamping = 1;
// LINT.ThenChange(../webgpu/StrokeShader.wgsl:texture_mapping_modes)

bool HasShaderAntiAliasingAttributes(
    const StrokeAttributeTypesAndOffsets& offsets) {
  return offsets.side_derivative_and_label.has_value() &&
         offsets.side_derivative_and_label->offset >= 0 &&
         offsets.forward_derivative_and_label.has_value() &&
         offsets.forward_derivative_and_label->offset >= 0;
}

}  // namespace

std::optional<CoatDrawPlan> CoatDrawPlan::Create(
    const BrushCoat& coat ABSL_ATTRIBUTE_LIFETIME_BOUND,
    const StrokeAttributeTypesAndOffsets& attribute_offsets, Options options) {
  for (const BrushPaint& paint : coat.paint_preferences) {
    bool use_discard_stencil =
        paint.self_overlap == BrushPaint::SelfOverlap::kDiscard;
    if (use_discard_stencil && !options.supports_self_overlap_discard) {
      continue;
    }
    bool enable_shader_aa = options.request_shader_aa;
    if (enable_shader_aa &&
        !HasShaderAntiAliasingAttributes(attribute_offsets)) {
      ABSL_LOG_EVERY_N_SEC(WARNING, 1)
          << "Shader-based anti-aliasing requested, but mesh format does not "
             "contain side derivative and forward derivative attributes; "
             "falling back to drawing without shader-based anti-aliasing.";
      enable_shader_aa = false;
    }
    if (use_discard_stencil && enable_shader_aa) {
      // Shader-based AA reduces fragment alpha at stroke edges. With discard
      // stenciling, a reduced-opacity edge pixel drawn first would block a
      // later full-opacity interior fragment and leave a faint seam across the
      // self-overlap. Draw once without shader AA to write full-opacity
      // interior pixels and populate the stencil buffer, then draw again with
      // shader AA against the same stencil buffer to add the outset edges.
      return CoatDrawPlan(
          &paint, /*use_discard_stencil=*/true,
          {ShaderAntiAliasing::kDisabled, ShaderAntiAliasing::kEnabled},
          /*pass_count=*/2);
    }
    ShaderAntiAliasing single_pass_aa = enable_shader_aa
                                            ? ShaderAntiAliasing::kEnabled
                                            : ShaderAntiAliasing::kDisabled;
    return CoatDrawPlan(&paint, use_discard_stencil,
                        {single_pass_aa, ShaderAntiAliasing::kDisabled},
                        /*pass_count=*/1);
  }
  return std::nullopt;
}

std::optional<Uniforms> MakeCoatUniforms(const CoatUniformParams& params) {
  const StrokeAttributeTypesAndOffsets& offsets = params.attribute_offsets;
  if (offsets.position_and_opacity_shift.offset < 0) {
    return std::nullopt;
  }

  return Uniforms{
      .object_to_ndc_transform = params.object_to_ndc_transform,
      .object_to_canvas_linear = params.object_to_canvas_linear,
      .color_oklab =
          MakeColorOklabUniform(EvaluateCoatColor(params.brush, params.paint)),
      .vertex_stride = params.vertex_stride,
      .position_and_opacity_shift_offset =
          static_cast<uint32_t>(offsets.position_and_opacity_shift.offset),
      .hcl_shift_offset =
          offsets.hcl_shift.has_value() ? offsets.hcl_shift->offset : -1,
      .side_derivative_and_label_offset = -1,
      .forward_derivative_and_label_offset = -1,
      .surface_uv_and_paint_animation_offset_offset =
          offsets.surface_uv_and_paint_animation_offset.has_value()
              ? offsets.surface_uv_and_paint_animation_offset->offset
              : -1,
      .paint_animation_progress = params.paint_animation_progress,
      .encode_output_as_srgb = params.encode_output_as_srgb ? 1u : 0u,
  };
}

void SetShaderAntiAliasingOffsets(
    const StrokeAttributeTypesAndOffsets& attribute_offsets,
    ShaderAntiAliasing shader_aa, Uniforms& uniforms) {
  bool enable_shader_aa = shader_aa == ShaderAntiAliasing::kEnabled &&
                          HasShaderAntiAliasingAttributes(attribute_offsets);
  uniforms.side_derivative_and_label_offset =
      enable_shader_aa ? attribute_offsets.side_derivative_and_label->offset
                       : -1;
  uniforms.forward_derivative_and_label_offset =
      enable_shader_aa ? attribute_offsets.forward_derivative_and_label->offset
                       : -1;
}

void SetPackedMeshUnpackingTransforms(
    const Mesh& mesh,
    const strokes_internal::StrokeVertex::FormatAttributeIndices&
        attribute_indices,
    ShaderAntiAliasing shader_aa, Uniforms& uniforms) {
  bool enable_shader_aa = shader_aa == ShaderAntiAliasing::kEnabled &&
                          attribute_indices.side_derivative >= 0 &&
                          attribute_indices.forward_derivative >= 0;
  uniforms.position_unpacking_transform =
      GetMeshUnpackingTransform(mesh, attribute_indices.position);
  uniforms.side_derivative_unpacking_transform =
      enable_shader_aa
          ? GetMeshUnpackingTransform(mesh, attribute_indices.side_derivative)
          : std::array<float, 4>{0.0f, 0.0f, 0.0f, 0.0f};
  uniforms.forward_derivative_unpacking_transform =
      enable_shader_aa ? GetMeshUnpackingTransform(
                             mesh, attribute_indices.forward_derivative)
                       : std::array<float, 4>{0.0f, 0.0f, 0.0f, 0.0f};
}

std::array<float, 16> AffineTransformToMat4(const AffineTransform& t) {
  return {
      t.M00(), t.M01(), 0.0f, 0.0f,  // Column 0
      t.M10(), t.M11(), 0.0f, 0.0f,  // Column 1
      0.0f,    0.0f,    1.0f, 0.0f,  // Column 2
      t.M20(), t.M21(), 0.0f, 1.0f,  // Column 3
  };
}

std::array<float, 4> AffineTransformLinearToVec4(const AffineTransform& t) {
  return {t.M00(), t.M01(), t.M10(), t.M11()};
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

TextureLayerParams TextureToLayoutParams(
    const BrushPaint::TilingTexture& tiling ABSL_ATTRIBUTE_LIFETIME_BOUND,
    float brush_size, Point first_input_pos, Point last_input_pos) {
  AffineTransform stroke_to_uv = ComputeTilingStrokeToUvTransform(
      tiling, brush_size, first_input_pos, last_input_pos);
  return {
      .client_id = tiling.client_texture_id,
      .wrap_x = tiling.wrap_x,
      .wrap_y = tiling.wrap_y,
      .shader_params = {
          .mapping_mode = kTextureMappingModeTiling,
          .blend_mode = static_cast<uint32_t>(tiling.blend_mode),
          .stroke_to_uv_linear = {stroke_to_uv.M00(), stroke_to_uv.M01(),
                                  stroke_to_uv.M10(), stroke_to_uv.M11()},
          .stroke_to_uv_offset = {stroke_to_uv.M20(), stroke_to_uv.M21()},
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

TextureLayerParams TextureToLayoutParams(
    const BrushPaint::TextureLayer& layer ABSL_ATTRIBUTE_LIFETIME_BOUND,
    float brush_size, Point first_input_pos, Point last_input_pos) {
  return std::visit(absl::Overload{
                        [&](const BrushPaint::TilingTexture& tiling) {
                          return TextureToLayoutParams(tiling, brush_size,
                                                       first_input_pos,
                                                       last_input_pos);
                        },
                        [](const BrushPaint::StampingTexture& stamping) {
                          return TextureToLayoutParams(stamping);
                        },
                    },
                    layer);
}

}  // namespace ink::rendering

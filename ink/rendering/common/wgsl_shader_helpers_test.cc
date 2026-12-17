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

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_coat.h"
#include "ink/brush/brush_paint.h"
#include "ink/brush/color_function.h"
#include "ink/brush/stock_brushes.h"
#include "ink/color/color.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/mesh.h"
#include "ink/geometry/mesh_packing_types.h"
#include "ink/geometry/point.h"
#include "ink/geometry/vec.h"
#include "ink/rendering/common/stroke_attribute_helpers.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/internal/stroke_vertex.h"
#include "ink/strokes/stroke.h"
#include "ink/types/duration.h"

namespace ink::rendering {
namespace {

using ::absl_testing::IsOk;
using ::ink::strokes_internal::StrokeVertex;
using ::testing::ElementsAre;
using ::testing::Eq;
using ::testing::FloatNear;

TEST(WgslShaderHelpersTest, MaxTextureLayersMatchesBrushPaint) {
  EXPECT_EQ(kMaxTextureLayers, BrushPaint::MaxTextureLayers());
}

TEST(WgslShaderHelpersTest, AffineTransformHelpersAreColumnMajor) {
  AffineTransform t(1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f);
  EXPECT_THAT(AffineTransformToMat4(t),
              ElementsAre(1.0f, 4.0f, 0.0f, 0.0f, 2.0f, 5.0f, 0.0f, 0.0f, 0.0f,
                          0.0f, 1.0f, 0.0f, 3.0f, 6.0f, 0.0f, 1.0f));
  EXPECT_THAT(AffineTransformLinearToVec4(t),
              ElementsAre(1.0f, 4.0f, 2.0f, 5.0f));
}

TEST(WgslShaderHelpersTest, EvaluateCoatColorAndMakeColorOklabUniform) {
  Color red = Color::FromUint8(255, 0, 0, 255);
  Color green = Color::FromUint8(0, 255, 0, 128);
  absl::StatusOr<Brush> brush =
      Brush::Create(stock_brushes::Marker(), red, 10.0f, 0.1f);
  ASSERT_THAT(brush, IsOk());

  EXPECT_EQ(EvaluateCoatColor(*brush, BrushPaint{}), red);

  BrushPaint replace_paint{
      .color_functions = {ColorFunction{ColorFunction::ReplaceColor{green}}},
  };
  EXPECT_EQ(EvaluateCoatColor(*brush, replace_paint), green);

  Color::OklabFloat expected = green.AsOklab();
  EXPECT_THAT(
      MakeColorOklabUniform(green),
      ElementsAre(expected.ok_L, expected.ok_a, expected.ok_b, expected.alpha));
}

TEST(WgslShaderHelpersTest, TextureToLayoutParamsPacksTilingAndStamping) {
  BrushPaint::TilingTexture tiling{
      .client_texture_id = "paper",
      .origin = BrushPaint::TextureOrigin::kLastStrokeInput,
      .size_unit = BrushPaint::TextureSizeUnit::kBrushSize,
      .wrap_x = BrushPaint::TextureWrap::kMirror,
      .wrap_y = BrushPaint::TextureWrap::kClamp,
      .size = Vec{0.25f, 0.25f},
      .offset = Vec{0.25f, 0.0f},
      .rotation = Angle::Degrees(90.0f),
      .blend_mode = BrushPaint::BlendMode::kSrcOver,
  };
  TextureLayerParams tiling_params = TextureToLayoutParams(
      tiling, /*brush_size=*/24.0f, /*first_input_pos=*/Point{10.0f, 20.0f},
      /*last_input_pos=*/Point{44.0f, 32.0f});
  EXPECT_EQ(tiling_params.client_id, "paper");
  EXPECT_EQ(tiling_params.wrap_x, BrushPaint::TextureWrap::kMirror);
  EXPECT_EQ(tiling_params.wrap_y, BrushPaint::TextureWrap::kClamp);
  EXPECT_EQ(tiling_params.shader_params.mapping_mode, 0u);
  EXPECT_EQ(tiling_params.shader_params.blend_mode,
            static_cast<uint32_t>(BrushPaint::BlendMode::kSrcOver));
  constexpr float kTol = 1e-5f;
  EXPECT_THAT(tiling_params.shader_params.stroke_to_uv_linear,
              ElementsAre(FloatNear(0.0f, kTol), FloatNear(-1.0f / 6.0f, kTol),
                          FloatNear(1.0f / 6.0f, kTol), FloatNear(0.0f, kTol)));
  EXPECT_THAT(tiling_params.shader_params.stroke_to_uv_offset,
              ElementsAre(FloatNear(-32.0f / 6.0f - 0.25f, kTol),
                          FloatNear(44.0f / 6.0f + 1.0f, kTol)));
  EXPECT_EQ(TextureToLayoutParams(BrushPaint::TextureLayer{tiling},
                                  /*brush_size=*/24.0f,
                                  /*first_input_pos=*/Point{10.0f, 20.0f},
                                  /*last_input_pos=*/Point{44.0f, 32.0f}),
            tiling_params);

  BrushPaint::StampingTexture stamping{
      .client_texture_id = "sparkle",
      .animation_frames = 6,
      .animation_rows = 2,
      .animation_columns = 3,
      .animation_repeat_mode = BrushPaint::AnimationRepeatMode::kReverse,
      .blend_mode = BrushPaint::BlendMode::kModulate,
  };
  TextureLayerParams expected_stamping{
      .client_id = "sparkle",
      .wrap_x = BrushPaint::TextureWrap::kClamp,
      .wrap_y = BrushPaint::TextureWrap::kClamp,
      .shader_params = {
          .mapping_mode = 1u,
          .blend_mode = static_cast<uint32_t>(BrushPaint::BlendMode::kModulate),
          .stamping_animation_frames = 6u,
          .stamping_animation_rows = 2u,
          .stamping_animation_columns = 3u,
          .stamping_animation_repeat_mode =
              static_cast<uint32_t>(BrushPaint::AnimationRepeatMode::kReverse),
      },
  };
  EXPECT_EQ(TextureToLayoutParams(stamping), expected_stamping);
  EXPECT_EQ(TextureToLayoutParams(BrushPaint::TextureLayer{stamping},
                                  /*brush_size=*/24.0f,
                                  /*first_input_pos=*/Point{10.0f, 20.0f},
                                  /*last_input_pos=*/Point{44.0f, 32.0f}),
            expected_stamping);
}

TEST(WgslShaderHelpersTest, CoatDrawPlanCreateSelectsPaintAndShaderAaPasses) {
  StrokeAttributeTypesAndOffsets full_offsets{
      .position_and_opacity_shift = {.type = AttributeType::kUByte4,
                                     .offset = 0},
      .side_derivative_and_label =
          TypeAndByteOffset{.type = AttributeType::kUByte4, .offset = 4},
      .forward_derivative_and_label =
          TypeAndByteOffset{.type = AttributeType::kUByte4, .offset = 8},
  };
  StrokeAttributeTypesAndOffsets missing_derivatives{
      .position_and_opacity_shift = {.type = AttributeType::kUByte4,
                                     .offset = 0},
  };
  StrokeAttributeTypesAndOffsets missing_forward_derivative{
      .position_and_opacity_shift = {.type = AttributeType::kUByte4,
                                     .offset = 0},
      .side_derivative_and_label =
          TypeAndByteOffset{.type = AttributeType::kUByte4, .offset = 4},
  };

  EXPECT_EQ(
      CoatDrawPlan::Create(
          BrushCoat{.paint_preferences = {}}, full_offsets,
          {.supports_self_overlap_discard = true, .request_shader_aa = true}),
      std::nullopt);

  BrushCoat discard_only{
      .paint_preferences = {
          {.self_overlap = BrushPaint::SelfOverlap::kDiscard}},
  };
  EXPECT_EQ(CoatDrawPlan::Create(discard_only, full_offsets,
                                 {.supports_self_overlap_discard = false,
                                  .request_shader_aa = true}),
            std::nullopt);

  std::optional<CoatDrawPlan> discard_with_aa = CoatDrawPlan::Create(
      discard_only, full_offsets,
      {.supports_self_overlap_discard = true, .request_shader_aa = true});
  ASSERT_TRUE(discard_with_aa.has_value());
  EXPECT_EQ(&discard_with_aa->Paint(), &discard_only.paint_preferences[0]);
  EXPECT_TRUE(discard_with_aa->UseDiscardStencil());
  EXPECT_THAT(
      discard_with_aa->ShaderAaPasses(),
      ElementsAre(ShaderAntiAliasing::kDisabled, ShaderAntiAliasing::kEnabled));

  std::optional<CoatDrawPlan> discard_without_aa = CoatDrawPlan::Create(
      discard_only, full_offsets,
      {.supports_self_overlap_discard = true, .request_shader_aa = false});
  ASSERT_TRUE(discard_without_aa.has_value());
  EXPECT_TRUE(discard_without_aa->UseDiscardStencil());
  EXPECT_THAT(discard_without_aa->ShaderAaPasses(),
              ElementsAre(ShaderAntiAliasing::kDisabled));

  // When shader-based AA is requested but derivative attributes are absent,
  // fall back to a single non-AA pass even under SelfOverlap::kDiscard.
  std::optional<CoatDrawPlan> discard_stripped_derivatives =
      CoatDrawPlan::Create(
          discard_only, missing_derivatives,
          {.supports_self_overlap_discard = true, .request_shader_aa = true});
  ASSERT_TRUE(discard_stripped_derivatives.has_value());
  EXPECT_TRUE(discard_stripped_derivatives->UseDiscardStencil());
  EXPECT_THAT(discard_stripped_derivatives->ShaderAaPasses(),
              ElementsAre(ShaderAntiAliasing::kDisabled));

  std::optional<CoatDrawPlan> discard_partial_derivatives =
      CoatDrawPlan::Create(
          discard_only, missing_forward_derivative,
          {.supports_self_overlap_discard = true, .request_shader_aa = true});
  ASSERT_TRUE(discard_partial_derivatives.has_value());
  EXPECT_TRUE(discard_partial_derivatives->UseDiscardStencil());
  EXPECT_THAT(discard_partial_derivatives->ShaderAaPasses(),
              ElementsAre(ShaderAntiAliasing::kDisabled));

  BrushCoat discard_with_fallback{
      .paint_preferences = {
          {.self_overlap = BrushPaint::SelfOverlap::kDiscard},
          {.self_overlap = BrushPaint::SelfOverlap::kAccumulate},
      },
  };
  std::optional<CoatDrawPlan> fallback = CoatDrawPlan::Create(
      discard_with_fallback, full_offsets,
      {.supports_self_overlap_discard = false, .request_shader_aa = true});
  ASSERT_TRUE(fallback.has_value());
  EXPECT_EQ(&fallback->Paint(), &discard_with_fallback.paint_preferences[1]);
  EXPECT_FALSE(fallback->UseDiscardStencil());
  EXPECT_THAT(fallback->ShaderAaPasses(),
              ElementsAre(ShaderAntiAliasing::kEnabled));

  std::optional<CoatDrawPlan> accumulate_stripped_derivatives =
      CoatDrawPlan::Create(
          discard_with_fallback, missing_derivatives,
          {.supports_self_overlap_discard = false, .request_shader_aa = true});
  ASSERT_TRUE(accumulate_stripped_derivatives.has_value());
  EXPECT_FALSE(accumulate_stripped_derivatives->UseDiscardStencil());
  EXPECT_THAT(accumulate_stripped_derivatives->ShaderAaPasses(),
              ElementsAre(ShaderAntiAliasing::kDisabled));
}

TEST(WgslShaderHelpersTest, MakeCoatUniformsValidatesOffsetsAndSetsPassFields) {
  absl::StatusOr<Brush> brush =
      Brush::Create(stock_brushes::Marker(), Color::Red(), 12.0f, 0.1f);
  ASSERT_THAT(brush, IsOk());
  BrushPaint paint;

  StrokeAttributeTypesAndOffsets missing_position{
      .position_and_opacity_shift = {.type = AttributeType::kUByte4,
                                     .offset = -1},
      .side_derivative_and_label =
          TypeAndByteOffset{.type = AttributeType::kUByte4, .offset = 4},
      .forward_derivative_and_label =
          TypeAndByteOffset{.type = AttributeType::kUByte4, .offset = 8},
  };
  EXPECT_THAT(MakeCoatUniforms({
                  .brush = *brush,
                  .paint = paint,
                  .attribute_offsets = missing_position,
              }),
              Eq(std::nullopt));

  StrokeAttributeTypesAndOffsets missing_derivatives{
      .position_and_opacity_shift = {.type = AttributeType::kUByte4,
                                     .offset = 0},
  };
  std::optional<Uniforms> no_aa_uniforms = MakeCoatUniforms({
      .brush = *brush,
      .paint = paint,
      .attribute_offsets = missing_derivatives,
  });
  ASSERT_TRUE(no_aa_uniforms.has_value());
  EXPECT_EQ(no_aa_uniforms->encode_output_as_srgb, 0u);
  EXPECT_EQ(no_aa_uniforms->side_derivative_and_label_offset, -1);
  EXPECT_EQ(no_aa_uniforms->forward_derivative_and_label_offset, -1);

  SetShaderAntiAliasingOffsets(missing_derivatives,
                               ShaderAntiAliasing::kEnabled, *no_aa_uniforms);
  EXPECT_EQ(no_aa_uniforms->side_derivative_and_label_offset, -1);
  EXPECT_EQ(no_aa_uniforms->forward_derivative_and_label_offset, -1);

  StrokeAttributeTypesAndOffsets full_offsets{
      .position_and_opacity_shift = {.type = AttributeType::kUByte4,
                                     .offset = 0},
      .hcl_shift =
          TypeAndByteOffset{.type = AttributeType::kUByte4, .offset = 4},
      .side_derivative_and_label =
          TypeAndByteOffset{.type = AttributeType::kUByte4, .offset = 8},
      .forward_derivative_and_label =
          TypeAndByteOffset{.type = AttributeType::kUByte4, .offset = 12},
      .surface_uv_and_paint_animation_offset =
          TypeAndByteOffset{.type = AttributeType::kUByte4, .offset = 16},
  };
  std::optional<Uniforms> uniforms = MakeCoatUniforms({
      .brush = *brush,
      .paint = paint,
      .attribute_offsets = full_offsets,
      .vertex_stride = 20,
      .paint_animation_progress = 0.5f,
      .encode_output_as_srgb = true,
  });
  ASSERT_TRUE(uniforms.has_value());
  EXPECT_EQ(uniforms->vertex_stride, 20);
  EXPECT_EQ(uniforms->position_and_opacity_shift_offset, 0u);
  EXPECT_EQ(uniforms->hcl_shift_offset, 4);
  EXPECT_EQ(uniforms->side_derivative_and_label_offset, -1);
  EXPECT_EQ(uniforms->forward_derivative_and_label_offset, -1);
  EXPECT_EQ(uniforms->surface_uv_and_paint_animation_offset_offset, 16);
  EXPECT_EQ(uniforms->paint_animation_progress, 0.5f);
  EXPECT_EQ(uniforms->encode_output_as_srgb, 1u);

  SetShaderAntiAliasingOffsets(full_offsets, ShaderAntiAliasing::kEnabled,
                               *uniforms);
  EXPECT_EQ(uniforms->side_derivative_and_label_offset, 8);
  EXPECT_EQ(uniforms->forward_derivative_and_label_offset, 12);

  SetShaderAntiAliasingOffsets(full_offsets, ShaderAntiAliasing::kDisabled,
                               *uniforms);
  EXPECT_EQ(uniforms->side_derivative_and_label_offset, -1);
  EXPECT_EQ(uniforms->forward_derivative_and_label_offset, -1);
}

TEST(WgslShaderHelpersTest, PackedMeshUnpackingTransforms) {
  absl::StatusOr<Brush> brush =
      Brush::Create(stock_brushes::Marker(), Color::Black(), 10.0f, 0.1f);
  ASSERT_THAT(brush, IsOk());
  absl::StatusOr<StrokeInputBatch> inputs = StrokeInputBatch::Create({
      {.tool_type = StrokeInput::ToolType::kStylus,
       .position = {10.0f, 20.0f},
       .elapsed_time = Duration32::Zero()},
      {.tool_type = StrokeInput::ToolType::kStylus,
       .position = {40.0f, 20.0f},
       .elapsed_time = Duration32::Seconds(0.1f)},
  });
  ASSERT_THAT(inputs, IsOk());
  Stroke stroke(*brush, *inputs);
  ASSERT_GT(stroke.GetShape().RenderGroupCount(), 0u);
  const Mesh& mesh = stroke.GetShape().RenderGroupMeshes(0)[0];
  StrokeVertex::FormatAttributeIndices indices =
      StrokeVertex::FindAttributeIndices(mesh.Format());

  EXPECT_THAT(GetMeshUnpackingTransform(mesh, -1),
              ElementsAre(0.0f, 0.0f, 0.0f, 0.0f));

  const MeshAttributeCodingParams& pos_params =
      mesh.VertexAttributeUnpackingParams(indices.position);
  ASSERT_GE(pos_params.components.Size(), 2u);
  std::array<float, 4> expected_pos = {
      pos_params.components[0].offset,
      pos_params.components[0].scale,
      pos_params.components[1].offset,
      pos_params.components[1].scale,
  };
  EXPECT_EQ(GetMeshUnpackingTransform(mesh, indices.position), expected_pos);

  Uniforms uniforms;
  SetPackedMeshUnpackingTransforms(mesh, indices, ShaderAntiAliasing::kEnabled,
                                   uniforms);
  EXPECT_EQ(uniforms.position_unpacking_transform, expected_pos);
  EXPECT_EQ(uniforms.side_derivative_unpacking_transform,
            GetMeshUnpackingTransform(mesh, indices.side_derivative));
  EXPECT_EQ(uniforms.forward_derivative_unpacking_transform,
            GetMeshUnpackingTransform(mesh, indices.forward_derivative));

  SetPackedMeshUnpackingTransforms(mesh, indices, ShaderAntiAliasing::kDisabled,
                                   uniforms);
  EXPECT_EQ(uniforms.position_unpacking_transform, expected_pos);
  EXPECT_THAT(uniforms.side_derivative_unpacking_transform,
              ElementsAre(0.0f, 0.0f, 0.0f, 0.0f));
  EXPECT_THAT(uniforms.forward_derivative_unpacking_transform,
              ElementsAre(0.0f, 0.0f, 0.0f, 0.0f));

  StrokeVertex::FormatAttributeIndices missing_derivative_indices = indices;
  missing_derivative_indices.side_derivative = -1;
  SetPackedMeshUnpackingTransforms(mesh, missing_derivative_indices,
                                   ShaderAntiAliasing::kEnabled, uniforms);
  EXPECT_EQ(uniforms.position_unpacking_transform, expected_pos);
  EXPECT_THAT(uniforms.side_derivative_unpacking_transform,
              ElementsAre(0.0f, 0.0f, 0.0f, 0.0f));
  EXPECT_THAT(uniforms.forward_derivative_unpacking_transform,
              ElementsAre(0.0f, 0.0f, 0.0f, 0.0f));
}

}  // namespace
}  // namespace ink::rendering

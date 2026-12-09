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

#include <cstdint>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_paint.h"
#include "ink/brush/color_function.h"
#include "ink/brush/stock_brushes.h"
#include "ink/color/color.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/mesh.h"
#include "ink/geometry/mesh_packing_types.h"
#include "ink/geometry/vec.h"
#include "ink/rendering/opengl/gl_functions.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/stroke.h"
#include "ink/types/duration.h"

namespace ink::rendering::opengl_internal {
namespace {

using ::absl_testing::IsOk;
using ::testing::ElementsAre;
using ::testing::Lt;

TEST(ShaderUniformsTest, AffineTransformToMat4IsColumnMajor) {
  AffineTransform t(1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f);
  EXPECT_THAT(AffineTransformToMat4(t),
              ElementsAre(1.0f, 4.0f, 0.0f, 0.0f, 2.0f, 5.0f, 0.0f, 0.0f, 0.0f,
                          0.0f, 1.0f, 0.0f, 3.0f, 6.0f, 0.0f, 1.0f));
}

TEST(ShaderUniformsTest, CanvasToNdcForGlslCancelsNagaYFlipAndRemapsZ) {
  // Standard top-down 100x200 canvas-to-NDC transform:
  // x' = 0.02*x - 1, y' = -0.01*y + 1.
  AffineTransform t(0.02f, 0.0f, -1.0f, 0.0f, -0.01f, 1.0f);
  EXPECT_THAT(CanvasToNdcForGlsl(t),
              ElementsAre(0.02f, 0.0f, 0.0f, 0.0f, 0.0f, 0.01f, 0.0f, 0.0f,
                          0.0f, 0.0f, 1.0f, 0.0f, -1.0f, -1.0f, 0.5f, 1.0f));
}

TEST(ShaderUniformsTest, EvaluateCoatColorAndMakeColorOklabUniform) {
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

TEST(ShaderUniformsTest, GetMeshUnpackingTransformHandlesValidAndInvalidIndex) {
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

  EXPECT_THAT(GetMeshUnpackingTransform(mesh, -1),
              ElementsAre(0.0f, 0.0f, 0.0f, 0.0f));

  const MeshAttributeCodingParams& pos_params =
      mesh.VertexAttributeUnpackingParams(0);
  ASSERT_GE(pos_params.components.Size(), 2u);
  EXPECT_THAT(GetMeshUnpackingTransform(mesh, 0),
              ElementsAre(pos_params.components[0].offset,
                          pos_params.components[0].scale,
                          pos_params.components[1].offset,
                          pos_params.components[1].scale));
}

TEST(ShaderUniformsTest, WrapModeMappingCoversAllModes) {
  EXPECT_EQ(WrapModeIndex(BrushPaint::TextureWrap::kRepeat), 0u);
  EXPECT_EQ(WrapModeIndex(BrushPaint::TextureWrap::kMirror), 1u);
  EXPECT_EQ(WrapModeIndex(BrushPaint::TextureWrap::kClamp), 2u);
  EXPECT_THAT(WrapModeIndex(BrushPaint::TextureWrap::kClamp),
              Lt(kWrapModeCount));

  EXPECT_EQ(WrapModeToGl(BrushPaint::TextureWrap::kRepeat),
            static_cast<GlInt>(kGlRepeat));
  EXPECT_EQ(WrapModeToGl(BrushPaint::TextureWrap::kMirror),
            static_cast<GlInt>(kGlMirroredRepeat));
  EXPECT_EQ(WrapModeToGl(BrushPaint::TextureWrap::kClamp),
            static_cast<GlInt>(kGlClampToEdge));
}

TEST(ShaderUniformsTest, TextureToLayoutParamsPacksTilingAndStamping) {
  BrushPaint::TilingTexture tiling{
      .client_texture_id = "paper",
      .origin = BrushPaint::TextureOrigin::kFirstStrokeInput,
      .size_unit = BrushPaint::TextureSizeUnit::kBrushSize,
      .wrap_x = BrushPaint::TextureWrap::kMirror,
      .wrap_y = BrushPaint::TextureWrap::kClamp,
      .size = Vec{12.0f, 24.0f},
      .offset = Vec{0.25f, 0.75f},
      .rotation = Angle::Radians(1.5f),
      .blend_mode = BrushPaint::BlendMode::kSrcOver,
  };
  EXPECT_EQ(TextureToLayoutParams(tiling),
            (TextureLayerParams{
                .client_id = "paper",
                .wrap_x = BrushPaint::TextureWrap::kMirror,
                .wrap_y = BrushPaint::TextureWrap::kClamp,
                .shader_params = {
                    .mapping_mode = 0u,
                    .blend_mode =
                        static_cast<uint32_t>(BrushPaint::BlendMode::kSrcOver),
                    .tiling_origin = static_cast<uint32_t>(
                        BrushPaint::TextureOrigin::kFirstStrokeInput),
                    .tiling_size_unit = static_cast<uint32_t>(
                        BrushPaint::TextureSizeUnit::kBrushSize),
                    .tiling_size = {12.0f, 24.0f},
                    .tiling_offset = {0.25f, 0.75f},
                    .tiling_rotation = 1.5f,
                },
            }));

  BrushPaint::StampingTexture stamping{
      .client_texture_id = "sparkle",
      .animation_frames = 6,
      .animation_rows = 2,
      .animation_columns = 3,
      .animation_repeat_mode = BrushPaint::AnimationRepeatMode::kReverse,
      .blend_mode = BrushPaint::BlendMode::kModulate,
  };
  EXPECT_EQ(TextureToLayoutParams(stamping),
            (TextureLayerParams{
                .client_id = "sparkle",
                .wrap_x = BrushPaint::TextureWrap::kClamp,
                .wrap_y = BrushPaint::TextureWrap::kClamp,
                .shader_params = {
                    .mapping_mode = 1u,
                    .blend_mode =
                        static_cast<uint32_t>(BrushPaint::BlendMode::kModulate),
                    .stamping_animation_frames = 6u,
                    .stamping_animation_rows = 2u,
                    .stamping_animation_columns = 3u,
                    .stamping_animation_repeat_mode = static_cast<uint32_t>(
                        BrushPaint::AnimationRepeatMode::kReverse),
                },
            }));
}

}  // namespace
}  // namespace ink::rendering::opengl_internal

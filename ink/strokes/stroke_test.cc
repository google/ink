// Copyright 2024 Google LLC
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

#include "ink/strokes/stroke.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/log/absl_check.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_behavior.h"
#include "ink/brush/brush_coat.h"
#include "ink/brush/brush_family.h"
#include "ink/brush/brush_paint.h"
#include "ink/brush/brush_tip.h"
#include "ink/brush/easing_function.h"
#include "ink/brush/fuzz_domains.h"
#include "ink/brush/type_matchers.h"
#include "ink/color/color.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/box.h"
#include "ink/geometry/box_accumulator.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/mesh_test_helpers.h"
#include "ink/geometry/partitioned_mesh.h"
#include "ink/geometry/point.h"
#include "ink/geometry/type_matchers.h"
#include "ink/strokes/in_progress_stroke.h"
#include "ink/strokes/input/fuzz_domains.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/input/type_matchers.h"
#include "ink/types/duration.h"

namespace ink {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::StatusIs;
using ::testing::Ge;
using ::testing::IsEmpty;
using ::testing::Not;
using ::testing::SizeIs;

constexpr absl::string_view kTestTextureId = "test-texture";

Brush CreateBrush() {
  auto family = BrushFamily::Create(
      {.scale = {0.5, 0.7}, .corner_rounding = 0, .rotation = kFullTurn / 8},
      {.texture_layers = {BrushPaint::StampingTexture{
           .client_texture_id = std::string(kTestTextureId),
           .blend_mode = BrushPaint::BlendMode::kSrcAtop}}},
      BrushFamily::DefaultInputModel(),
      {.client_brush_family_id =
           "//test/brush-family:awesome-rectangular-brush"});
  ABSL_CHECK_OK(family);
  Color color;
  float brush_size = 10;
  float brush_epsilon = 0.01;
  auto brush = Brush::Create(*family, color, brush_size, brush_epsilon);
  ABSL_CHECK_OK(brush);
  return *brush;
}

StrokeInputBatch CreateFilledInputs() {
  absl::StatusOr<StrokeInputBatch> inputs =
      StrokeInputBatch::Create({{.tool_type = StrokeInput::ToolType::kStylus,
                                 .position = {10, 3},
                                 .elapsed_time = Duration32::Seconds(0),
                                 .pressure = StrokeInput::kNoPressure,
                                 .tilt = StrokeInput::kNoTilt,
                                 .orientation = StrokeInput::kNoOrientation,
                                 .barrel_twist = StrokeInput::kNoBarrelTwist},
                                {.tool_type = StrokeInput::ToolType::kStylus,
                                 .position = {11, 5},
                                 .elapsed_time = Duration32::Seconds(1),
                                 .pressure = StrokeInput::kNoPressure,
                                 .tilt = StrokeInput::kNoTilt,
                                 .orientation = StrokeInput::kNoOrientation,
                                 .barrel_twist = StrokeInput::kNoBarrelTwist},
                                {.tool_type = StrokeInput::ToolType::kStylus,
                                 .position = {12, 2},
                                 .elapsed_time = Duration32::Seconds(2),
                                 .pressure = StrokeInput::kNoPressure,
                                 .tilt = StrokeInput::kNoTilt,
                                 .orientation = StrokeInput::kNoOrientation,
                                 .barrel_twist = StrokeInput::kNoBarrelTwist}});
  ABSL_CHECK_OK(inputs);
  return *inputs;
}

StrokeInputBatch CreateEmptyInputs() { return StrokeInputBatch(); }

PartitionedMesh CreateFilledShape() {
  auto shape = PartitionedMesh::FromMutableMesh(
      MakeStraightLineMutableMesh(18, MakeSinglePackedPositionFormat()),
      {{1, 5, 4, 0}, {5, 9, 4}});
  ABSL_CHECK_OK(shape);
  return *shape;
}

TEST(StrokeTest, ConstructFromBrush) {
  Brush brush = CreateBrush();
  Stroke stroke(brush);

  EXPECT_EQ(brush.CoatCount(), 1u);
  ASSERT_EQ(stroke.GetShape().RenderGroupCount(), 1u);
  EXPECT_THAT(stroke.GetShape().RenderGroupMeshes(0), IsEmpty());
  EXPECT_TRUE(stroke.GetShape().Bounds().IsEmpty());
}

TEST(StrokeTest, ConstructFromBrushAndInputs) {
  Brush brush = CreateBrush();
  StrokeInputBatch inputs = CreateFilledInputs();
  Stroke stroke(brush, inputs);

  EXPECT_EQ(stroke.GetShape().Meshes().size(), 1u);
  EXPECT_THAT(stroke.GetShape().Bounds(),
              BoxAccumulatorNear(
                  Box::FromTwoPoints({5.757, -2.243}, {16.243, 9.230}), 0.001));

  // Modifying the original brush and inputs should not modify the Stroke since
  // it has its own copies.
  ASSERT_THAT(brush.SetSize(27), IsOk());
  ASSERT_THAT(inputs.Append({.tool_type = StrokeInput::ToolType::kStylus,
                             .position = {4, 5},
                             .elapsed_time = Duration32::Seconds(3)}),
              IsOk());

  EXPECT_EQ(stroke.GetBrush().GetSize(), 10u);
  EXPECT_EQ(stroke.GetInputs().Size(), 3u);
}

TEST(StrokeTest, ConstructFromBrushAndInputsAndShape) {
  Brush brush = CreateBrush();
  StrokeInputBatch inputs = CreateFilledInputs();
  PartitionedMesh shape = CreateFilledShape();
  Stroke stroke(brush, inputs, shape);

  // The same `Mesh` instances are shared rather than copied.
  EXPECT_THAT(stroke.GetShape(), PartitionedMeshShallowEq(shape));

  // Modifying the original brush and inputs should not modify the Stroke since
  // it has its own copies.
  ASSERT_THAT(brush.SetSize(27), IsOk());
  ASSERT_THAT(inputs.Append({.tool_type = StrokeInput::ToolType::kStylus,
                             .position = {4, 5},
                             .elapsed_time = Duration32::Seconds(3)}),
              IsOk());

  EXPECT_EQ(stroke.GetBrush().GetSize(), 10u);
  EXPECT_EQ(stroke.GetInputs().Size(), 3u);
  EXPECT_THAT(stroke.GetShape(), PartitionedMeshDeepEq(CreateFilledShape()));
}

TEST(StrokeTest, GetBounds) {
  Brush brush = CreateBrush();
  StrokeInputBatch inputs = CreateFilledInputs();
  PartitionedMesh shape = CreateFilledShape();
  Stroke stroke(brush, inputs, shape);

  EXPECT_THAT(stroke.GetShape().Bounds(),
              BoxAccumulatorEq(Box::FromTwoPoints({0, -1}, {19, 0})));
}

TEST(StrokeTest, GetBoundsWithEmptyMesh) {
  Brush brush = CreateBrush();
  StrokeInputBatch empty_inputs = CreateEmptyInputs();
  Stroke stroke(brush, empty_inputs);

  EXPECT_EQ(stroke.GetShape().Meshes().size(), 0u);
  EXPECT_TRUE(stroke.GetShape().Bounds().IsEmpty());
}

TEST(StrokeTest, GetBrush) {
  auto brush = Brush::Create({}, Color::Red(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateEmptyInputs());
  EXPECT_THAT(stroke.GetBrush(), BrushEq(*brush));
}

TEST(StrokeTest, SetBrushColor) {
  auto brush = Brush::Create({}, Color::Red(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateEmptyInputs());
  EXPECT_THAT(stroke.GetBrush(), BrushEq(*brush));

  stroke.SetBrushColor(Color::Blue());
  EXPECT_EQ(stroke.GetBrush().GetColor(), Color::Blue());
}

TEST(StrokeTest, SetValidBrushSize) {
  auto brush = Brush::Create({}, Color::Red(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs(), CreateFilledShape());
  auto mbr_before = stroke.GetShape().Bounds().AsBox();
  ASSERT_TRUE(mbr_before.has_value());
  EXPECT_EQ(stroke.GetBrush().GetSize(), 12u);
  EXPECT_THAT(stroke.SetBrushSize(80), IsOk());
  EXPECT_EQ(stroke.GetBrush().GetSize(), 80u);
  auto mbr_after = stroke.GetShape().Bounds().AsBox();
  EXPECT_TRUE(mbr_after.has_value());
  EXPECT_THAT(*mbr_before, Not(BoxEq(*mbr_after)));
}

TEST(StrokeTest, SetInvalidBrushSize) {
  auto brush = Brush::Create({}, Color::Red(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs(), CreateFilledShape());
  EXPECT_EQ(stroke.GetBrush().GetSize(), 12);
  EXPECT_THAT(stroke.SetBrushSize(-2),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_EQ(stroke.GetBrush().GetSize(), 12);
}

TEST(StrokeTest, SetBrushSizeToSameValueDoesNotRegenerateShape) {
  absl::StatusOr<Brush> brush = Brush::Create({}, Color::Red(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs(), CreateFilledShape());
  PartitionedMesh shape = stroke.GetShape();

  // Setting to the same size should not regenerate the shape.
  EXPECT_THAT(stroke.SetBrushSize(12), IsOk());
  EXPECT_THAT(stroke.GetShape(), PartitionedMeshShallowEq(shape));
}

TEST(StrokeTest, SetBrushEpsilonChangesEpsilonAndShape) {
  absl::StatusOr<Brush> brush = Brush::Create({}, Color::Red(), 12, 1.25);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs(), CreateFilledShape());
  EXPECT_EQ(stroke.GetBrush().GetEpsilon(), 1.25);
  PartitionedMesh shape = stroke.GetShape();

  EXPECT_THAT(stroke.SetBrushEpsilon(0.5), IsOk());
  EXPECT_EQ(stroke.GetBrush().GetEpsilon(), 0.5);
  EXPECT_THAT(stroke.GetShape(), Not(PartitionedMeshShallowEq(shape)));
  EXPECT_THAT(stroke.GetShape(), Not(PartitionedMeshDeepEq(shape)));
}

TEST(StrokeTest, SetBrushEpsilonToInvalidValueReturnsError) {
  absl::StatusOr<Brush> brush = Brush::Create({}, Color::Red(), 12, 1.25);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs(), CreateFilledShape());
  EXPECT_EQ(stroke.GetBrush().GetEpsilon(), 1.25);

  EXPECT_THAT(stroke.SetBrushEpsilon(-2),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_EQ(stroke.GetBrush().GetEpsilon(), 1.25);
}

TEST(StrokeTest, SetBrushEpsilonToSameValueDoesNotRegenerateShape) {
  absl::StatusOr<Brush> brush = Brush::Create({}, Color::Red(), 12, 1.25);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs(), CreateFilledShape());
  PartitionedMesh shape = stroke.GetShape();

  // Setting to the same epsilon should not regenerate the shape.
  EXPECT_THAT(stroke.SetBrushEpsilon(1.25), IsOk());
  EXPECT_THAT(stroke.GetShape(), PartitionedMeshShallowEq(shape));
}

TEST(StrokeTest, ConstructorBrushOnly) {
  auto brush = Brush::Create({}, Color::Red(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush);
  EXPECT_THAT(stroke.GetBrush(), BrushEq(*brush));
  EXPECT_EQ(stroke.GetInputs().Size(), 0u);
  EXPECT_TRUE(stroke.GetShape().Bounds().IsEmpty());
}

TEST(StrokeTest, ConstructorBrushStrokeInputBatch) {
  auto brush = Brush::Create({}, Color::Red(), 12, 1);
  auto inputs = CreateFilledInputs();
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, inputs);
  EXPECT_THAT(stroke.GetBrush(), BrushEq(*brush));
  EXPECT_EQ(stroke.GetInputs().Size(), inputs.Size());
  ASSERT_THAT(stroke.GetShape().Meshes(), SizeIs(1));
  EXPECT_EQ(stroke.GetShape().Meshes()[0].VertexCount(), 11u);
  EXPECT_FALSE(stroke.GetShape().Bounds().IsEmpty());
}

TEST(StrokeTest, ConstructorBrushStrokeInputBatchSize1) {
  absl::StatusOr<Brush> brush = Brush::Create({}, Color::Red(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  absl::StatusOr<StrokeInputBatch> inputs =
      StrokeInputBatch::Create({{.tool_type = StrokeInput::ToolType::kStylus,
                                 .position = {-1.0f, -1.0f},
                                 .elapsed_time = Duration32::Seconds(5),
                                 .pressure = -1}});
  ASSERT_THAT(inputs, IsOk());
  Stroke stroke(*brush, *inputs);
  EXPECT_THAT(stroke.GetBrush(), BrushEq(*brush));
  EXPECT_EQ(stroke.GetInputs().Size(), inputs->Size());
  ASSERT_THAT(stroke.GetShape().Meshes(), SizeIs(1));
  EXPECT_EQ(stroke.GetShape().Meshes()[0].VertexCount(), 6u);
  EXPECT_FALSE(stroke.GetShape().Bounds().IsEmpty());
}

TEST(StrokeTest, ConstructorBrushEmptyStrokeInputBatch) {
  absl::StatusOr<Brush> brush = Brush::Create({}, Color::Red(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, StrokeInputBatch());
  EXPECT_THAT(stroke.GetBrush(), BrushEq(*brush));
  EXPECT_EQ(stroke.GetInputs().Size(), 0u);
  EXPECT_EQ(stroke.GetShape().Meshes().size(), 0u);
  EXPECT_TRUE(stroke.GetShape().Bounds().IsEmpty());
}

TEST(StrokeTest, ConstructorBrushStrokeInputBatchShape) {
  PartitionedMesh shape = CreateFilledShape();
  StrokeInputBatch inputs = CreateFilledInputs();
  Brush brush = CreateBrush();

  Stroke stroke(brush, inputs, shape);

  PartitionedMesh shape_out = stroke.GetShape();
  StrokeInputBatch inputs_out = stroke.GetInputs();
  EXPECT_EQ(shape_out.Meshes().size(), 1u);
  ASSERT_EQ(shape_out.RenderGroupCount(), 1u);
  EXPECT_EQ(shape_out.OutlineCount(0), 2u);
  EXPECT_EQ(inputs_out.Size(), inputs.Size());
  EXPECT_THAT(inputs_out.First().position, PointEq(inputs.First().position));
  EXPECT_THAT(stroke.GetBrush(), BrushEq(brush));
}

TEST(StrokeTest, ConstructorBrushEmptyStrokeInputBatchShape) {
  Brush brush = CreateBrush();

  Stroke stroke(
      brush, StrokeInputBatch(),
      *PartitionedMesh::FromMeshGroups({PartitionedMesh::MeshGroup{}}));

  PartitionedMesh shape_out = stroke.GetShape();
  StrokeInputBatch inputs_out = stroke.GetInputs();
  ASSERT_EQ(shape_out.RenderGroupCount(), 1u);
  EXPECT_THAT(shape_out.RenderGroupMeshes(0), IsEmpty());
  EXPECT_EQ(inputs_out.Size(), 0u);
  EXPECT_TRUE(shape_out.Bounds().IsEmpty());
  EXPECT_THAT(stroke.GetBrush(), BrushEq(brush));
}

TEST(StrokeTest, CopyAndMove) {
  {
    Stroke stroke(CreateBrush(), CreateFilledInputs(), CreateFilledShape());

    Stroke copied_stroke = stroke;
    EXPECT_THAT(copied_stroke.GetBrush(), BrushEq(stroke.GetBrush()));
    EXPECT_THAT(copied_stroke.GetInputs(),
                StrokeInputBatchEq(stroke.GetInputs()));
  }
  {
    auto brush = Brush::Create({}, Color::Red(), 12, 1);
    Stroke stroke(*brush, CreateFilledInputs(), CreateFilledShape());

    Stroke copied_stroke(CreateBrush());
    copied_stroke = stroke;
    EXPECT_THAT(copied_stroke.GetBrush(), BrushEq(stroke.GetBrush()));
    EXPECT_THAT(copied_stroke.GetInputs(),
                StrokeInputBatchEq(stroke.GetInputs()));
  }
  {
    Stroke stroke(CreateBrush(), CreateFilledInputs(), CreateFilledShape());

    Stroke copied_stroke = stroke;
    Stroke moved_stroke = std::move(stroke);
    EXPECT_THAT(moved_stroke.GetBrush(), BrushEq(copied_stroke.GetBrush()));
    EXPECT_THAT(moved_stroke.GetInputs(),
                StrokeInputBatchEq(copied_stroke.GetInputs()));
  }
  {
    auto brush = Brush::Create({}, Color::Red(), 12, 1);
    Stroke stroke(*brush, CreateFilledInputs(), CreateFilledShape());

    Stroke copied_stroke = stroke;
    Stroke moved_stroke(CreateBrush());
    moved_stroke = std::move(stroke);
    EXPECT_THAT(moved_stroke.GetBrush(), BrushEq(copied_stroke.GetBrush()));
    EXPECT_THAT(moved_stroke.GetInputs(),
                StrokeInputBatchEq(copied_stroke.GetInputs()));
  }
}

TEST(StrokeTest, SetBrushAndInputs) {
  Brush brush;
  Stroke stroke(brush);

  ASSERT_THAT(stroke.GetBrush(), BrushEq(brush));
  ASSERT_EQ(stroke.GetInputs().Size(), 0u);
  EXPECT_EQ(stroke.GetShape().Meshes().size(), 0u);
  ASSERT_TRUE(stroke.GetShape().Bounds().IsEmpty());

  auto set_brush = Brush::Create({}, Color::Red(), 12, 1);
  StrokeInputBatch inputs = CreateFilledInputs();

  stroke.SetBrushAndInputs(*set_brush, inputs);
  EXPECT_THAT(stroke.GetBrush(), BrushEq(*set_brush));
  EXPECT_EQ(stroke.GetInputs().Size(), inputs.Size());
  ASSERT_THAT(stroke.GetShape().Meshes(), SizeIs(1));
  EXPECT_EQ(stroke.GetShape().Meshes()[0].VertexCount(), 11u);
  ASSERT_FALSE(stroke.GetShape().Bounds().IsEmpty());
}

TEST(StrokeTest, SetInputGetInputs) {
  Stroke stroke(CreateBrush());
  {
    ASSERT_EQ(stroke.GetInputs().Size(), 0u);
    StrokeInputBatch inputs = CreateFilledInputs();
    stroke.SetInputs(inputs);
    ASSERT_EQ(stroke.GetInputs().Size(), inputs.Size());
    ASSERT_THAT(stroke.GetShape().Meshes(), SizeIs(1));
    EXPECT_EQ(stroke.GetShape().Meshes()[0].VertexCount(), 16u);
    ASSERT_FALSE(stroke.GetShape().Bounds().IsEmpty());
  }
  {
    ASSERT_GT(stroke.GetInputs().Size(), 0u);
    stroke.SetInputs(StrokeInputBatch());
    EXPECT_EQ(stroke.GetInputs().Size(), 0u);
    EXPECT_EQ(stroke.GetShape().Meshes().size(), 0u);
    ASSERT_TRUE(stroke.GetShape().Bounds().IsEmpty());
  }
}

TEST(StrokeTest, SetBrushDifferentColor) {
  auto brush = Brush::Create({}, Color::Black(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs());
  ASSERT_THAT(stroke.GetBrush(), BrushEq(*brush));
  PartitionedMesh shape = stroke.GetShape();

  // Color change should change the brush but not regenerate the shape.
  auto new_brush = Brush::Create({}, Color::Red(), 12, 1);
  ASSERT_THAT(new_brush, IsOk());
  stroke.SetBrush(*new_brush);
  EXPECT_THAT(stroke.GetBrush(), BrushEq(*new_brush));
  EXPECT_THAT(stroke.GetShape(), PartitionedMeshShallowEq(shape));
}

TEST(StrokeTest, SetBrushDifferentSize) {
  auto brush = Brush::Create({}, Color::Black(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs(), CreateFilledShape());
  ASSERT_THAT(stroke.GetBrush(), BrushEq(*brush));
  PartitionedMesh shape = stroke.GetShape();
  ASSERT_THAT(stroke.GetShape().Meshes(), SizeIs(1));
  ASSERT_GT(shape.Meshes()[0].VertexCount(), 0u);

  // Changing brush size should change the brush and regenerate the shape.
  auto new_brush = Brush::Create({}, Color::Red(), 5, 1);
  ASSERT_THAT(new_brush, IsOk());
  stroke.SetBrush(*new_brush);
  ASSERT_THAT(stroke.GetBrush(), BrushEq(*new_brush));
  EXPECT_THAT(stroke.GetShape(), Not(PartitionedMeshShallowEq(shape)));
  EXPECT_THAT(stroke.GetShape(), Not(PartitionedMeshDeepEq(shape)));

  ASSERT_THAT(stroke.GetShape().Meshes(), SizeIs(Ge(1)));
  EXPECT_GT(stroke.GetShape().Meshes()[0].VertexCount(), 0u);
  ASSERT_EQ(stroke.GetShape().RenderGroupCount(), 1u);
  ASSERT_GT(stroke.GetShape().OutlineCount(0), 0u);
  EXPECT_GT(stroke.GetShape().Outline(0, 0).size(), 0u);
  EXPECT_FALSE(stroke.GetShape().Bounds().IsEmpty());
}

TEST(StrokeTest, SetBrushDifferentEpsilon) {
  auto brush = Brush::Create({}, Color::Black(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs());
  ASSERT_THAT(stroke.GetBrush(), BrushEq(*brush));
  PartitionedMesh shape = stroke.GetShape();

  // Changing brush epsilon should change the brush and regenerate the shape.
  auto new_brush = Brush::Create({}, Color::Red(), 12, 0.6);
  ASSERT_THAT(new_brush, IsOk());
  stroke.SetBrush(*new_brush);
  ASSERT_THAT(stroke.GetBrush(), BrushEq(*new_brush));
  EXPECT_THAT(stroke.GetShape(), Not(PartitionedMeshShallowEq(shape)));
  EXPECT_THAT(stroke.GetShape(), Not(PartitionedMeshDeepEq(shape)));
}

TEST(StrokeTest, SetBrushWithDifferentTipRegeneratesShape) {
  absl::StatusOr<BrushFamily> brush_family =
      BrushFamily::Create({.scale = {1, 0.5}}, {});
  ASSERT_THAT(brush_family, IsOk());
  absl::StatusOr<Brush> brush =
      Brush::Create(*brush_family, Color::Black(), 12, 0.6);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs());
  EXPECT_THAT(stroke.GetBrush(), BrushEq(*brush));
  PartitionedMesh shape = stroke.GetShape();

  // Changing brush tip should change the brush and regenerate the shape.
  absl::StatusOr<BrushFamily> new_family =
      BrushFamily::Create({.scale = {0.3, 1}}, {});
  ASSERT_THAT(new_family, IsOk());
  absl::StatusOr<Brush> new_brush =
      Brush::Create(*new_family, Color::Black(), 12, 0.6);
  ASSERT_THAT(new_brush, IsOk());
  stroke.SetBrush(*new_brush);
  EXPECT_THAT(stroke.GetBrush(), BrushEq(*new_brush));
  EXPECT_THAT(stroke.GetShape(), Not(PartitionedMeshShallowEq(shape)));
  EXPECT_THAT(stroke.GetShape(), Not(PartitionedMeshDeepEq(shape)));
}

TEST(StrokeTest, GetBrushFamily) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{}, BrushPaint{}, BrushFamily::DefaultInputModel(),
      {.client_brush_family_id = "ink://ink/brush-family:highlighter:1"});
  ASSERT_THAT(family, IsOk());
  absl::StatusOr<Brush> brush = Brush::Create(*family, Color::Red(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs(), CreateFilledShape());

  EXPECT_THAT(stroke.GetBrushFamily(), BrushFamilyEq(*family));
}

TEST(StrokeTest, SetBrushFamily) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{}, BrushPaint{}, BrushFamily::DefaultInputModel(),
      {.client_brush_family_id = "ink://ink/brush-family:highlighter:1"});
  ASSERT_THAT(family, IsOk());
  absl::StatusOr<Brush> brush = Brush::Create(*family, Color::Red(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs(), CreateFilledShape());
  EXPECT_THAT(stroke.GetBrushFamily(), BrushFamilyEq(*family));

  absl::StatusOr<BrushFamily> new_family = BrushFamily::Create(
      BrushTip{}, BrushPaint{}, BrushFamily::DefaultInputModel(),
      {.client_brush_family_id = "ink://ink/brush-family:marker"});
  ASSERT_THAT(new_family, IsOk());
  stroke.SetBrushFamily(*new_family);
  EXPECT_THAT(stroke.GetBrushFamily(), Not(BrushFamilyEq(*family)));
  EXPECT_THAT(stroke.GetBrushFamily(), BrushFamilyEq(*new_family));
}

TEST(StrokeTest, SetBrushFamilyWithDifferentTipRegeneratesShape) {
  absl::StatusOr<BrushFamily> family =
      BrushFamily::Create({.scale = {1, 0.5}}, {});
  ASSERT_THAT(family, IsOk());
  absl::StatusOr<Brush> brush = Brush::Create(*family, Color::Red(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs(), CreateFilledShape());
  EXPECT_THAT(stroke.GetBrushFamily(), BrushFamilyEq(*family));
  PartitionedMesh shape = stroke.GetShape();

  // Changing brush tip should change the brush and regenerate the shape.
  absl::StatusOr<BrushFamily> new_family =
      BrushFamily::Create({.scale = {0.3, 1}}, {});
  ASSERT_THAT(new_family, IsOk());
  stroke.SetBrushFamily(*new_family);
  EXPECT_THAT(stroke.GetBrushFamily(), BrushFamilyEq(*new_family));
  EXPECT_THAT(stroke.GetShape(), Not(PartitionedMeshShallowEq(shape)));
  EXPECT_THAT(stroke.GetShape(), Not(PartitionedMeshDeepEq(shape)));
}

TEST(StrokeTest, ShapeSupportsBrush) {
  auto brush = Brush::Create({}, Color::Black(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs());

  // Same brush is supported.
  EXPECT_TRUE(stroke.ShapeSupportsBrush(*brush));

  // Different color is supported.
  auto brush_different_color = Brush::Create({}, Color::Red(), 12, 1);
  ASSERT_THAT(brush_different_color, IsOk());
  EXPECT_TRUE(stroke.ShapeSupportsBrush(*brush_different_color));

  // Different size is not supported.
  auto brush_different_size = Brush::Create({}, Color::Black(), 5, 1);
  ASSERT_THAT(brush_different_size, IsOk());
  EXPECT_FALSE(stroke.ShapeSupportsBrush(*brush_different_size));

  // Different epsilon is not supported.
  auto brush_different_epsilon = Brush::Create({}, Color::Black(), 12, 0.5);
  ASSERT_THAT(brush_different_epsilon, IsOk());
  EXPECT_FALSE(stroke.ShapeSupportsBrush(*brush_different_epsilon));

  // Different family (e.g. different tip) is not supported.
  absl::StatusOr<BrushFamily> different_family =
      BrushFamily::Create({.scale = {0.3, 1}}, {});
  ASSERT_THAT(different_family, IsOk());
  auto brush_different_family =
      Brush::Create(*different_family, Color::Black(), 12, 1);
  ASSERT_THAT(brush_different_family, IsOk());
  EXPECT_FALSE(stroke.ShapeSupportsBrush(*brush_different_family));
}

TEST(StrokeTest, ShapeSupportsBrushFamily) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{.scale = {1, 0.5}}, BrushPaint{},
      BrushFamily::DefaultInputModel(), {.client_brush_family_id = "family-1"});
  ASSERT_THAT(family, IsOk());
  absl::StatusOr<Brush> brush = Brush::Create(*family, Color::Black(), 12, 1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs());

  // Same family is supported.
  EXPECT_TRUE(stroke.ShapeSupportsBrushFamily(*family));

  // Family with different metadata is supported.
  absl::StatusOr<BrushFamily> family_different_metadata = BrushFamily::Create(
      BrushTip{.scale = {1, 0.5}}, BrushPaint{},
      BrushFamily::DefaultInputModel(), {.client_brush_family_id = "family-2"});
  ASSERT_THAT(family_different_metadata, IsOk());
  EXPECT_TRUE(stroke.ShapeSupportsBrushFamily(*family_different_metadata));

  // Family with different input model is not supported.
  absl::StatusOr<BrushFamily> family_different_input_model =
      BrushFamily::Create(BrushTip{.scale = {1, 0.5}}, BrushPaint{},
                          BrushFamily::PassthroughModel{});
  ASSERT_THAT(family_different_input_model, IsOk());
  EXPECT_FALSE(stroke.ShapeSupportsBrushFamily(*family_different_input_model));

  // Family with different number of coats is not supported.
  BrushCoat coat = {.tip = BrushTip{.scale = {1, 0.5}}};
  absl::StatusOr<BrushFamily> multi_coat_family =
      BrushFamily::Create({coat, coat});
  ASSERT_THAT(multi_coat_family, IsOk());
  EXPECT_FALSE(stroke.ShapeSupportsBrushFamily(*multi_coat_family));

  // Family with different tip is not supported.
  absl::StatusOr<BrushFamily> family_different_tip =
      BrushFamily::Create(BrushTip{.scale = {0.5, 1}}, BrushPaint{});
  ASSERT_THAT(family_different_tip, IsOk());
  EXPECT_FALSE(stroke.ShapeSupportsBrushFamily(*family_different_tip));

  // Multi-coat stroke: supported if all coats match, not supported if any
  // differs.
  absl::StatusOr<Brush> multi_coat_brush =
      Brush::Create(*multi_coat_family, Color::Black(), 12, 1);
  ASSERT_THAT(multi_coat_brush, IsOk());
  Stroke multi_coat_stroke(*multi_coat_brush, CreateFilledInputs());
  EXPECT_TRUE(multi_coat_stroke.ShapeSupportsBrushFamily(*multi_coat_family));
  EXPECT_FALSE(multi_coat_stroke.ShapeSupportsBrushFamily(*family));

  absl::StatusOr<BrushFamily> mismatched_second_coat = BrushFamily::Create(
      {coat, BrushCoat{.tip = BrushTip{.scale = {0.5, 1}}}});
  ASSERT_THAT(mismatched_second_coat, IsOk());
  EXPECT_FALSE(
      multi_coat_stroke.ShapeSupportsBrushFamily(*mismatched_second_coat));
}

TEST(StrokeTest, ShapeSupportsBrushFamilyRequiresCompatibleMeshFormat) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kSideDerivative},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kSideLabel},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kForwardDerivative},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kForwardLabel},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kOpacityShift}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  BrushCoat base_coat;
  absl::StatusOr<BrushFamily> base_family = BrushFamily::Create({base_coat});
  ASSERT_THAT(base_family, IsOk());
  absl::StatusOr<Brush> base_brush =
      Brush::Create(*base_family, Color::Black(), 10, 0.1);
  ASSERT_THAT(base_brush, IsOk());

  PartitionedMesh shape = MakeStraightLinePartitionedMesh(18, *format);
  Stroke stroke(*base_brush, CreateFilledInputs(), shape);

  // Supported because shape format contains all attributes required by
  // base_coat.
  EXPECT_TRUE(stroke.ShapeSupportsBrushFamily(*base_family));

  // Stamping texture coat requires kSurfaceUv, which shape format lacks.
  BrushCoat stamping_coat = {
      .paint_preferences = {
          BrushPaint{.texture_layers = {BrushPaint::StampingTexture{
                         .client_texture_id = std::string(kTestTextureId)}}}}};
  absl::StatusOr<BrushFamily> stamping_family =
      BrushFamily::Create({stamping_coat});
  ASSERT_THAT(stamping_family, IsOk());
  EXPECT_FALSE(stroke.ShapeSupportsBrushFamily(*stamping_family));
}

TEST(StrokeTest, GetInputDurationEmptyStroke) {
  Brush brush = CreateBrush();
  Stroke stroke(brush);

  EXPECT_EQ(stroke.GetInputDuration(), Duration32::Zero());
}

TEST(StrokeTest, GetInputDuration) {
  StrokeInputBatch batch = CreateFilledInputs();
  Stroke stroke(CreateBrush(), batch);

  EXPECT_EQ(stroke.GetInputDuration(), Duration32::Seconds(2));
}

TEST(StrokeDeathTest, ConstructFromMismatchedShapeAndBrush) {
  BrushCoat coat = BrushCoat{.tip = BrushTip()};
  absl::StatusOr<BrushFamily> family = BrushFamily::Create({coat, coat});
  ASSERT_THAT(family, IsOk());
  absl::StatusOr<Brush> brush = Brush::Create(*family, Color::White(), 10, 0.1);
  ASSERT_THAT(brush, IsOk());
  StrokeInputBatch inputs = CreateFilledInputs();
  PartitionedMesh shape = CreateFilledShape();

  EXPECT_EQ(brush->CoatCount(), 2);
  EXPECT_EQ(shape.RenderGroupCount(), 1);
  EXPECT_DEATH_IF_SUPPORTED(Stroke(*brush, inputs, shape),
                            "one render group per brush coat");
}

void CanConstructStrokeFromAnyInputBatch(const Brush& brush,
                                         const StrokeInputBatch& batch) {
  Stroke stroke(brush, batch);
  EXPECT_THAT(stroke.GetBrush(), BrushEq(brush));
  EXPECT_THAT(stroke.GetInputs(), StrokeInputBatchEq(batch));
}
// TODO(b/299275580): Add fuzz tests for stroke mesh generation. This currently
// fails, being unable to create a PartitionedMesh in Stroke::RegenerateShape.
FUZZ_TEST(DISABLED_StrokeTest, CanConstructStrokeFromAnyInputBatch)
    .WithDomains(ValidBrush(), ArbitraryStrokeInputBatch());

TEST(StrokeTest, SubtractWithEmptyMaskShapeReturnsStroke) {
  Stroke stroke(CreateBrush(), CreateFilledInputs());
  PartitionedMesh empty_mask_shape;
  AffineTransform identity = AffineTransform::Identity();

  Stroke result = stroke.Subtract(empty_mask_shape, identity, identity);

  EXPECT_THAT(result.GetBrush(), BrushEq(stroke.GetBrush()));
  EXPECT_THAT(result.GetInputs(), StrokeInputBatchEq(stroke.GetInputs()));
}

TEST(StrokeTest, SubtractWithDegenerateTransformReturnsStroke) {
  Stroke stroke(CreateBrush(), CreateFilledInputs());
  PartitionedMesh mask_shape = CreateFilledShape();
  AffineTransform identity = AffineTransform::Identity();
  AffineTransform degenerate = AffineTransform::Scale(1, 0);

  Stroke result = stroke.Subtract(mask_shape, identity, degenerate);

  EXPECT_THAT(result.GetBrush(), BrushEq(stroke.GetBrush()));
  EXPECT_THAT(result.GetInputs(), StrokeInputBatchEq(stroke.GetInputs()));
  EXPECT_THAT(result.GetShape(), PartitionedMeshDeepEq(stroke.GetShape()));
}

TEST(StrokeTest, ParticleBrushWithOneDimensionZero) {
  // Brush which will create a tip geometry with a width that is 0 and is a
  // particle brush, so it will hit the case in
  // ComputeParticleSurfaceUVTransform where we must guard against division by
  // zero.
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{.particle_gap_distance_scale = 0.2f,
               .behaviors = {BrushBehavior{
                   {BrushBehavior::SourceNode(
                        BrushBehavior::Source::
                            kDistanceTraveledInMultiplesOfBrushSize,
                        BrushBehavior::OutOfRange::kMirror, {0, 1}),
                    BrushBehavior::TargetNode(
                        BrushBehavior::Target::kWidthMultiplier, {0, 2})}}}},
      {});
  ASSERT_THAT(family, IsOk());
  absl::StatusOr<Brush> brush = Brush::Create(*family, Color::Black(), 1, 0.1);
  ASSERT_THAT(brush, IsOk());
  Stroke stroke(*brush, CreateFilledInputs());
  // If we did divide by zero, RegenerateShape would produce a PartitionedMesh
  // with no meshes.
  EXPECT_THAT(stroke.GetShape().Meshes(), SizeIs(1));
}

TEST(StrokeTest, Split) {
  Stroke stroke(CreateBrush(), CreateFilledInputs());
  ASSERT_FALSE(stroke.GetShape().Meshes().empty());

  std::vector<Stroke> segments =
      stroke.Split(AffineTransform::Identity(), /*tolerance=*/1.0f);
  EXPECT_THAT(segments, Not(IsEmpty()));
  for (const auto& segment : segments) {
    EXPECT_THAT(segment.GetBrush(), BrushEq(stroke.GetBrush()));
    EXPECT_THAT(segment.GetInputs(), StrokeInputBatchEq(stroke.GetInputs()));
  }
}

StrokeInputBatch CreateTimedInputs() {
  absl::StatusOr<StrokeInputBatch> inputs = StrokeInputBatch::Create({
      {.tool_type = StrokeInput::ToolType::kStylus,
       .position = {0, 0},
       .elapsed_time = Duration32::Seconds(0.0)},
      {.tool_type = StrokeInput::ToolType::kStylus,
       .position = {30, 0},
       .elapsed_time = Duration32::Seconds(0.4)},
      {.tool_type = StrokeInput::ToolType::kStylus,
       .position = {60, 0},
       .elapsed_time = Duration32::Seconds(0.8)},
      {.tool_type = StrokeInput::ToolType::kStylus,
       .position = {90, 0},
       .elapsed_time = Duration32::Seconds(1.2)},
  });
  ABSL_CHECK_OK(inputs);
  return *inputs;
}

Brush CreateBrushWithBehaviors(
    std::vector<BrushBehavior> behaviors,
    BrushFamily::InputModel input_model = BrushFamily::DefaultInputModel()) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{.behaviors = std::move(behaviors)}, {}, input_model);
  ABSL_CHECK_OK(family);
  absl::StatusOr<Brush> brush =
      Brush::Create(*family, Color::Black(), /*size=*/10.0f, /*epsilon=*/0.01f);
  ABSL_CHECK_OK(brush);
  return *brush;
}

Stroke BuildFinishedInProgressStroke(const Brush& brush,
                                     const StrokeInputBatch& inputs) {
  InProgressStroke in_progress;
  in_progress.Start(brush);
  ABSL_CHECK_OK(in_progress.EnqueueInputs(inputs, {}));
  in_progress.FinishInputs();
  ABSL_CHECK_OK(in_progress.UpdateShape(Duration32::Infinite()));
  return in_progress.CopyToStroke();
}

BrushBehavior CreateCombinedTimeToAndSinceStrokeEndBehavior() {
  // Mirrors a wobble-style post-stroke behavior that blends a repeating
  // time-to-stroke-end phase with a clamped time-since-stroke-end decay.
  return BrushBehavior{{
      BrushBehavior::ConstantNode{.value = 0.5f},
      BrushBehavior::SourceNode{
          .source = BrushBehavior::Source::kTimeFromInputToStrokeEndInSeconds,
          .source_out_of_range_behavior = BrushBehavior::OutOfRange::kRepeat,
          .source_value_range = {0.0f, 0.5f},
      },
      BrushBehavior::SourceNode{
          .source = BrushBehavior::Source::kTimeSinceStrokeEndInSeconds,
          .source_out_of_range_behavior = BrushBehavior::OutOfRange::kClamp,
          .source_value_range = {0.0f, 0.9f},
      },
      BrushBehavior::ResponseNode{
          .response_curve = {EasingFunction::Predefined::kEaseOut},
      },
      BrushBehavior::InterpolationNode{
          .interpolation = BrushBehavior::Interpolation::kLerp,
      },
      BrushBehavior::ResponseNode{
          .response_curve = {EasingFunction::Linear{
              .points = {Point{0.25f, 1.0f}, Point{0.5f, 0.0f},
                         Point{0.75f, 1.0f}, Point{1.0f, 0.0f}}}},
      },
      BrushBehavior::ResponseNode{
          .response_curve = {EasingFunction::Predefined::kEaseInOut},
      },
      BrushBehavior::TargetNode{
          .target = BrushBehavior::Target::kSizeMultiplier,
          .target_modifier_range = {0.75f, 1.25f},
      },
  }};
}

TEST(StrokeTest, ConstructMatchesInProgressStrokeForTimeFromInputToStrokeEnd) {
  StrokeInputBatch inputs = CreateTimedInputs();
  Stroke plain_stroke(CreateBrushWithBehaviors({}), inputs);

  for (BrushBehavior::OutOfRange out_of_range :
       {BrushBehavior::OutOfRange::kClamp, BrushBehavior::OutOfRange::kRepeat,
        BrushBehavior::OutOfRange::kMirror}) {
    SCOPED_TRACE(absl::StrCat(out_of_range));
    Brush brush = CreateBrushWithBehaviors({BrushBehavior{{
        BrushBehavior::SourceNode{
            .source = BrushBehavior::Source::kTimeFromInputToStrokeEndInSeconds,
            .source_out_of_range_behavior = out_of_range,
            .source_value_range = {0.0f, 0.5f},
        },
        BrushBehavior::TargetNode{
            .target = BrushBehavior::Target::kSizeMultiplier,
            .target_modifier_range = {0.5f, 2.0f},
        },
    }}});

    Stroke expected = BuildFinishedInProgressStroke(brush, inputs);
    Stroke actual(brush, inputs);

    EXPECT_THAT(actual.GetShape(), PartitionedMeshDeepEq(expected.GetShape()));
    EXPECT_THAT(actual.GetShape(),
                Not(PartitionedMeshDeepEq(plain_stroke.GetShape())));
  }
}

TEST(StrokeTest, ConstructMatchesInProgressStrokeForTimeSinceStrokeEnd) {
  StrokeInputBatch inputs = CreateTimedInputs();
  Brush brush = CreateBrushWithBehaviors({BrushBehavior{{
      BrushBehavior::SourceNode{
          .source = BrushBehavior::Source::kTimeSinceStrokeEndInSeconds,
          .source_out_of_range_behavior = BrushBehavior::OutOfRange::kClamp,
          .source_value_range = {0.0f, 0.5f},
      },
      BrushBehavior::TargetNode{
          .target = BrushBehavior::Target::kSizeMultiplier,
          .target_modifier_range = {1.0f, 0.5f},
      },
  }}});

  InProgressStroke unfinished;
  unfinished.Start(brush);
  ASSERT_THAT(unfinished.EnqueueInputs(inputs, {}), IsOk());
  ASSERT_THAT(unfinished.UpdateShape(inputs.Last().elapsed_time), IsOk());

  Stroke expected = BuildFinishedInProgressStroke(brush, inputs);
  Stroke actual(brush, inputs);

  EXPECT_THAT(actual.GetShape(), PartitionedMeshDeepEq(expected.GetShape()));
  EXPECT_THAT(actual.GetShape(),
              Not(PartitionedMeshDeepEq(unfinished.CopyToStroke().GetShape())));
}

TEST(StrokeTest,
     ConstructMatchesInProgressStrokeForCombinedTimeToAndSinceStrokeEnd) {
  StrokeInputBatch inputs = CreateTimedInputs();
  BrushFamily::InputModel input_model = BrushFamily::SlidingWindowModel{};
  Stroke plain_stroke(CreateBrushWithBehaviors({}, input_model), inputs);
  Brush brush = CreateBrushWithBehaviors(
      {CreateCombinedTimeToAndSinceStrokeEndBehavior()}, input_model);

  Stroke expected_single_batch = BuildFinishedInProgressStroke(brush, inputs);

  InProgressStroke incremental;
  incremental.Start(brush);
  for (int i = 0; i < inputs.Size(); ++i) {
    absl::StatusOr<StrokeInputBatch> single_input =
        StrokeInputBatch::Create({inputs.Get(i)});
    ASSERT_THAT(single_input, IsOk());
    ASSERT_THAT(incremental.EnqueueInputs(*single_input, {}), IsOk());
    if (i + 1 == inputs.Size()) {
      incremental.FinishInputs();
    }
    ASSERT_THAT(incremental.UpdateShape(inputs.Get(i).elapsed_time), IsOk());
  }
  ASSERT_THAT(incremental.UpdateShape(Duration32::Infinite()), IsOk());
  Stroke expected_incremental = incremental.CopyToStroke();

  Stroke actual(brush, inputs);

  EXPECT_THAT(actual.GetShape(),
              PartitionedMeshDeepEq(expected_single_batch.GetShape()));
  EXPECT_THAT(actual.GetShape(),
              PartitionedMeshDeepEq(expected_incremental.GetShape()));
  EXPECT_THAT(actual.GetShape(),
              Not(PartitionedMeshDeepEq(plain_stroke.GetShape())));
}

TEST(StrokeTest, SetBrushAndSetInputsRegenerateFinishedTimeBehaviors) {
  StrokeInputBatch inputs = CreateTimedInputs();
  Brush plain_brush = CreateBrushWithBehaviors({});
  Brush timed_brush = CreateBrushWithBehaviors(
      {CreateCombinedTimeToAndSinceStrokeEndBehavior()});
  Stroke expected = BuildFinishedInProgressStroke(timed_brush, inputs);

  Stroke after_set_brush(plain_brush, inputs);
  after_set_brush.SetBrush(timed_brush);
  EXPECT_THAT(after_set_brush.GetShape(),
              PartitionedMeshDeepEq(expected.GetShape()));

  Stroke after_set_inputs(timed_brush);
  after_set_inputs.SetInputs(inputs);
  EXPECT_THAT(after_set_inputs.GetShape(),
              PartitionedMeshDeepEq(expected.GetShape()));
}

}  // namespace
}  // namespace ink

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

#include "ink/strokes/in_progress_stroke.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/log/absl_check.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_behavior.h"
#include "ink/brush/brush_coat.h"
#include "ink/brush/brush_family.h"
#include "ink/brush/brush_paint.h"
#include "ink/brush/brush_tip.h"
#include "ink/brush/type_matchers.h"
#include "ink/color/color.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/envelope.h"
#include "ink/geometry/internal/algorithms.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/mutable_mesh.h"
#include "ink/geometry/rect.h"
#include "ink/geometry/type_matchers.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/input/type_matchers.h"
#include "ink/strokes/stroke.h"
#include "ink/types/duration.h"

namespace ink {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::StatusIs;
using ::ink::geometry_internal::CalculateEnvelope;
using ::testing::AllOf;
using ::testing::Contains;
using ::testing::ElementsAre;
using ::testing::ElementsAreArray;
using ::testing::Eq;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::Not;
using ::testing::Optional;
using ::testing::Pointee;
using ::testing::Property;

constexpr absl::string_view kTestTextureId = "test-texture";

Brush CreateRectangularTestBrush() {
  auto family = BrushFamily::Create(
      {.scale = {0.5, 0.7}, .corner_rounding = 0, .rotation = kFullTurn / 8},
      {.texture_layers = {BrushPaint::StampingTexture{
           .client_texture_id = std::string(kTestTextureId),
           .blend_mode = BrushPaint::BlendMode::kSrcIn}}},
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

Brush CreateCircularTestBrush() {
  auto family = BrushFamily::Create(
      {.scale = {0.75, 0.75}, .corner_rounding = 1},
      {.texture_layers = {BrushPaint::StampingTexture{
           .client_texture_id = std::string(kTestTextureId),
           .blend_mode = BrushPaint::BlendMode::kSrcAtop}}},
      BrushFamily::DefaultInputModel(),
      {.client_brush_family_id = "//test/brush-family:awesome-circular-brush"});
  ABSL_CHECK_OK(family);
  Color color;
  float brush_size = 5;
  float brush_epsilon = 0.01;
  auto brush = Brush::Create(*family, color, brush_size, brush_epsilon);
  ABSL_CHECK_OK(brush);
  return *brush;
}

std::vector<MeshFormat::AttributeId> GetAttributeIds(const MeshFormat& format) {
  std::vector<MeshFormat::AttributeId> ids;
  ids.reserve(format.Attributes().size());
  for (MeshFormat::Attribute attribute : format.Attributes()) {
    ids.push_back(attribute.id);
  }
  return ids;
}

MATCHER_P3(UpdateShapeFailsAndDoesNotModifyStroke, current_elapsed_time,
           expected_status_code, error_message_matcher, "") {
  const Brush* brush_before_update = arg->GetBrush();
  StrokeInputBatch inputs_before_update = arg->GetInputs();
  uint32_t coat_count_before_update = arg->BrushCoatCount();
  std::vector<MutableMesh> meshes_before_update;
  meshes_before_update.reserve(coat_count_before_update);
  std::vector<Envelope> bounds_before_update;
  bounds_before_update.reserve(coat_count_before_update);
  std::vector<std::vector<std::vector<uint32_t>>> index_outlines_before_update;
  index_outlines_before_update.reserve(coat_count_before_update);
  for (uint32_t i = 0; i < coat_count_before_update; ++i) {
    meshes_before_update.push_back(arg->GetMesh(i).Clone());
    bounds_before_update.push_back(arg->GetMeshBounds(i));
    std::vector<std::vector<uint32_t>> outlines;
    for (absl::Span<const uint32_t> outline : arg->GetCoatOutlines(i)) {
      outlines.push_back(std::vector<uint32_t>(outline.begin(), outline.end()));
    }
    index_outlines_before_update.push_back(std::move(outlines));
  }

  absl::Status status = arg->UpdateShape(current_elapsed_time);

  Envelope updated_region_before_update = arg->GetUpdatedRegion();
  if (!ExplainMatchResult(StatusIs(expected_status_code, error_message_matcher),
                          status, result_listener)) {
    return false;
  }

  if (!ExplainMatchResult(Eq(coat_count_before_update), arg->BrushCoatCount(),
                          result_listener)) {
    return false;
  }
  for (uint32_t i = 0; i < coat_count_before_update; ++i) {
    if (!ExplainMatchResult(
            AllOf(Property(&MutableMesh::RawVertexData,
                           ElementsAreArray(
                               meshes_before_update[i].RawVertexData())),
                  Property(&MutableMesh::RawIndexData,
                           ElementsAreArray(
                               meshes_before_update[i].RawIndexData()))),
            arg->GetMesh(i), result_listener) ||
        !ExplainMatchResult(EnvelopeEq(bounds_before_update[i]),
                            arg->GetMeshBounds(i), result_listener) ||
        !ExplainMatchResult(ElementsAreArray(index_outlines_before_update[i]),
                            arg->GetCoatOutlines(i), result_listener)) {
      return false;
    }
  }

  return ExplainMatchResult(
      AllOf(
          (brush_before_update == nullptr
               ? Property(&InProgressStroke::GetBrush, Eq(nullptr))
               : Property(&InProgressStroke::GetBrush,
                          Pointee(BrushEq(*brush_before_update)))),
          Property(&InProgressStroke::GetInputs,
                   StrokeInputBatchEq(inputs_before_update)),
          Property(
              &InProgressStroke::GetUpdatedRegion,
              (updated_region_before_update.IsEmpty()
                   ? Property(&Envelope::AsRect, Eq(std::nullopt))
                   : Property(&Envelope::AsRect,
                              Optional(RectEq(
                                  *updated_region_before_update.AsRect())))))),
      *arg, result_listener);
}

TEST(InProgressStrokeTest, DefaultConstructed) {
  InProgressStroke stroke;

  EXPECT_EQ(stroke.GetBrush(), nullptr);
  EXPECT_TRUE(stroke.GetInputs().IsEmpty());
  EXPECT_EQ(stroke.BrushCoatCount(), 0u);
  EXPECT_TRUE(stroke.GetUpdatedRegion().IsEmpty());
  EXPECT_TRUE(stroke.InputsAreFinished());
  EXPECT_FALSE(stroke.NeedsUpdate());
  EXPECT_FALSE(stroke.ChangesWithTime());
}

Brush CreateTwoCoatTestBrush() {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      {BrushCoat{.tip = {.scale = {0.5, 0.7}}},
       BrushCoat{.tip = {.scale = {1.0, 1.0}, .corner_rounding = 1}}},
      BrushFamily::DefaultInputModel());
  ABSL_CHECK_OK(family);
  absl::StatusOr<Brush> brush = Brush::Create(*family, Color(), 10, 0.01);
  ABSL_CHECK_OK(brush);
  return *brush;
}

struct MoveTestCase {
  std::string name;
  Brush (*create_brush)();
};

class InProgressStrokeMoveTest : public ::testing::TestWithParam<MoveTestCase> {
};

// Regression test for b/597837814.
TEST_P(InProgressStrokeMoveTest, MoveConstructedAndAssigned) {
  const Brush brush = GetParam().create_brush();
  absl::StatusOr<StrokeInputBatch> batch1 = StrokeInputBatch::Create({
      {.position = {1, 2}, .elapsed_time = Duration32::Millis(10)},
      {.position = {3, 4}, .elapsed_time = Duration32::Millis(20)},
  });
  absl::StatusOr<StrokeInputBatch> predicted1 = StrokeInputBatch::Create({
      {.position = {5, 6}, .elapsed_time = Duration32::Millis(30)},
  });
  absl::StatusOr<StrokeInputBatch> batch2 = StrokeInputBatch::Create({
      {.position = {6, 7}, .elapsed_time = Duration32::Millis(30)},
  });
  absl::StatusOr<StrokeInputBatch> batch3 = StrokeInputBatch::Create({
      {.position = {9, 10}, .elapsed_time = Duration32::Millis(40)},
  });
  absl::StatusOr<StrokeInputBatch> batch4 = StrokeInputBatch::Create({
      {.position = {12, 13}, .elapsed_time = Duration32::Millis(50)},
  });
  ASSERT_THAT(batch1, IsOk());
  ASSERT_THAT(predicted1, IsOk());
  ASSERT_THAT(batch2, IsOk());
  ASSERT_THAT(batch3, IsOk());
  ASSERT_THAT(batch4, IsOk());

  InProgressStroke expected;
  expected.Start(brush);
  ASSERT_THAT(expected.EnqueueInputs(*batch1, *predicted1), IsOk());
  ASSERT_THAT(expected.UpdateShape(Duration32::Millis(20)), IsOk());
  ASSERT_THAT(expected.EnqueueInputs(*batch2, {}), IsOk());
  ASSERT_THAT(expected.UpdateShape(Duration32::Millis(30)), IsOk());
  ASSERT_THAT(expected.EnqueueInputs(*batch3, {}), IsOk());
  ASSERT_THAT(expected.UpdateShape(Duration32::Millis(40)), IsOk());
  ASSERT_THAT(expected.EnqueueInputs(*batch4, {}), IsOk());
  expected.FinishInputs();
  ASSERT_THAT(expected.UpdateShape(Duration32::Millis(50)), IsOk());

  // Move-construct and update after the source goes out of scope.
  std::optional<InProgressStroke> move_constructed;
  {
    InProgressStroke source;
    source.Start(brush);
    ASSERT_THAT(source.EnqueueInputs(*batch1, *predicted1), IsOk());
    ASSERT_THAT(source.UpdateShape(Duration32::Millis(20)), IsOk());
    EXPECT_EQ(source.InputCount(), 3);
    EXPECT_EQ(source.RealInputCount(), 2);
    EXPECT_EQ(source.PredictedInputCount(), 1);
    move_constructed.emplace(std::move(source));
  }
  EXPECT_EQ(move_constructed->InputCount(), 3);
  EXPECT_EQ(move_constructed->RealInputCount(), 2);
  EXPECT_EQ(move_constructed->PredictedInputCount(), 1);
  ASSERT_THAT(move_constructed->EnqueueInputs(*batch2, {}), IsOk());
  ASSERT_THAT(move_constructed->UpdateShape(Duration32::Millis(30)), IsOk());

  // Move-assign onto a default-constructed stroke, then destroy the source.
  InProgressStroke move_assigned_empty;
  move_assigned_empty = std::move(*move_constructed);
  move_constructed.reset();
  ASSERT_THAT(move_assigned_empty.EnqueueInputs(*batch3, {}), IsOk());
  ASSERT_THAT(move_assigned_empty.UpdateShape(Duration32::Millis(40)), IsOk());

  // Move-assign onto an already-started stroke, then destroy the source.
  InProgressStroke move_assigned_started;
  move_assigned_started.Start(brush);
  {
    InProgressStroke temp = std::move(move_assigned_empty);
    move_assigned_started = std::move(temp);
  }
  ASSERT_THAT(move_assigned_started.EnqueueInputs(*batch4, {}), IsOk());
  move_assigned_started.FinishInputs();
  ASSERT_THAT(move_assigned_started.UpdateShape(Duration32::Millis(50)),
              IsOk());

  EXPECT_EQ(move_assigned_started.InputCount(), 5);
  EXPECT_EQ(move_assigned_started.RealInputCount(), 5);
  EXPECT_EQ(move_assigned_started.PredictedInputCount(), 0);
  EXPECT_THAT(move_assigned_started.GetInputs(),
              StrokeInputBatchEq(expected.GetInputs()));
  ASSERT_EQ(move_assigned_started.BrushCoatCount(), expected.BrushCoatCount());
  for (uint32_t i = 0; i < expected.BrushCoatCount(); ++i) {
    EXPECT_THAT(move_assigned_started.GetMesh(i).RawVertexData(),
                ElementsAreArray(expected.GetMesh(i).RawVertexData()));
    EXPECT_THAT(move_assigned_started.GetMesh(i).RawIndexData(),
                ElementsAreArray(expected.GetMesh(i).RawIndexData()));
    EXPECT_THAT(move_assigned_started.GetMeshBounds(i),
                EnvelopeEq(expected.GetMeshBounds(i)));
    EXPECT_THAT(move_assigned_started.GetCoatOutlines(i),
                ElementsAreArray(expected.GetCoatOutlines(i)));
  }
}

INSTANTIATE_TEST_SUITE_P(
    BrushCoats, InProgressStrokeMoveTest,
    ::testing::ValuesIn<MoveTestCase>({
        {"SingleCoat", &CreateRectangularTestBrush},
        {"TwoCoat", &CreateTwoCoatTestBrush},
    }),
    [](const ::testing::TestParamInfo<MoveTestCase>& info) {
      return info.param.name;
    });

TEST(InProgressStrokeTest, StartAfterConstruction) {
  InProgressStroke stroke;
  Brush brush = CreateRectangularTestBrush();
  stroke.Start(brush);

  EXPECT_THAT(stroke.GetBrush(), Pointee(BrushEq(brush)));
  EXPECT_TRUE(stroke.GetInputs().IsEmpty());
  ASSERT_EQ(stroke.BrushCoatCount(), 1u);
  EXPECT_EQ(stroke.GetMesh(0).VertexCount(), 0u);
  EXPECT_EQ(stroke.GetMesh(0).TriangleCount(), 0u);
  EXPECT_TRUE(stroke.GetMeshBounds(0).IsEmpty());
  EXPECT_THAT(stroke.GetCoatOutlines(0), IsEmpty());
  EXPECT_TRUE(stroke.GetUpdatedRegion().IsEmpty());
  EXPECT_FALSE(stroke.InputsAreFinished());
  EXPECT_FALSE(stroke.NeedsUpdate());
  EXPECT_FALSE(stroke.ChangesWithTime());
}

TEST(InProgressStrokeTest, ClearAfterStart) {
  InProgressStroke stroke;
  Brush brush = CreateRectangularTestBrush();
  stroke.Start(brush);
  stroke.Clear();

  EXPECT_EQ(stroke.GetBrush(), nullptr);
  EXPECT_TRUE(stroke.GetInputs().IsEmpty());
  EXPECT_EQ(stroke.BrushCoatCount(), 0u);
  EXPECT_TRUE(stroke.GetUpdatedRegion().IsEmpty());
  EXPECT_TRUE(stroke.InputsAreFinished());
  EXPECT_FALSE(stroke.NeedsUpdate());
  EXPECT_FALSE(stroke.ChangesWithTime());
}

TEST(InProgressStrokeTest, SetNoiseSeedAndBasePaintAnimationPhase) {
  InProgressStroke stroke;
  stroke.Start(CreateRectangularTestBrush(), /*noise_seed=*/12345,
               /*base_animation_phase=*/0.75f);
  EXPECT_EQ(stroke.GetInputs().GetNoiseSeed(), 12345);
  EXPECT_EQ(stroke.GetInputs().GetBasePaintAnimationPhase(), 0.75f);
}

TEST(InProgressStrokeTest,
     NoiseSeedAndBasePaintAnimationPhaseAfterUpdateShape) {
  InProgressStroke stroke;
  stroke.Start(CreateRectangularTestBrush(), /*noise_seed=*/12345,
               /*base_animation_phase=*/0.75f);

  absl::StatusOr<StrokeInputBatch> real_inputs = StrokeInputBatch::Create({
      {.position = {1, 2}, .elapsed_time = Duration32::Seconds(0.0)},
      {.position = {3, 2}, .elapsed_time = Duration32::Seconds(0.1)},
  });
  ASSERT_THAT(real_inputs, IsOk());
  EXPECT_THAT(stroke.EnqueueInputs(*real_inputs, {}), IsOk());
  EXPECT_THAT(stroke.UpdateShape(Duration32::Seconds(0.15)), IsOk());

  EXPECT_EQ(stroke.GetInputs().GetNoiseSeed(), 12345);
  EXPECT_EQ(stroke.GetInputs().GetBasePaintAnimationPhase(), 0.75f);
}

TEST(InProgressStrokeTest, EnqueueInputsWithoutStart) {
  InProgressStroke stroke;
  EXPECT_THAT(
      stroke.EnqueueInputs({}, {}),
      StatusIs(absl::StatusCode::kFailedPrecondition, HasSubstr("Start")));
}

TEST(InProgressStrokeTest, UpdateShapeWithoutStart) {
  InProgressStroke stroke;
  EXPECT_THAT(
      stroke.UpdateShape(Duration32::Zero()),
      StatusIs(absl::StatusCode::kFailedPrecondition, HasSubstr("Start")));
}

TEST(InProgressStrokeTest, EnqueueInputsAfterFinishInputs) {
  InProgressStroke stroke;
  stroke.Start(CreateRectangularTestBrush());
  stroke.FinishInputs();
  EXPECT_TRUE(stroke.InputsAreFinished());
  EXPECT_THAT(stroke.EnqueueInputs({}, {}),
              StatusIs(absl::StatusCode::kFailedPrecondition,
                       HasSubstr("FinishInputs")));
}

TEST(InProgressStrokeTest, EmptyEnqueueInputsDoesNotNeedUpdate) {
  InProgressStroke stroke;
  stroke.Start(CreateRectangularTestBrush());

  EXPECT_THAT(stroke.EnqueueInputs({}, {}), IsOk());

  EXPECT_FALSE(stroke.NeedsUpdate());
  EXPECT_FALSE(stroke.ChangesWithTime());
}

TEST(InProgressStrokeTest, NonEmptyEnqueueInputsNeedsUpdate) {
  InProgressStroke stroke;
  stroke.Start(CreateCircularTestBrush());

  absl::StatusOr<StrokeInputBatch> real_inputs = StrokeInputBatch::Create({
      {.position = {1, 2}, .elapsed_time = Duration32::Seconds(0.0)},
  });
  ASSERT_THAT(real_inputs, IsOk());
  EXPECT_THAT(stroke.EnqueueInputs(*real_inputs, {}), IsOk());

  EXPECT_TRUE(stroke.NeedsUpdate());
  EXPECT_FALSE(stroke.ChangesWithTime());
}

TEST(InProgressStrokeTest, EmptyEnqueueInputsAndUpdateAfterStart) {
  InProgressStroke stroke;
  stroke.Start(CreateRectangularTestBrush());

  EXPECT_THAT(stroke.EnqueueInputs({}, {}), IsOk());
  EXPECT_THAT(stroke.UpdateShape(Duration32::Zero()), IsOk());

  EXPECT_TRUE(stroke.GetInputs().IsEmpty());
  ASSERT_EQ(stroke.BrushCoatCount(), 1u);
  EXPECT_EQ(stroke.GetMesh(0).VertexCount(), 0u);
  EXPECT_EQ(stroke.GetMesh(0).TriangleCount(), 0u);
  EXPECT_TRUE(stroke.GetMeshBounds(0).IsEmpty());
  EXPECT_THAT(stroke.GetCoatOutlines(0), IsEmpty());
  EXPECT_TRUE(stroke.GetUpdatedRegion().IsEmpty());
  EXPECT_FALSE(stroke.NeedsUpdate());
  EXPECT_FALSE(stroke.ChangesWithTime());
}

TEST(InProgressStrokeTest, EnqueueInputsPredictionOnlyAndUpdate) {
  InProgressStroke stroke;
  stroke.Start(CreateRectangularTestBrush());

  absl::StatusOr<StrokeInputBatch> predicted_inputs = StrokeInputBatch::Create({
      {.position = {1, 2}, .elapsed_time = Duration32::Seconds(0.0)},
  });
  ASSERT_THAT(predicted_inputs, IsOk());
  EXPECT_THAT(stroke.EnqueueInputs({}, *predicted_inputs), IsOk());

  EXPECT_TRUE(stroke.NeedsUpdate());
  EXPECT_FALSE(stroke.ChangesWithTime());

  EXPECT_THAT(stroke.UpdateShape(Duration32::Zero()), IsOk());

  EXPECT_FALSE(stroke.GetInputs().IsEmpty());
  ASSERT_EQ(stroke.BrushCoatCount(), 1u);
  EXPECT_GT(stroke.GetMesh(0).VertexCount(), 0u);
  EXPECT_FALSE(stroke.GetUpdatedRegion().IsEmpty());
  EXPECT_FALSE(stroke.NeedsUpdate());
  EXPECT_FALSE(stroke.ChangesWithTime());
}

TEST(InProgressStrokeTest, NonEmptyInputs) {
  InProgressStroke stroke;
  stroke.Start(CreateCircularTestBrush());

  absl::StatusOr<StrokeInputBatch> real_inputs_0 = StrokeInputBatch::Create({
      {.position = {1, 2}, .elapsed_time = Duration32::Seconds(0.0)},
      {.position = {3, 2}, .elapsed_time = Duration32::Seconds(0.1)},
  });
  ASSERT_THAT(real_inputs_0, IsOk());
  absl::StatusOr<StrokeInputBatch> predicted_inputs = StrokeInputBatch::Create(
      {{.position = {3, 4}, .elapsed_time = Duration32::Seconds(0.2)}});
  ASSERT_THAT(predicted_inputs, IsOk());

  EXPECT_THAT(stroke.EnqueueInputs(*real_inputs_0, *predicted_inputs), IsOk());
  EXPECT_THAT(stroke.UpdateShape(Duration32::Seconds(0.15)), IsOk());

  StrokeInputBatch combined_inputs = *real_inputs_0;
  ASSERT_THAT(combined_inputs.Append(*predicted_inputs), IsOk());

  EXPECT_THAT(stroke.GetInputs(), StrokeInputBatchEq(combined_inputs));
  ASSERT_EQ(stroke.BrushCoatCount(), 1u);
  EXPECT_NE(stroke.GetMesh(0).VertexCount(), 0u);
  EXPECT_NE(stroke.GetMesh(0).TriangleCount(), 0u);
  EXPECT_THAT(stroke.GetMeshBounds(0).AsRect(),
              Optional(RectNear(*CalculateEnvelope(stroke.GetMesh(0)).AsRect(),
                                0.0001)));

  EXPECT_THAT(stroke.GetCoatOutlines(0), ElementsAre(Not(IsEmpty())));
  EXPECT_THAT(stroke.GetUpdatedRegion().AsRect(),
              Optional(RectNear(
                  Rect::FromTwoPoints({-0.875, 0.125}, {4.875, 5.875}), 0.01)));

  absl::StatusOr<StrokeInputBatch> real_inputs_1 = StrokeInputBatch::Create(
      {{.position = {3, 0}, .elapsed_time = Duration32::Seconds(0.2)}});
  ASSERT_THAT(real_inputs_1, IsOk());
  predicted_inputs = StrokeInputBatch::Create(
      {{.position = {4, -1}, .elapsed_time = Duration32::Seconds(0.3)}});
  ASSERT_THAT(predicted_inputs, IsOk());

  EXPECT_THAT(stroke.EnqueueInputs(*real_inputs_1, *predicted_inputs), IsOk());
  EXPECT_THAT(stroke.UpdateShape(Duration32::Seconds(0.2)), IsOk());

  combined_inputs = *real_inputs_0;
  ASSERT_THAT(combined_inputs.Append(*real_inputs_1), IsOk());
  ASSERT_THAT(combined_inputs.Append(*predicted_inputs), IsOk());

  EXPECT_THAT(stroke.GetInputs(), StrokeInputBatchEq(combined_inputs));
  EXPECT_NE(stroke.GetMesh(0).VertexCount(), 0u);
  EXPECT_NE(stroke.GetMesh(0).TriangleCount(), 0u);
  EXPECT_THAT(stroke.GetMeshBounds(0).AsRect(),
              Optional(RectNear(*CalculateEnvelope(stroke.GetMesh(0)).AsRect(),
                                0.0001)));

  EXPECT_THAT(stroke.GetCoatOutlines(0), ElementsAre(Not(IsEmpty())));
  EXPECT_THAT(stroke.GetUpdatedRegion().AsRect(),
              Optional(RectNear(
                  Rect::FromTwoPoints({-0.88, -2.88}, {5.88, 5.87}), 0.01)));
}

TEST(InProgressStrokeTest,
     UpdateWithEmptyPredictedAndEmptyRealClearsPredictions) {
  InProgressStroke stroke;
  stroke.Start(CreateCircularTestBrush());

  absl::StatusOr<StrokeInputBatch> real_inputs_0 = StrokeInputBatch::Create({
      {.position = {1, 2}, .elapsed_time = Duration32::Seconds(0.0)},
      {.position = {3, 2}, .elapsed_time = Duration32::Seconds(0.1)},
  });
  ASSERT_THAT(real_inputs_0, IsOk());
  absl::StatusOr<StrokeInputBatch> predicted_inputs = StrokeInputBatch::Create(
      {{.position = {3, 4}, .elapsed_time = Duration32::Seconds(0.2)}});
  ASSERT_THAT(predicted_inputs, IsOk());

  EXPECT_THAT(stroke.EnqueueInputs(*real_inputs_0, *predicted_inputs), IsOk());
  EXPECT_TRUE(stroke.NeedsUpdate());
  EXPECT_THAT(stroke.UpdateShape(Duration32::Seconds(0.15)), IsOk());
  EXPECT_FALSE(stroke.NeedsUpdate());

  StrokeInputBatch combined_inputs = *real_inputs_0;
  ASSERT_THAT(combined_inputs.Append(*predicted_inputs), IsOk());

  EXPECT_THAT(stroke.GetInputs(), StrokeInputBatchEq(combined_inputs));

  EXPECT_THAT(stroke.EnqueueInputs({}, {}), IsOk());
  EXPECT_TRUE(stroke.NeedsUpdate());
  EXPECT_THAT(stroke.UpdateShape(Duration32::Seconds(0.2)), IsOk());

  EXPECT_THAT(stroke.GetInputs(), StrokeInputBatchEq(*real_inputs_0));
  EXPECT_FALSE(stroke.NeedsUpdate());
}

TEST(InProgressStrokeTest, ExtendWithEmptyPredictedButNonEmptyReal) {
  InProgressStroke stroke;
  stroke.Start(CreateCircularTestBrush());

  absl::StatusOr<StrokeInputBatch> real_inputs_0 = StrokeInputBatch::Create({
      {.position = {1, 2}, .elapsed_time = Duration32::Seconds(0.0)},
      {.position = {3, 2}, .elapsed_time = Duration32::Seconds(0.1)},
  });
  ASSERT_THAT(real_inputs_0, IsOk());

  EXPECT_THAT(stroke.EnqueueInputs(*real_inputs_0, {}), IsOk());
  EXPECT_THAT(stroke.UpdateShape(Duration32::Seconds(0.15)), IsOk());

  EXPECT_THAT(stroke.GetInputs(), StrokeInputBatchEq(*real_inputs_0));
  ASSERT_EQ(stroke.BrushCoatCount(), 1u);
  EXPECT_NE(stroke.GetMesh(0).VertexCount(), 0u);
  EXPECT_NE(stroke.GetMesh(0).TriangleCount(), 0u);
  EXPECT_THAT(
      stroke.GetMeshBounds(0),
      EnvelopeNear(CalculateEnvelope(stroke.GetMesh(0)).AsRect().value(),
                   0.0001));

  EXPECT_THAT(stroke.GetCoatOutlines(0), ElementsAre(Not(IsEmpty())));
  EXPECT_THAT(stroke.GetUpdatedRegion().AsRect(),
              Optional(RectNear(
                  Rect::FromTwoPoints({-0.88, 0.13}, {4.87, 3.87}), 0.01)));

  absl::StatusOr<StrokeInputBatch> real_inputs_1 = StrokeInputBatch::Create(
      {{.position = {3, 0}, .elapsed_time = Duration32::Seconds(0.2)}});
  ASSERT_THAT(real_inputs_1, IsOk());

  EXPECT_THAT(stroke.EnqueueInputs(*real_inputs_1, {}), IsOk());
  EXPECT_THAT(stroke.UpdateShape(Duration32::Seconds(0.2)), IsOk());

  StrokeInputBatch combined_inputs = *real_inputs_0;
  ASSERT_THAT(combined_inputs.Append(*real_inputs_1), IsOk());

  EXPECT_THAT(stroke.GetInputs(), StrokeInputBatchEq(combined_inputs));
  EXPECT_NE(stroke.GetMesh(0).VertexCount(), 0u);
  EXPECT_NE(stroke.GetMesh(0).TriangleCount(), 0u);
  EXPECT_THAT(
      stroke.GetMeshBounds(0),
      EnvelopeNear(CalculateEnvelope(stroke.GetMesh(0)).AsRect().value(),
                   0.0001));

  EXPECT_THAT(stroke.GetCoatOutlines(0), ElementsAre(Not(IsEmpty())));
  EXPECT_THAT(
      stroke.GetUpdatedRegion().AsRect(),
      Optional(RectNear(Rect::FromTwoPoints({-0.875, -1.875}, {4.875, 3.875}),
                        0.01)));
}

TEST(InProgressStrokeTest, EnqueueInputsWithDifferentToolTypes) {
  InProgressStroke stroke;
  Brush brush = CreateRectangularTestBrush();
  stroke.Start(brush);

  absl::StatusOr<StrokeInputBatch> mouse_input = StrokeInputBatch::Create(
      {{.tool_type = StrokeInput::ToolType::kMouse, .position = {1, 2}}});
  ASSERT_THAT(mouse_input, IsOk());
  absl::StatusOr<StrokeInputBatch> touch_input = StrokeInputBatch::Create(
      {{.tool_type = StrokeInput::ToolType::kTouch, .position = {3, 4}}});
  ASSERT_THAT(touch_input, IsOk());

  // We can't add real mouse inputs while simultanously predicting touch inputs.
  EXPECT_THAT(
      stroke.EnqueueInputs(*mouse_input, *touch_input),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tool_type")));
  EXPECT_FALSE(stroke.NeedsUpdate());  // no inputs were enqueued
  EXPECT_FALSE(stroke.ChangesWithTime());

  // We *can* predict touch inputs (with no real inputs so far)...
  EXPECT_THAT(stroke.EnqueueInputs({}, *touch_input), IsOk());
  EXPECT_TRUE(stroke.NeedsUpdate());  // inputs were enqueued
  EXPECT_FALSE(stroke.ChangesWithTime());
  EXPECT_THAT(stroke.UpdateShape(Duration32::Zero()), IsOk());
  // ...and then actually end up with real mouse inputs (which replace the
  // predicted touch inputs).
  EXPECT_THAT(stroke.EnqueueInputs(*mouse_input, {}), IsOk());
  EXPECT_TRUE(stroke.NeedsUpdate());  // inputs were enqueued
  EXPECT_FALSE(stroke.ChangesWithTime());
  EXPECT_THAT(stroke.UpdateShape(Duration32::Zero()), IsOk());

  // But now that we have real mouse inputs, we can't predict further touch
  // inputs...
  EXPECT_THAT(
      stroke.EnqueueInputs({}, *touch_input),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tool_type")));
  EXPECT_FALSE(stroke.NeedsUpdate());  // no inputs were enqueued
  EXPECT_FALSE(stroke.ChangesWithTime());
  // ...nor can we add real touch inputs.
  EXPECT_THAT(
      stroke.EnqueueInputs(*touch_input, {}),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("tool_type")));
  EXPECT_FALSE(stroke.NeedsUpdate());  // no inputs were enqueued
  EXPECT_FALSE(stroke.ChangesWithTime());
}

TEST(InProgressStrokeTest, EnqueuingInputsWithOverlappingTimeIntervals) {
  Brush brush = CreateRectangularTestBrush();

  absl::StatusOr<StrokeInputBatch> first_inputs = StrokeInputBatch::Create(
      {{.position = {1, 2}, .elapsed_time = Duration32::Seconds(0)},
       {.position = {1, 2}, .elapsed_time = Duration32::Seconds(1)},
       {.position = {1, 2}, .elapsed_time = Duration32::Seconds(2)}});
  ASSERT_THAT(first_inputs, IsOk());

  absl::StatusOr<StrokeInputBatch> second_inputs = StrokeInputBatch::Create(
      {{.position = {3, 4}, .elapsed_time = Duration32::Seconds(1)},
       {.position = {3, 4}, .elapsed_time = Duration32::Seconds(2)},
       {.position = {3, 4}, .elapsed_time = Duration32::Seconds(3)}});
  ASSERT_THAT(second_inputs, IsOk());

  {
    InProgressStroke stroke;
    stroke.Start(brush);
    // Enqueuing inputs with times that overlap is valid; we drop the new
    // inputs with timestamps earlier than latest previously queued input.
    // Note also that we allow inputs with the same time but different position.
    EXPECT_THAT(stroke.EnqueueInputs(*first_inputs, {}), IsOk());
    EXPECT_THAT(stroke.EnqueueInputs(*second_inputs, {}), IsOk());
    EXPECT_THAT(stroke.UpdateShape(Duration32::Seconds(3)), IsOk());
    EXPECT_THAT(
        stroke.GetInputs(),
        StrokeInputBatchIsArray(
            {{.position = {1, 2}, .elapsed_time = Duration32::Seconds(0)},
             {.position = {1, 2}, .elapsed_time = Duration32::Seconds(1)},
             {.position = {1, 2}, .elapsed_time = Duration32::Seconds(2)},
             {.position = {3, 4}, .elapsed_time = Duration32::Seconds(2)},
             {.position = {3, 4}, .elapsed_time = Duration32::Seconds(3)}}));
  }

  {
    InProgressStroke stroke;
    stroke.Start(brush);
    // Similarly, predictions with overlap is valid; the predictions are
    // overwritten.
    EXPECT_THAT(stroke.EnqueueInputs({}, *first_inputs), IsOk());
    EXPECT_THAT(stroke.EnqueueInputs({}, *second_inputs), IsOk());
    EXPECT_THAT(stroke.UpdateShape(Duration32::Seconds(4)), IsOk());
    EXPECT_THAT(
        stroke.GetInputs(),
        StrokeInputBatchIsArray(
            {{.position = {3, 4}, .elapsed_time = Duration32::Seconds(1)},
             {.position = {3, 4}, .elapsed_time = Duration32::Seconds(2)},
             {.position = {3, 4}, .elapsed_time = Duration32::Seconds(3)}}));
  }

  {
    InProgressStroke stroke;
    stroke.Start(brush);
    // Enqueuing real inputs and subsequently predictions with
    // overlap is valid; we drop the predictions with timestamps earlier than
    // the queued inputs.
    EXPECT_THAT(stroke.EnqueueInputs(*first_inputs, {}), IsOk());
    EXPECT_THAT(stroke.EnqueueInputs({}, *second_inputs), IsOk());
    EXPECT_THAT(stroke.UpdateShape(Duration32::Seconds(4)), IsOk());
    EXPECT_THAT(
        stroke.GetInputs(),
        StrokeInputBatchIsArray(
            {{.position = {1, 2}, .elapsed_time = Duration32::Seconds(0)},
             {.position = {1, 2}, .elapsed_time = Duration32::Seconds(1)},
             {.position = {1, 2}, .elapsed_time = Duration32::Seconds(2)},
             {.position = {3, 4}, .elapsed_time = Duration32::Seconds(2)},
             {.position = {3, 4}, .elapsed_time = Duration32::Seconds(3)}}));
  }

  {
    InProgressStroke stroke;
    stroke.Start(brush);
    // Enqueuing predictions and subsequently queued real inputs with overlap
    // is valid; the predictions are reset.
    EXPECT_THAT(stroke.EnqueueInputs({}, *second_inputs), IsOk());
    EXPECT_THAT(stroke.UpdateShape(Duration32::Seconds(3)), IsOk());
    EXPECT_THAT(stroke.EnqueueInputs(*first_inputs, {}), IsOk());
    EXPECT_THAT(stroke.UpdateShape(Duration32::Seconds(4)), IsOk());
    EXPECT_THAT(
        stroke.GetInputs(),
        StrokeInputBatchIsArray(
            {{.position = {1, 2}, .elapsed_time = Duration32::Seconds(0)},
             {.position = {1, 2}, .elapsed_time = Duration32::Seconds(1)},
             {.position = {1, 2}, .elapsed_time = Duration32::Seconds(2)}}));
  }
}

TEST(InProgressStrokeTest, EnqueueInputsWithDifferentOptionalPropertyFormats) {
  InProgressStroke stroke;
  Brush brush = CreateRectangularTestBrush();
  stroke.Start(brush);

  absl::StatusOr<StrokeInputBatch> pressure_input =
      StrokeInputBatch::Create({{.position = {1, 2}, .pressure = 0.5}});
  ASSERT_THAT(pressure_input, IsOk());
  absl::StatusOr<StrokeInputBatch> no_pressure_input =
      StrokeInputBatch::Create({{.position = {2, 3}}});
  ASSERT_THAT(no_pressure_input, IsOk());

  // We can't add real inputs with pressure data while simultanously predicting
  // inputs without pressure data.
  EXPECT_THAT(
      stroke.EnqueueInputs(*pressure_input, *no_pressure_input),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("pressure")));
  EXPECT_FALSE(stroke.NeedsUpdate());  // no inputs were enqueued
  EXPECT_FALSE(stroke.ChangesWithTime());

  // Add some real inputs with pressure data.
  EXPECT_THAT(stroke.EnqueueInputs(*pressure_input, {}), IsOk());
  EXPECT_TRUE(stroke.NeedsUpdate());  // inputs were enqueued
  EXPECT_FALSE(stroke.ChangesWithTime());
  EXPECT_THAT(stroke.UpdateShape(Duration32::Zero()), IsOk());

  // Now that we have real inputs with pressure data, we can't predict further
  // inputs without pressure data...
  EXPECT_THAT(
      stroke.EnqueueInputs({}, *no_pressure_input),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("pressure")));
  EXPECT_FALSE(stroke.NeedsUpdate());  // no inputs were enqueued
  EXPECT_FALSE(stroke.ChangesWithTime());
  // ...nor can we add further real inputs without pressure data.
  EXPECT_THAT(
      stroke.EnqueueInputs(*no_pressure_input, {}),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("pressure")));
  EXPECT_FALSE(stroke.NeedsUpdate());  // no inputs were enqueued
  EXPECT_FALSE(stroke.ChangesWithTime());
}

TEST(InProgressStrokeTest, UpdateShapeWithNegativeCurrentElapsedTime) {
  InProgressStroke stroke;
  Brush brush = CreateRectangularTestBrush();
  stroke.Start(brush);

  EXPECT_THAT(&stroke,
              UpdateShapeFailsAndDoesNotModifyStroke(
                  -Duration32::Millis(10), absl::StatusCode::kInvalidArgument,
                  HasSubstr("non-negative")));
}

TEST(InProgressStrokeTest, UpdateShapeWithDecreasingCurrentElapsedTime) {
  InProgressStroke stroke;
  Brush brush = CreateRectangularTestBrush();

  stroke.Start(brush);

  ASSERT_THAT(stroke.UpdateShape(Duration32::Millis(25)), IsOk());
  EXPECT_THAT(&stroke,
              UpdateShapeFailsAndDoesNotModifyStroke(
                  Duration32::Millis(24), absl::StatusCode::kInvalidArgument,
                  HasSubstr("non-decreasing")));
}

TEST(InProgressStrokeTest, ResetUpdateRegionAfterStart) {
  InProgressStroke stroke;
  stroke.Start(CreateRectangularTestBrush());
  ASSERT_TRUE(stroke.GetUpdatedRegion().IsEmpty());
  stroke.ResetUpdatedRegion();
  EXPECT_TRUE(stroke.GetUpdatedRegion().IsEmpty());
}

TEST(InProgressStrokeTest, ResetUpdatedRegionAfterExtendingStroke) {
  InProgressStroke stroke;
  stroke.Start(CreateRectangularTestBrush());

  absl::StatusOr<StrokeInputBatch> real_inputs = StrokeInputBatch::Create({
      {.position = {1, 2}, .elapsed_time = Duration32::Seconds(0.0)},
      {.position = {3, 2}, .elapsed_time = Duration32::Seconds(0.1)},
  });
  ASSERT_THAT(real_inputs, IsOk());
  absl::StatusOr<StrokeInputBatch> predicted_inputs = StrokeInputBatch::Create(
      {{.position = {3, 4}, .elapsed_time = Duration32::Seconds(0.2)}});
  ASSERT_THAT(predicted_inputs, IsOk());

  ASSERT_THAT(stroke.EnqueueInputs(*real_inputs, *predicted_inputs), IsOk());
  ASSERT_THAT(stroke.UpdateShape(Duration32::Seconds(0.15)), IsOk());

  ASSERT_FALSE(stroke.GetUpdatedRegion().IsEmpty());
  stroke.ResetUpdatedRegion();
  EXPECT_TRUE(stroke.GetUpdatedRegion().IsEmpty());
}

TEST(InProgressStrokeTest, StartAfterExtendingStroke) {
  Brush starting_brush = CreateRectangularTestBrush();
  Brush replacement_brush = CreateCircularTestBrush();
  ASSERT_THAT(replacement_brush, Not(BrushEq(starting_brush)));

  InProgressStroke stroke;
  stroke.Start(starting_brush);

  absl::StatusOr<StrokeInputBatch> inputs = StrokeInputBatch::Create({
      {.position = {1, 2}},
      {.position = {3, 2}},
      {.position = {3, 4}},
  });
  ASSERT_THAT(inputs, IsOk());
  ASSERT_THAT(stroke.EnqueueInputs(*inputs, {}), IsOk());
  ASSERT_THAT(stroke.UpdateShape(Duration32::Zero()), IsOk());

  ASSERT_THAT(stroke.GetBrush(), Pointee(BrushEq(starting_brush)));
  ASSERT_FALSE(stroke.GetInputs().IsEmpty());
  ASSERT_EQ(stroke.BrushCoatCount(), 1u);
  ASSERT_NE(stroke.GetMesh(0).VertexCount(), 0u);
  ASSERT_NE(stroke.GetMesh(0).TriangleCount(), 0u);
  ASSERT_FALSE(stroke.GetMeshBounds(0).IsEmpty());
  ASSERT_THAT(stroke.GetCoatOutlines(0), ElementsAre(Not(IsEmpty())));
  ASSERT_FALSE(stroke.GetUpdatedRegion().IsEmpty());

  stroke.Start(replacement_brush);

  EXPECT_THAT(stroke.GetBrush(), Pointee(BrushEq(replacement_brush)));
  EXPECT_TRUE(stroke.GetInputs().IsEmpty());
  ASSERT_EQ(stroke.BrushCoatCount(), 1u);
  EXPECT_EQ(stroke.GetMesh(0).VertexCount(), 0u);
  EXPECT_EQ(stroke.GetMesh(0).TriangleCount(), 0u);
  EXPECT_TRUE(stroke.GetMeshBounds(0).IsEmpty());
  EXPECT_THAT(stroke.GetCoatOutlines(0), IsEmpty());
  EXPECT_TRUE(stroke.GetUpdatedRegion().IsEmpty());
}

TEST(InProgressStrokeTest, InputCount) {
  Brush brush = CreateRectangularTestBrush();
  InProgressStroke stroke;
  stroke.Start(brush);
  absl::StatusOr<StrokeInputBatch> inputs = StrokeInputBatch::Create({
      {.position = {1, 2}},
      {.position = {3, 2}},
      {.position = {3, 4}},
  });
  absl::StatusOr<StrokeInputBatch> predicted_inputs = StrokeInputBatch::Create({
      {.position = {3, 5}},
  });
  ASSERT_THAT(inputs, IsOk());
  ASSERT_THAT(predicted_inputs, IsOk());
  ASSERT_THAT(stroke.EnqueueInputs(*inputs, *predicted_inputs), IsOk());
  ASSERT_THAT(stroke.UpdateShape(Duration32::Zero()), IsOk());
  ASSERT_EQ(stroke.InputCount(), 4);
  ASSERT_EQ(stroke.RealInputCount(), 3);
  ASSERT_EQ(stroke.PredictedInputCount(), 1);
}

TEST(InProgressStrokeTest, CopyToStroke) {
  InProgressStroke stroke;
  Brush original_brush = CreateCircularTestBrush();
  stroke.Start(original_brush);

  absl::StatusOr<StrokeInputBatch> real_inputs_0 = StrokeInputBatch::Create({
      {.position = {1, 2}, .elapsed_time = Duration32::Seconds(0.0)},
      {.position = {3, 2}, .elapsed_time = Duration32::Seconds(0.1)},
  });
  ASSERT_THAT(real_inputs_0, IsOk());
  absl::StatusOr<StrokeInputBatch> predicted_inputs = StrokeInputBatch::Create(
      {{.position = {3, 4}, .elapsed_time = Duration32::Seconds(0.2)}});
  ASSERT_THAT(predicted_inputs, IsOk());

  ASSERT_THAT(stroke.EnqueueInputs(*real_inputs_0, *predicted_inputs), IsOk());
  ASSERT_THAT(stroke.UpdateShape(Duration32::Seconds(0.15)), IsOk());

  StrokeInputBatch all_original_inputs = *real_inputs_0;

  absl::StatusOr<StrokeInputBatch> real_inputs_1 = StrokeInputBatch::Create(
      {{.position = {3, 0}, .elapsed_time = Duration32::Seconds(0.2)}});
  ASSERT_THAT(real_inputs_1, IsOk());

  ASSERT_THAT(stroke.EnqueueInputs(*real_inputs_1, {}), IsOk());
  ASSERT_THAT(stroke.UpdateShape(Duration32::Seconds(0.2)), IsOk());
  ASSERT_THAT(all_original_inputs.Append(*real_inputs_1), IsOk());

  Stroke finished_stroke = stroke.CopyToStroke();

  EXPECT_THAT(finished_stroke.GetBrush(), BrushEq(original_brush));
  EXPECT_THAT(finished_stroke.GetInputs(),
              StrokeInputBatchEq(all_original_inputs));
  EXPECT_EQ(finished_stroke.GetShape().Meshes().size(), 1u);
  EXPECT_THAT(finished_stroke.GetShape().Bounds(),
              EnvelopeNear(
                  Rect::FromTwoPoints({-0.875, -1.875}, {4.875, 3.875}), 0.01));

  Stroke another_finished_stroke = stroke.CopyToStroke();

  // Another `Stroke` generated with the same inputs should return an
  // equivalent `PartitionedMesh`, but not one that shares the same `Mesh`
  // instances.
  EXPECT_THAT(another_finished_stroke.GetShape(),
              PartitionedMeshDeepEq(finished_stroke.GetShape()));
  EXPECT_THAT(another_finished_stroke.GetShape(),
              Not(PartitionedMeshShallowEq(finished_stroke.GetShape())));

  // Changing the brush and inputs of the `InProgressStroke` should not affect
  // the results of `CopyToStroke`.
  stroke.Start(CreateRectangularTestBrush());
  ASSERT_THAT(stroke.EnqueueInputs(*real_inputs_1, {}), IsOk());
  ASSERT_THAT(stroke.UpdateShape(Duration32::Seconds(0.1)), IsOk());

  EXPECT_THAT(finished_stroke.GetBrush(), BrushEq(original_brush));
  EXPECT_THAT(finished_stroke.GetInputs(),
              StrokeInputBatchEq(all_original_inputs));
  EXPECT_EQ(finished_stroke.GetShape().Meshes().size(), 1u);
  EXPECT_THAT(finished_stroke.GetShape().Bounds(),
              EnvelopeNear(
                  Rect::FromTwoPoints({-0.875, -1.875}, {4.875, 3.875}), 0.01));
}

TEST(InProgressStrokeTest, CopyToStrokeOmitUnneededAttributes) {
  InProgressStroke stroke;
  Brush original_brush = CreateCircularTestBrush();
  stroke.Start(original_brush);
  absl::StatusOr<StrokeInputBatch> real_inputs = StrokeInputBatch::Create({
      {.position = {1, 2}, .elapsed_time = Duration32::Seconds(0.0)},
      {.position = {3, 2}, .elapsed_time = Duration32::Seconds(0.1)},
  });
  ASSERT_THAT(real_inputs, IsOk());
  ASSERT_THAT(stroke.EnqueueInputs(*real_inputs, {}), IsOk());
  ASSERT_THAT(stroke.UpdateShape(Duration32::Seconds(0.15)), IsOk());

  // The full mesh should include a color shift attribute, but since this brush
  // doesn't need that, it should be omitted from the finished stroke if we use
  // `RetainAttributes::kUsedByThisBrush`.
  ASSERT_EQ(stroke.BrushCoatCount(), 1u);
  EXPECT_THAT(GetAttributeIds(stroke.GetMeshFormat(0)),
              Contains(MeshFormat::AttributeId::kColorShiftHcl));
  Stroke finished_stroke =
      stroke.CopyToStroke(InProgressStroke::RetainAttributes::kUsedByThisBrush);
  ASSERT_EQ(finished_stroke.GetShape().RenderGroupCount(), 1u);
  EXPECT_THAT(GetAttributeIds(finished_stroke.GetShape().RenderGroupFormat(0)),
              Not(Contains(MeshFormat::AttributeId::kColorShiftHcl)));

  // The position data should be unaffected by the omission of other attributes.
  EXPECT_THAT(
      finished_stroke.GetShape().Bounds(),
      EnvelopeNear(Rect::FromTwoPoints({-0.875, 0.125}, {4.868, 3.875}), 0.01));
}

Brush CreateTestBrushWithBehavior(BrushBehavior behavior,
                                  float brush_size = 8.0f) {
  absl::StatusOr<BrushFamily> family =
      BrushFamily::Create(BrushTip{.behaviors = {std::move(behavior)}}, {});
  ABSL_CHECK_OK(family);
  absl::StatusOr<Brush> brush =
      Brush::Create(*family, Color::Black(), brush_size, /*epsilon=*/0.01f);
  ABSL_CHECK_OK(brush);
  return *brush;
}

TEST(InProgressStrokeTest, FinishInputsNeedsUpdateLifecycle) {
  InProgressStroke stroke;
  stroke.FinishInputs();
  EXPECT_FALSE(stroke.NeedsUpdate());

  stroke.Start(CreateCircularTestBrush());
  EXPECT_FALSE(stroke.NeedsUpdate());
  stroke.Clear();
  stroke.FinishInputs();
  EXPECT_FALSE(stroke.NeedsUpdate());

  // Finishing an empty started stroke marks an update as needed until
  // `UpdateShape` succeeds.
  stroke.Start(CreateCircularTestBrush());
  ASSERT_THAT(stroke.UpdateShape(Duration32::Seconds(0.1)), IsOk());
  ASSERT_FALSE(stroke.NeedsUpdate());
  ASSERT_FALSE(stroke.ChangesWithTime());

  stroke.FinishInputs();
  EXPECT_TRUE(stroke.NeedsUpdate());
  EXPECT_FALSE(stroke.ChangesWithTime());

  // A failing `UpdateShape` leaves the finish pending.
  EXPECT_THAT(stroke.UpdateShape(Duration32::Seconds(0.05)),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_TRUE(stroke.NeedsUpdate());

  ASSERT_THAT(stroke.UpdateShape(Duration32::Seconds(0.1)), IsOk());
  EXPECT_FALSE(stroke.NeedsUpdate());

  // Calling `FinishInputs` again is idempotent and does not request another
  // update.
  stroke.FinishInputs();
  EXPECT_FALSE(stroke.NeedsUpdate());
}

TEST(InProgressStrokeTest,
     FinishInputsAfterUpdateClearsPreviouslyProcessedPredictedInputs) {
  Brush brush = CreateCircularTestBrush();
  absl::StatusOr<StrokeInputBatch> real_inputs = StrokeInputBatch::Create({
      {.position = {0, 0}, .elapsed_time = Duration32::Seconds(0.0)},
      {.position = {10, 0}, .elapsed_time = Duration32::Seconds(0.1)},
  });
  ASSERT_THAT(real_inputs, IsOk());
  absl::StatusOr<StrokeInputBatch> predicted_inputs = StrokeInputBatch::Create({
      {.position = {30, 0}, .elapsed_time = Duration32::Seconds(0.2)},
  });
  ASSERT_THAT(predicted_inputs, IsOk());

  InProgressStroke stroke;
  stroke.Start(brush);
  ASSERT_THAT(stroke.EnqueueInputs(*real_inputs, *predicted_inputs), IsOk());
  ASSERT_THAT(stroke.UpdateShape(Duration32::Seconds(0.1)), IsOk());
  ASSERT_EQ(stroke.PredictedInputCount(), 1);
  ASSERT_FALSE(stroke.NeedsUpdate());
  ASSERT_TRUE(stroke.GetMeshBounds(0).AsRect().has_value());
  ASSERT_GT(stroke.GetMeshBounds(0).AsRect()->XMax(), 25.0f);

  stroke.FinishInputs();
  EXPECT_TRUE(stroke.NeedsUpdate());
  ASSERT_THAT(stroke.UpdateShape(Duration32::Seconds(0.1)), IsOk());
  EXPECT_FALSE(stroke.NeedsUpdate());
  EXPECT_EQ(stroke.RealInputCount(), 2);
  EXPECT_EQ(stroke.PredictedInputCount(), 0);
  EXPECT_EQ(stroke.InputCount(), 2);
  ASSERT_TRUE(stroke.GetMeshBounds(0).AsRect().has_value());
  EXPECT_LT(stroke.GetMeshBounds(0).AsRect()->XMax(), 15.0f);

  // Should match explicitly clearing the prediction with an empty enqueue
  // before finishing.
  InProgressStroke cleared_with_empty_enqueue;
  cleared_with_empty_enqueue.Start(brush);
  ASSERT_THAT(
      cleared_with_empty_enqueue.EnqueueInputs(*real_inputs, *predicted_inputs),
      IsOk());
  ASSERT_THAT(cleared_with_empty_enqueue.UpdateShape(Duration32::Seconds(0.1)),
              IsOk());
  ASSERT_THAT(cleared_with_empty_enqueue.EnqueueInputs({}, {}), IsOk());
  cleared_with_empty_enqueue.FinishInputs();
  ASSERT_THAT(cleared_with_empty_enqueue.UpdateShape(Duration32::Seconds(0.1)),
              IsOk());
  EXPECT_THAT(stroke.CopyToStroke().GetShape(),
              PartitionedMeshDeepEq(
                  cleared_with_empty_enqueue.CopyToStroke().GetShape()));
}

TEST(InProgressStrokeTest,
     FinishInputsAfterUpdateAppliesTimeFromInputToStrokeEndBehavior) {
  Brush brush = CreateTestBrushWithBehavior(BrushBehavior{{
      BrushBehavior::SourceNode{
          .source = BrushBehavior::Source::kTimeFromInputToStrokeEndInSeconds,
          .source_out_of_range_behavior = BrushBehavior::OutOfRange::kRepeat,
          .source_value_range = {0.0f, 0.5f},
      },
      BrushBehavior::TargetNode{
          .target = BrushBehavior::Target::kSizeMultiplier,
          .target_modifier_range = {0.5f, 1.5f},
      },
  }});
  absl::StatusOr<StrokeInputBatch> inputs = StrokeInputBatch::Create({
      {.position = {0, 0}, .elapsed_time = Duration32::Seconds(0.0)},
      {.position = {30, 0}, .elapsed_time = Duration32::Seconds(0.4)},
      {.position = {60, 0}, .elapsed_time = Duration32::Seconds(0.8)},
  });
  ASSERT_THAT(inputs, IsOk());

  InProgressStroke stroke;
  stroke.Start(brush);
  ASSERT_THAT(stroke.EnqueueInputs(*inputs, {}), IsOk());
  ASSERT_THAT(stroke.UpdateShape(Duration32::Seconds(1.1)), IsOk());
  ASSERT_FALSE(stroke.ChangesWithTime());
  Stroke unfinished_copy = stroke.CopyToStroke();

  stroke.FinishInputs();
  EXPECT_TRUE(stroke.NeedsUpdate());
  ASSERT_THAT(stroke.UpdateShape(Duration32::Seconds(1.1)), IsOk());
  EXPECT_FALSE(stroke.NeedsUpdate());

  InProgressStroke expected;
  expected.Start(brush);
  ASSERT_THAT(expected.EnqueueInputs(*inputs, {}), IsOk());
  expected.FinishInputs();
  ASSERT_THAT(expected.UpdateShape(Duration32::Seconds(1.1)), IsOk());

  EXPECT_THAT(stroke.CopyToStroke().GetShape(),
              PartitionedMeshDeepEq(expected.CopyToStroke().GetShape()));
  EXPECT_THAT(stroke.CopyToStroke().GetShape(),
              Not(PartitionedMeshDeepEq(unfinished_copy.GetShape())));
}

TEST(InProgressStrokeTest,
     FinishInputsAfterPausePastTimeSinceStrokeEndUpdatesEntireStroke) {
  Brush brush = CreateTestBrushWithBehavior(BrushBehavior{{
      BrushBehavior::SourceNode{
          .source = BrushBehavior::Source::kTimeSinceStrokeEndInSeconds,
          .source_out_of_range_behavior = BrushBehavior::OutOfRange::kClamp,
          .source_value_range = {0.0f, 0.5f},
      },
      BrushBehavior::TargetNode{
          .target = BrushBehavior::Target::kSizeMultiplier,
          .target_modifier_range = {1.0f, 0.5f},
      },
  }});
  absl::StatusOr<StrokeInputBatch> inputs = StrokeInputBatch::Create({
      {.position = {0, 0}, .elapsed_time = Duration32::Seconds(0.0)},
      {.position = {20, 0}, .elapsed_time = Duration32::Seconds(1.0)},
      {.position = {20, 20}, .elapsed_time = Duration32::Seconds(2.0)},
  });
  ASSERT_THAT(inputs, IsOk());

  InProgressStroke expected;
  expected.Start(brush);
  ASSERT_THAT(expected.EnqueueInputs(*inputs, {}), IsOk());
  expected.FinishInputs();
  ASSERT_THAT(expected.UpdateShape(Duration32::Seconds(2.6)), IsOk());
  Stroke expected_stroke = expected.CopyToStroke();

  // Case 1: `UpdateShape` already advanced past the behavior upper bound
  // before `FinishInputs` was called, so `ChangesWithTime()` is false.
  InProgressStroke paused_before_finish;
  paused_before_finish.Start(brush);
  ASSERT_THAT(paused_before_finish.EnqueueInputs(*inputs, {}), IsOk());
  ASSERT_THAT(paused_before_finish.UpdateShape(Duration32::Seconds(2.0)),
              IsOk());
  ASSERT_THAT(paused_before_finish.UpdateShape(Duration32::Seconds(2.6)),
              IsOk());
  ASSERT_FALSE(paused_before_finish.ChangesWithTime());
  Stroke unfinished_stroke = paused_before_finish.CopyToStroke();

  paused_before_finish.FinishInputs();
  EXPECT_TRUE(paused_before_finish.NeedsUpdate());
  ASSERT_THAT(paused_before_finish.UpdateShape(Duration32::Seconds(2.6)),
              IsOk());
  EXPECT_FALSE(paused_before_finish.NeedsUpdate());
  EXPECT_THAT(paused_before_finish.CopyToStroke().GetShape(),
              PartitionedMeshDeepEq(expected_stroke.GetShape()));
  EXPECT_THAT(paused_before_finish.CopyToStroke().GetShape(),
              Not(PartitionedMeshDeepEq(unfinished_stroke.GetShape())));

  // Case 2: `FinishInputs` is called after `UpdateShape` at the last input,
  // then `UpdateShape` jumps directly to infinity (e.g. forced completion).
  InProgressStroke jumped_to_infinite;
  jumped_to_infinite.Start(brush);
  ASSERT_THAT(jumped_to_infinite.EnqueueInputs(*inputs, {}), IsOk());
  ASSERT_THAT(jumped_to_infinite.UpdateShape(Duration32::Seconds(2.0)), IsOk());
  jumped_to_infinite.FinishInputs();
  ASSERT_THAT(jumped_to_infinite.UpdateShape(Duration32::Infinite()), IsOk());
  EXPECT_FALSE(jumped_to_infinite.NeedsUpdate());
  EXPECT_THAT(jumped_to_infinite.CopyToStroke().GetShape(),
              PartitionedMeshDeepEq(expected_stroke.GetShape()));
}

}  // namespace
}  // namespace ink

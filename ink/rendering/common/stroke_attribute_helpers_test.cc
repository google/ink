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

#include "ink/rendering/common/stroke_attribute_helpers.h"

#include <optional>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "ink/geometry/mesh_format.h"
#include "ink/strokes/internal/stroke_vertex.h"

namespace ink::rendering {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::StatusIs;
using ::ink::strokes_internal::StrokeVertex;
using ::testing::Eq;
using ::testing::HasSubstr;

TEST(StrokeAttributeHelpersTest, ValidatedFullStrokeFormatPopulatesAllFields) {
  MeshFormat format = StrokeVertex::FullMeshFormat();
  absl::StatusOr<StrokeAttributeTypesAndOffsets> offsets =
      GetValidatedStrokeAttributeTypesAndOffsets(
          format, StrokeVertex::FindAttributeIndices(format));
  ASSERT_THAT(offsets, IsOk());
  EXPECT_EQ(offsets->position_and_opacity_shift.type, AttributeType::kUByte4);
  EXPECT_GE(offsets->position_and_opacity_shift.offset, 0);
  ASSERT_TRUE(offsets->hcl_shift.has_value());
  ASSERT_TRUE(offsets->side_derivative_and_label.has_value());
  EXPECT_GE(offsets->side_derivative_and_label->offset, 0);
  ASSERT_TRUE(offsets->forward_derivative_and_label.has_value());
  EXPECT_GE(offsets->forward_derivative_and_label->offset, 0);
  ASSERT_TRUE(offsets->surface_uv_and_paint_animation_offset.has_value());
}

TEST(StrokeAttributeHelpersTest, ValidatedFormatAllowsOmittingDerivativePairs) {
  absl::StatusOr<MeshFormat> no_derivatives =
      StrokeVertex::FullMeshFormat().WithoutAttributes({
          MeshFormat::AttributeId::kSideDerivative,
          MeshFormat::AttributeId::kSideLabel,
          MeshFormat::AttributeId::kForwardDerivative,
          MeshFormat::AttributeId::kForwardLabel,
      });
  ASSERT_THAT(no_derivatives, IsOk());

  absl::StatusOr<StrokeAttributeTypesAndOffsets> offsets =
      GetValidatedStrokeAttributeTypesAndOffsets(
          *no_derivatives, StrokeVertex::FindAttributeIndices(*no_derivatives));
  ASSERT_THAT(offsets, IsOk());
  EXPECT_GE(offsets->position_and_opacity_shift.offset, 0);
  EXPECT_THAT(offsets->side_derivative_and_label, Eq(std::nullopt));
  EXPECT_THAT(offsets->forward_derivative_and_label, Eq(std::nullopt));

  absl::StatusOr<MeshFormat> no_side_pair =
      StrokeVertex::FullMeshFormat().WithoutAttributes({
          MeshFormat::AttributeId::kSideDerivative,
          MeshFormat::AttributeId::kSideLabel,
      });
  ASSERT_THAT(no_side_pair, IsOk());
  absl::StatusOr<StrokeAttributeTypesAndOffsets> side_omitted_offsets =
      GetValidatedStrokeAttributeTypesAndOffsets(
          *no_side_pair, StrokeVertex::FindAttributeIndices(*no_side_pair));
  ASSERT_THAT(side_omitted_offsets, IsOk());
  EXPECT_THAT(side_omitted_offsets->side_derivative_and_label,
              Eq(std::nullopt));
  EXPECT_TRUE(side_omitted_offsets->forward_derivative_and_label.has_value());

  absl::StatusOr<MeshFormat> no_forward_pair =
      StrokeVertex::FullMeshFormat().WithoutAttributes({
          MeshFormat::AttributeId::kForwardDerivative,
          MeshFormat::AttributeId::kForwardLabel,
      });
  ASSERT_THAT(no_forward_pair, IsOk());
  absl::StatusOr<StrokeAttributeTypesAndOffsets> forward_omitted_offsets =
      GetValidatedStrokeAttributeTypesAndOffsets(
          *no_forward_pair,
          StrokeVertex::FindAttributeIndices(*no_forward_pair));
  ASSERT_THAT(forward_omitted_offsets, IsOk());
  EXPECT_TRUE(forward_omitted_offsets->side_derivative_and_label.has_value());
  EXPECT_THAT(forward_omitted_offsets->forward_derivative_and_label,
              Eq(std::nullopt));
}

TEST(StrokeAttributeHelpersTest,
     ValidatedFormatRejectsPartialDerivativePairsAndMissingOpacityShift) {
  for (MeshFormat::AttributeId single_attr : {
           MeshFormat::AttributeId::kSideDerivative,
           MeshFormat::AttributeId::kSideLabel,
           MeshFormat::AttributeId::kForwardDerivative,
           MeshFormat::AttributeId::kForwardLabel,
       }) {
    absl::StatusOr<MeshFormat> partial_format =
        StrokeVertex::FullMeshFormat().WithoutAttributes({single_attr});
    ASSERT_THAT(partial_format, IsOk());
    EXPECT_THAT(GetValidatedStrokeAttributeTypesAndOffsets(
                    *partial_format,
                    StrokeVertex::FindAttributeIndices(*partial_format)),
                StatusIs(absl::StatusCode::kInvalidArgument,
                         HasSubstr("both be present or both be absent")));
  }

  absl::StatusOr<MeshFormat> missing_opacity =
      StrokeVertex::FullMeshFormat().WithoutAttributes(
          {MeshFormat::AttributeId::kOpacityShift});
  ASSERT_THAT(missing_opacity, IsOk());
  EXPECT_THAT(GetValidatedStrokeAttributeTypesAndOffsets(
                  *missing_opacity,
                  StrokeVertex::FindAttributeIndices(*missing_opacity)),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("`kOpacityShift` is required")));
}

TEST(StrokeAttributeHelpersTest,
     InProgressStrokeFormatPopulatesAllFloat3Fields) {
  MeshFormat format = StrokeVertex::FullMeshFormat();
  StrokeAttributeTypesAndOffsets offsets =
      GetInProgressStrokeAttributeTypesAndOffsets(
          format, StrokeVertex::kFullFormatAttributeIndices);
  EXPECT_EQ(offsets.position_and_opacity_shift.type, AttributeType::kFloat3);
  ASSERT_TRUE(offsets.hcl_shift.has_value());
  EXPECT_EQ(offsets.hcl_shift->type, AttributeType::kFloat3);
  ASSERT_TRUE(offsets.side_derivative_and_label.has_value());
  EXPECT_EQ(offsets.side_derivative_and_label->type, AttributeType::kFloat3);
  ASSERT_TRUE(offsets.forward_derivative_and_label.has_value());
  EXPECT_EQ(offsets.forward_derivative_and_label->type, AttributeType::kFloat3);
  ASSERT_TRUE(offsets.surface_uv_and_paint_animation_offset.has_value());
  EXPECT_EQ(offsets.surface_uv_and_paint_animation_offset->type,
            AttributeType::kFloat3);
}

}  // namespace
}  // namespace ink::rendering

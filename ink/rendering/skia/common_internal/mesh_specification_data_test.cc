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

#include "ink/rendering/skia/common_internal/mesh_specification_data.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/log/absl_check.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "absl/types/span.h"
#include "ink/brush/brush.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/type_matchers.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/internal/stroke_vertex.h"
#include "ink/strokes/stroke.h"
#include "ink/types/duration.h"

namespace ink::skia_common_internal {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::absl_testing::StatusIs;
using ::ink::strokes_internal::StrokeVertex;
using ::testing::Contains;
using ::testing::ElementsAre;
using ::testing::Field;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::Not;

bool IsValidAttributeType(MeshSpecificationData::AttributeType type) {
  switch (type) {
    case MeshSpecificationData::AttributeType::kFloat2:
    case MeshSpecificationData::AttributeType::kFloat3:
    case MeshSpecificationData::AttributeType::kUByte4:
      return true;
  }
  return false;
}

bool IsValidVaryingType(MeshSpecificationData::VaryingType type) {
  switch (type) {
    case MeshSpecificationData::VaryingType::kFloat2:
    case MeshSpecificationData::VaryingType::kFloat4:
      return true;
  }
  return false;
}

bool IsValidUniformType(MeshSpecificationData::UniformType type) {
  switch (type) {
    case MeshSpecificationData::UniformType::kFloat:
    case MeshSpecificationData::UniformType::kFloat4:
    case MeshSpecificationData::UniformType::kInt:
    case MeshSpecificationData::UniformType::kInt4:
      return true;
  }
  return false;
}

bool IsValidUniformId(MeshSpecificationData::UniformId id) {
  switch (id) {
    case MeshSpecificationData::UniformId::kObjectToCanvasLinearComponent:
    case MeshSpecificationData::UniformId::kBrushColorOklab:
    case MeshSpecificationData::UniformId::kPositionUnpackingTransform:
    case MeshSpecificationData::UniformId::kSideDerivativeUnpackingTransform:
    case MeshSpecificationData::UniformId::kForwardDerivativeUnpackingTransform:
    case MeshSpecificationData::UniformId::kTextureMapping:
    case MeshSpecificationData::UniformId::kTextureAnimationProgress:
    case MeshSpecificationData::UniformId::kNumTextureAnimationFrames:
    case MeshSpecificationData::UniformId::kNumTextureAnimationRows:
    case MeshSpecificationData::UniformId::kNumTextureAnimationColumns:
    case MeshSpecificationData::UniformId::kAnimationRepeatMode:
    case MeshSpecificationData::UniformId::kNumTextureLayers:
    case MeshSpecificationData::UniformId::kTextureMappings:
    case MeshSpecificationData::UniformId::kTextureBlendModes:
      return true;
  }
  return false;
}

bool IsUnpackingTransformUniformId(MeshSpecificationData::UniformId id) {
  switch (id) {
    case MeshSpecificationData::UniformId::kObjectToCanvasLinearComponent:
    case MeshSpecificationData::UniformId::kBrushColorOklab:
    case MeshSpecificationData::UniformId::kTextureMapping:
    case MeshSpecificationData::UniformId::kTextureAnimationProgress:
    case MeshSpecificationData::UniformId::kNumTextureAnimationFrames:
    case MeshSpecificationData::UniformId::kNumTextureAnimationRows:
    case MeshSpecificationData::UniformId::kNumTextureAnimationColumns:
    case MeshSpecificationData::UniformId::kAnimationRepeatMode:
    case MeshSpecificationData::UniformId::kNumTextureLayers:
    case MeshSpecificationData::UniformId::kTextureMappings:
    case MeshSpecificationData::UniformId::kTextureBlendModes:
      break;
    case MeshSpecificationData::UniformId::kPositionUnpackingTransform:
    case MeshSpecificationData::UniformId::kSideDerivativeUnpackingTransform:
    case MeshSpecificationData::UniformId::kForwardDerivativeUnpackingTransform:
      return true;
  }
  return false;
}

MATCHER_P2(ShaderAttributeIs, type, name, "") {
  return arg.type == type && std::string(arg.name.ascii_c_str()) == name;
}

// Checks that the `MeshSpecificationData` has valid attributes, varyings, and
// uniforms.
MATCHER_P(SpecificationDataHasValidShaderVariableValues, mesh_format, "") {
  // Attributes
  for (int i = 0; i < arg.attributes.Size(); ++i) {
    if (arg.attributes[i].name.empty()) {
      *result_listener << absl::StrFormat("attribute i = %d has an empty name",
                                          i);
      return false;
    }

    if (!IsValidAttributeType(arg.attributes[i].type)) {
      *result_listener << absl::StrFormat(
          "attribute i = %d, name = '%s' has type with non-enumerator value %d",
          i, arg.attributes[i].name.ascii_c_str(),
          static_cast<int>(arg.attributes[i].type));
      return false;
    }

    if (arg.attributes[i].offset < 0) {
      *result_listener << absl::StrFormat(
          "attribute i = %d has a negative offset %d", i,
          arg.attributes[i].offset);
      return false;
    }
  }

  // Varyings
  for (int i = 0; i < arg.varyings.Size(); ++i) {
    if (arg.varyings[i].name.empty()) {
      *result_listener << absl::StrFormat("varying i = %d has an empty name",
                                          i);
      return false;
    }

    if (!IsValidVaryingType(arg.varyings[i].type)) {
      *result_listener << absl::StrFormat(
          "varying i = %d, name = '%s' has type with non-enumerator value %d",
          i, arg.varyings[i].name.ascii_c_str(),
          static_cast<int>(arg.varyings[i].type));
      return false;
    }
  }

  // Uniforms
  for (int i = 0; i < arg.uniforms.Size(); ++i) {
    if (!IsValidUniformId(arg.uniforms[i].id)) {
      *result_listener << absl::StrFormat(
          "uniform i = %d has id with non-enumerator value %d", i,
          static_cast<int>(arg.uniforms[i].id));
      return false;
    }

    if (!IsValidUniformType(arg.uniforms[i].type)) {
      *result_listener << absl::StrFormat(
          "uniform i = %d has type with non-enumerator value %d", i,
          static_cast<int>(arg.uniforms[i].type));
      return false;
    }

    bool is_unpacking_transform =
        IsUnpackingTransformUniformId(arg.uniforms[i].id);
    if (is_unpacking_transform &&
        !arg.uniforms[i].unpacking_attribute_index.has_value()) {
      *result_listener << absl::StrFormat(
          "uniform i = %d, with id value %d is an unpacking transform, but has "
          "no `unpacking_attribute_index`.",
          i, static_cast<int>(arg.uniforms[i].id));
      return false;
    }

    if (!is_unpacking_transform &&
        arg.uniforms[i].unpacking_attribute_index.has_value()) {
      *result_listener << absl::StrFormat(
          "uniform i = %d, with id value %d is *not* an unpacking transform, "
          "but `unpacking_attribute_index` has value %d",
          i, static_cast<int>(arg.uniforms[i].id),
          *arg.uniforms[i].unpacking_attribute_index);
      return false;
    }

    if (arg.uniforms[i].unpacking_attribute_index.has_value() &&
        (*arg.uniforms[i].unpacking_attribute_index < 0 ||
         static_cast<size_t>(*arg.uniforms[i].unpacking_attribute_index) >=
             mesh_format.Attributes().size())) {
      *result_listener << absl::StrFormat(
          "uniform i = %d has an out of bounds `unpacking_attribute_index` = "
          "%d, the `MeshFormat` has %d attributes",
          i, *arg.uniforms[i].unpacking_attribute_index,
          mesh_format.Attributes().size());
      return false;
    }
  }
  return true;
}

TEST(MeshSpecificationDataTest, GetUniformName) {
  EXPECT_THAT(
      MeshSpecificationData::GetUniformName(
          MeshSpecificationData::UniformId::kObjectToCanvasLinearComponent),
      Not(IsEmpty()));
  EXPECT_THAT(MeshSpecificationData::GetUniformName(
                  MeshSpecificationData::UniformId::kBrushColorOklab),
              Not(IsEmpty()));
  EXPECT_THAT(
      MeshSpecificationData::GetUniformName(
          MeshSpecificationData::UniformId::kPositionUnpackingTransform),
      Not(IsEmpty()));
  EXPECT_THAT(
      MeshSpecificationData::GetUniformName(
          MeshSpecificationData::UniformId::kSideDerivativeUnpackingTransform),
      Not(IsEmpty()));
  EXPECT_THAT(MeshSpecificationData::GetUniformName(
                  MeshSpecificationData::UniformId::
                      kForwardDerivativeUnpackingTransform),
              Not(IsEmpty()));
  EXPECT_THAT(MeshSpecificationData::GetUniformName(
                  MeshSpecificationData::UniformId::kTextureMapping),
              Not(IsEmpty()));
  EXPECT_THAT(MeshSpecificationData::GetUniformName(
                  MeshSpecificationData::UniformId::kTextureAnimationProgress),
              Not(IsEmpty()));
  EXPECT_THAT(MeshSpecificationData::GetUniformName(
                  MeshSpecificationData::UniformId::kNumTextureAnimationFrames),
              Not(IsEmpty()));
  EXPECT_THAT(MeshSpecificationData::GetUniformName(
                  MeshSpecificationData::UniformId::kNumTextureAnimationRows),
              Not(IsEmpty()));
  EXPECT_THAT(
      MeshSpecificationData::GetUniformName(
          MeshSpecificationData::UniformId::kNumTextureAnimationColumns),
      Not(IsEmpty()));
  EXPECT_THAT(MeshSpecificationData::GetUniformName(
                  MeshSpecificationData::UniformId::kAnimationRepeatMode),
              Not(IsEmpty()));
  EXPECT_THAT(MeshSpecificationData::GetUniformName(
                  MeshSpecificationData::UniformId::kNumTextureLayers),
              Not(IsEmpty()));
  EXPECT_THAT(MeshSpecificationData::GetUniformName(
                  MeshSpecificationData::UniformId::kTextureMappings),
              Not(IsEmpty()));
  EXPECT_THAT(MeshSpecificationData::GetUniformName(
                  MeshSpecificationData::UniformId::kTextureBlendModes),
              Not(IsEmpty()));
  EXPECT_THAT(MeshSpecificationData::GetUniformName(
                  static_cast<MeshSpecificationData::UniformId>(99)),
              IsEmpty());
}

TEST(MeshSpecificationDataTest, GetChildShaderName) {
  EXPECT_EQ(MeshSpecificationData::GetChildShaderName(0),
            AsciiLiteral("uTexture0"));
  EXPECT_EQ(MeshSpecificationData::GetChildShaderName(1),
            AsciiLiteral("uTexture1"));
  EXPECT_EQ(MeshSpecificationData::GetChildShaderName(2),
            AsciiLiteral("uTexture2"));
  EXPECT_EQ(MeshSpecificationData::GetChildShaderName(3),
            AsciiLiteral("uTexture3"));
  EXPECT_THAT(MeshSpecificationData::GetChildShaderName(-1), IsEmpty());
  EXPECT_THAT(MeshSpecificationData::GetChildShaderName(
                  MeshSpecificationData::kMaxChildShaders),
              IsEmpty());
}

TEST(MeshSpecificationDataTest, CreateForInProgressStroke) {
  auto data = MeshSpecificationData::CreateForInProgressStroke();

  EXPECT_GE(data.attributes.Size(), 0);
  EXPECT_EQ(data.vertex_stride,
            StrokeVertex::FullMeshFormat().UnpackedVertexStride());
  EXPECT_GE(data.varyings.Size(), 0);
  EXPECT_GE(data.uniforms.Size(), 0);
  EXPECT_THAT(data.child_shader_names.Values(), IsEmpty());
  EXPECT_THAT(data.vertex_shader_source.ascii_c_str(), Not(IsEmpty()));
  EXPECT_THAT(data.fragment_shader_source.ascii_c_str(), Not(IsEmpty()));
  EXPECT_THAT(data, SpecificationDataHasValidShaderVariableValues(
                        StrokeVertex::FullMeshFormat()));
}

TEST(MeshSpecificationDataTest, CreateFromFullMeshFormatIsOk) {
  EXPECT_THAT(MeshSpecificationData::CreateForInProgressStroke(
                  StrokeVertex::FullMeshFormat()),
              IsOk());
}

TEST(MeshSpecificationDataTest, CreateFromUnpackedStrokeFormat) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {
          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
           MeshFormat::AttributeId::kPosition},
          {MeshFormat::AttributeType::kFloat1Unpacked,
           MeshFormat::AttributeId::kOpacityShift},
          {MeshFormat::AttributeType::kFloat3Unpacked,
           MeshFormat::AttributeId::kColorShiftHcl},
          {MeshFormat::AttributeType::kFloat2Unpacked,
           MeshFormat::AttributeId::kSideDerivative},
          {MeshFormat::AttributeType::kFloat1Unpacked,
           MeshFormat::AttributeId::kSideLabel},
          {MeshFormat::AttributeType::kFloat2Unpacked,
           MeshFormat::AttributeId::kForwardDerivative},
          {MeshFormat::AttributeType::kFloat1Unpacked,
           MeshFormat::AttributeId::kForwardLabel},
          {MeshFormat::AttributeType::kFloat2Unpacked,
           MeshFormat::AttributeId::kSurfaceUv},
          {MeshFormat::AttributeType::kFloat1Unpacked,
           MeshFormat::AttributeId::kPaintAnimationOffset},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  absl::StatusOr<MeshSpecificationData> data =
      MeshSpecificationData::CreateForStroke(*format);
  ASSERT_THAT(data, IsOk());
  EXPECT_THAT(
      data->attributes.Values(),
      ElementsAre(
          ShaderAttributeIs(MeshSpecificationData::AttributeType::kFloat2,
                            "positionAndOpacityShift"),
          ShaderAttributeIs(MeshSpecificationData::AttributeType::kFloat3,
                            "sideDerivativeAndLabel"),
          ShaderAttributeIs(MeshSpecificationData::AttributeType::kFloat3,
                            "forwardDerivativeAndLabel"),
          ShaderAttributeIs(MeshSpecificationData::AttributeType::kFloat3,
                            "hclShift"),
          ShaderAttributeIs(MeshSpecificationData::AttributeType::kFloat3,
                            "surfaceUvAndPaintAnimationOffset")));
}

TEST(MeshSpecificationDataTest,
     CreateFromStrokeFormatWithNoPaintAnimationOffset) {
  // Create a format that uses X12_Y20 for surface UV and has no mesh attribute
  // for paint animation offset (i.e. a format for a winding-textured, extruded
  // (non-particle) stroke).
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {
          {MeshFormat::AttributeType::kFloat2PackedInThreeUnsignedBytes_XY12,
           MeshFormat::AttributeId::kPosition},
          {MeshFormat::AttributeType::kFloat1PackedInOneUnsignedByte,
           MeshFormat::AttributeId::kOpacityShift},
          {MeshFormat::AttributeType::kFloat2PackedInThreeUnsignedBytes_XY12,
           MeshFormat::AttributeId::kSideDerivative},
          {MeshFormat::AttributeType::kFloat1PackedInOneUnsignedByte,
           MeshFormat::AttributeId::kSideLabel},
          {MeshFormat::AttributeType::kFloat2PackedInThreeUnsignedBytes_XY12,
           MeshFormat::AttributeId::kForwardDerivative},
          {MeshFormat::AttributeType::kFloat1PackedInOneUnsignedByte,
           MeshFormat::AttributeId::kForwardLabel},
          {MeshFormat::AttributeType::kFloat2PackedInFourUnsignedBytes_X12_Y20,
           MeshFormat::AttributeId::kSurfaceUv},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  // The above mesh format should be valid for creating a
  // `MeshSpecificationData`.
  absl::StatusOr<MeshSpecificationData> data =
      MeshSpecificationData::CreateForStroke(*format);
  ASSERT_THAT(data, IsOk());
  EXPECT_THAT(
      data->attributes.Values(),
      ElementsAre(
          ShaderAttributeIs(MeshSpecificationData::AttributeType::kUByte4,
                            "positionAndOpacityShift"),
          ShaderAttributeIs(MeshSpecificationData::AttributeType::kUByte4,
                            "sideDerivativeAndLabel"),
          ShaderAttributeIs(MeshSpecificationData::AttributeType::kUByte4,
                            "forwardDerivativeAndLabel"),
          // Note that the shader attribute will still be called
          // "surfaceUvAndPaintAnimationOffset", even though all four bytes are
          // used for the surface UV, and zero bytes are used for the animation
          // offset.
          ShaderAttributeIs(MeshSpecificationData::AttributeType::kUByte4,
                            "surfaceUvAndPaintAnimationOffset")));
}

TEST(MeshSpecificationDataTest,
     CreateFromNonInProgressStrokeFormatReturnsError) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {
          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
           MeshFormat::AttributeId::kPosition},
          {MeshFormat::AttributeType::kFloat3Unpacked,
           MeshFormat::AttributeId::kCustom0},
          {MeshFormat::AttributeType::kFloat3Unpacked,
           MeshFormat::AttributeId::kColorShiftHcl},
          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
           MeshFormat::AttributeId::kSideDerivative},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format,
              IsOkAndHolds(Not(MeshFormatEq(StrokeVertex::FullMeshFormat()))));

  EXPECT_THAT(MeshSpecificationData::CreateForInProgressStroke(*format),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("not from an `InProgressStroke`")));
}

TEST(MeshSpecificationDataTest, CreateForStrokeWithGeneratedShape) {
  absl::StatusOr<StrokeInputBatch> input = StrokeInputBatch::Create(
      {{.position = {0, 0}, .elapsed_time = Duration32::Zero()}});
  ASSERT_THAT(input, IsOk());

  Stroke stroke(Brush(), *input);
  ASSERT_THAT(stroke.GetShape().Meshes(), Not(IsEmpty()));

  ASSERT_EQ(stroke.GetShape().RenderGroupCount(), 1u);
  const MeshFormat& format = stroke.GetShape().RenderGroupFormat(0);

  absl::StatusOr<MeshSpecificationData> data =
      MeshSpecificationData::CreateForStroke(format);
  ASSERT_THAT(data, IsOk());

  EXPECT_GE(data->attributes.Size(), 0);
  EXPECT_EQ(data->vertex_stride, format.PackedVertexStride());
  EXPECT_GE(data->varyings.Size(), 0);
  EXPECT_GE(data->uniforms.Size(), 0);
  EXPECT_THAT(data->child_shader_names.Values(), IsEmpty());
  EXPECT_THAT(data->vertex_shader_source.ascii_c_str(), Not(IsEmpty()));
  EXPECT_THAT(data->fragment_shader_source.ascii_c_str(), Not(IsEmpty()));
  EXPECT_THAT(*data, SpecificationDataHasValidShaderVariableValues(
                         StrokeVertex::FullMeshFormat()));
}

// Returns a format identical to `starting_format` except that an attribute with
// `attribute_id_to_skip` will be removed.
MeshFormat MakeFormatWithSkippedAttribute(
    const MeshFormat& starting_format,
    MeshFormat::AttributeId attribute_id_to_skip) {
  std::vector<std::pair<MeshFormat::AttributeType, MeshFormat::AttributeId>>
      new_types_and_ids;
  for (const MeshFormat::Attribute& attribute : starting_format.Attributes()) {
    if (attribute.id == attribute_id_to_skip) continue;
    new_types_and_ids.push_back({attribute.type, attribute.id});
  }

  auto new_format =
      MeshFormat::Create(new_types_and_ids, starting_format.GetIndexFormat());
  ABSL_CHECK_OK(new_format);
  return *new_format;
}

TEST(MeshSpecificationDataTest, CreateForStrokeWithoutHclColorShiftIsOk) {
  MeshFormat format_without_hcl = MakeFormatWithSkippedAttribute(
      StrokeVertex::FullMeshFormat(), MeshFormat::AttributeId::kColorShiftHcl);
  absl::StatusOr<MeshSpecificationData> data =
      MeshSpecificationData::CreateForStroke(format_without_hcl);
  ASSERT_THAT(data, IsOk());
  EXPECT_THAT(data->vertex_shader_source.ascii_c_str(),
              HasSubstr("convertOklabToLinearSrgb(uBrushColorOklab)"));
  EXPECT_THAT(data->fragment_shader_source.ascii_c_str(),
              Not(HasSubstr("convertOklabToLinearSrgb(varyings.color)")));
}

TEST(MeshSpecificationDataTest, CreateForStrokeWithoutSurfaceUvIsOk) {
  MeshFormat format_without_uv = MakeFormatWithSkippedAttribute(
      StrokeVertex::FullMeshFormat(), MeshFormat::AttributeId::kSurfaceUv);
  EXPECT_THAT(MeshSpecificationData::CreateForStroke(format_without_uv),
              IsOk());
}

TEST(MeshSpecificationDataTest,
     CreateForStrokeWithoutRequiredAttributesReturnsError) {
  EXPECT_THAT(
      MeshSpecificationData::CreateForStroke(MakeFormatWithSkippedAttribute(
          StrokeVertex::FullMeshFormat(),
          MeshFormat::AttributeId::kOpacityShift)),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("are required")));

  EXPECT_THAT(
      MeshSpecificationData::CreateForStroke(MakeFormatWithSkippedAttribute(
          StrokeVertex::FullMeshFormat(),
          MeshFormat::AttributeId::kSideDerivative)),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("are required")));

  EXPECT_THAT(
      MeshSpecificationData::CreateForStroke(MakeFormatWithSkippedAttribute(
          StrokeVertex::FullMeshFormat(), MeshFormat::AttributeId::kSideLabel)),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("are required")));

  EXPECT_THAT(
      MeshSpecificationData::CreateForStroke(MakeFormatWithSkippedAttribute(
          StrokeVertex::FullMeshFormat(),
          MeshFormat::AttributeId::kForwardDerivative)),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("are required")));

  EXPECT_THAT(
      MeshSpecificationData::CreateForStroke(MakeFormatWithSkippedAttribute(
          StrokeVertex::FullMeshFormat(),
          MeshFormat::AttributeId::kForwardLabel)),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("are required")));
}

std::vector<std::pair<MeshFormat::AttributeType, MeshFormat::AttributeId>>
GetFormatTypesAndIds(const MeshFormat& format) {
  std::vector<std::pair<MeshFormat::AttributeType, MeshFormat::AttributeId>>
      types_and_ids;
  for (const MeshFormat::Attribute& attribute : format.Attributes()) {
    types_and_ids.push_back({attribute.type, attribute.id});
  }
  return types_and_ids;
}

TEST(MeshSpecificationDataTest,
     CreateForStrokeWithUnsupportedAttributeOrderReturnsError) {
  // Modify the `InProgressStroke` format by performing a single swap of
  // attributes. Because HCL shift is the only format attribute that is not
  // required to be paired, any single swap will cause an unsupported order.

  auto types_and_ids = GetFormatTypesAndIds(StrokeVertex::FullMeshFormat());
  for (int i = 0; i + 1 < types_and_ids.size(); ++i) {
    for (int j = i + 1; j < types_and_ids.size(); ++j) {
      SCOPED_TRACE(absl::StrCat("Swapping attributes i = ", i, " and j = ", j));

      auto types_and_ids_with_swap = types_and_ids;
      std::swap(types_and_ids_with_swap[i], types_and_ids_with_swap[j]);
      absl::StatusOr<MeshFormat> reordered_format = MeshFormat::Create(
          types_and_ids_with_swap,
          MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
      ASSERT_THAT(reordered_format, IsOk());

      EXPECT_THAT(MeshSpecificationData::CreateForStroke(*reordered_format),
                  StatusIs(absl::StatusCode::kInvalidArgument,
                           HasSubstr("must be immediately after")));
    }
  }
}

MeshFormat MakeFormatWithModifiedType(
    const std::vector<std::pair<MeshFormat::AttributeType,
                                MeshFormat::AttributeId>>& types_and_ids,
    int attribute_index, MeshFormat::AttributeType replacement_type) {
  auto modified_types_and_ids = types_and_ids;
  modified_types_and_ids[attribute_index].first = replacement_type;
  auto format =
      MeshFormat::Create(modified_types_and_ids,
                         MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ABSL_CHECK_OK(format);
  return *format;
}

TEST(MeshSpecificationDataTest,
     CreateForStrokeWithUnsupportedAttributeTypesReturnsError) {
  auto types_and_ids = GetFormatTypesAndIds(StrokeVertex::FullMeshFormat());

  EXPECT_THAT(
      MeshSpecificationData::CreateForStroke(MakeFormatWithModifiedType(
          types_and_ids, StrokeVertex::kFullFormatAttributeIndices.position,
          MeshFormat::AttributeType::kFloat2Unpacked)),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("Unsupported type")));

  EXPECT_THAT(MeshSpecificationData::CreateForStroke(MakeFormatWithModifiedType(
                  types_and_ids,
                  StrokeVertex::kFullFormatAttributeIndices.opacity_shift,
                  MeshFormat::AttributeType::kFloat2Unpacked)),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("Unsupported type")));

  EXPECT_THAT(
      MeshSpecificationData::CreateForStroke(MakeFormatWithModifiedType(
          types_and_ids, StrokeVertex::kFullFormatAttributeIndices.hcl_shift,
          MeshFormat::AttributeType::kFloat3PackedInOneFloat)),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("Unsupported type")));

  EXPECT_THAT(MeshSpecificationData::CreateForStroke(MakeFormatWithModifiedType(
                  types_and_ids,
                  StrokeVertex::kFullFormatAttributeIndices.side_derivative,
                  MeshFormat::AttributeType::kFloat3PackedInOneFloat)),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("Unsupported type")));

  EXPECT_THAT(
      MeshSpecificationData::CreateForStroke(MakeFormatWithModifiedType(
          types_and_ids, StrokeVertex::kFullFormatAttributeIndices.side_label,
          MeshFormat::AttributeType::kFloat2PackedInOneFloat)),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("Unsupported type")));

  EXPECT_THAT(MeshSpecificationData::CreateForStroke(MakeFormatWithModifiedType(
                  types_and_ids,
                  StrokeVertex::kFullFormatAttributeIndices.forward_derivative,
                  MeshFormat::AttributeType::kFloat3PackedInOneFloat)),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("Unsupported type")));

  EXPECT_THAT(MeshSpecificationData::CreateForStroke(MakeFormatWithModifiedType(
                  types_and_ids,
                  StrokeVertex::kFullFormatAttributeIndices.forward_label,
                  MeshFormat::AttributeType::kFloat2PackedInOneFloat)),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("Unsupported type")));

  EXPECT_THAT(
      MeshSpecificationData::CreateForStroke(MakeFormatWithModifiedType(
          types_and_ids, StrokeVertex::kFullFormatAttributeIndices.surface_uv,
          MeshFormat::AttributeType::kFloat3PackedInOneFloat)),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("Unsupported type")));
}

TEST(MeshSpecificationDataTest, CreateForInProgressStrokeWithChildShaders) {
  MeshSpecificationData data =
      MeshSpecificationData::CreateForInProgressStrokeWithChildShaders();

  EXPECT_EQ(data.vertex_stride,
            StrokeVertex::FullMeshFormat().UnpackedVertexStride());
  EXPECT_THAT(data, SpecificationDataHasValidShaderVariableValues(
                        StrokeVertex::FullMeshFormat()));
  EXPECT_THAT(
      data.child_shader_names.Values(),
      ElementsAre(AsciiLiteral("uTexture0"), AsciiLiteral("uTexture1"),
                  AsciiLiteral("uTexture2"), AsciiLiteral("uTexture3")));
  EXPECT_THAT(
      data.uniforms.Values(),
      Not(Contains(Field(&MeshSpecificationData::Uniform::id,
                         MeshSpecificationData::UniformId::kTextureMapping))));
  EXPECT_THAT(
      data.uniforms.Values(),
      Contains(Field(&MeshSpecificationData::Uniform::id,
                     MeshSpecificationData::UniformId::kNumTextureLayers)));
  EXPECT_THAT(
      data.uniforms.Values(),
      Contains(Field(&MeshSpecificationData::Uniform::id,
                     MeshSpecificationData::UniformId::kTextureMappings)));
  EXPECT_THAT(
      data.uniforms.Values(),
      Contains(Field(&MeshSpecificationData::Uniform::id,
                     MeshSpecificationData::UniformId::kTextureBlendModes)));
  EXPECT_THAT(data.vertex_shader_source.ascii_c_str(),
              Not(HasSubstr("uTextureMapping")));
  EXPECT_THAT(
      data.vertex_shader_source.ascii_c_str(),
      HasSubstr("varyings.textureCoords = calculateStampingTextureUv("));
  EXPECT_THAT(data.fragment_shader_source.ascii_c_str(),
              HasSubstr("uniform shader uTexture0;"));
  EXPECT_THAT(data.fragment_shader_source.ascii_c_str(),
              HasSubstr("uniform shader uTexture3;"));
  EXPECT_THAT(data.fragment_shader_source.ascii_c_str(),
              HasSubstr("uniform int uNumTextureLayers;"));
  EXPECT_THAT(data.fragment_shader_source.ascii_c_str(),
              HasSubstr("uniform int4 uTextureMappings;"));
  EXPECT_THAT(data.fragment_shader_source.ascii_c_str(),
              HasSubstr("uniform int4 uTextureBlendModes;"));
  EXPECT_THAT(data.fragment_shader_source.ascii_c_str(),
              HasSubstr("convertOklabToLinearSrgb(varyings.color)"));
}

TEST(MeshSpecificationDataTest,
     CreateForInProgressStrokeWithChildShadersFromMeshFormat) {
  absl::StatusOr<MeshSpecificationData> data =
      MeshSpecificationData::CreateForInProgressStrokeWithChildShaders(
          StrokeVertex::FullMeshFormat());
  ASSERT_THAT(data, IsOk());
  EXPECT_EQ(data->child_shader_names.Size(),
            MeshSpecificationData::kMaxChildShaders);

  MeshFormat non_in_progress_format = MakeFormatWithSkippedAttribute(
      StrokeVertex::FullMeshFormat(), MeshFormat::AttributeId::kColorShiftHcl);
  EXPECT_THAT(MeshSpecificationData::CreateForInProgressStrokeWithChildShaders(
                  non_in_progress_format),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("not from an `InProgressStroke`")));
}

TEST(MeshSpecificationDataTest, CreateForStrokeWithChildShaders) {
  const MeshFormat full_format = StrokeVertex::FullMeshFormat();
  absl::StatusOr<MeshSpecificationData> data =
      MeshSpecificationData::CreateForStrokeWithChildShaders(full_format);
  ASSERT_THAT(data, IsOk());
  EXPECT_EQ(data->vertex_stride, full_format.PackedVertexStride());
  EXPECT_THAT(*data,
              SpecificationDataHasValidShaderVariableValues(full_format));
  EXPECT_THAT(
      data->child_shader_names.Values(),
      ElementsAre(AsciiLiteral("uTexture0"), AsciiLiteral("uTexture1"),
                  AsciiLiteral("uTexture2"), AsciiLiteral("uTexture3")));
  EXPECT_THAT(
      data->uniforms.Values(),
      Not(Contains(Field(&MeshSpecificationData::Uniform::id,
                         MeshSpecificationData::UniformId::kTextureMapping))));
  EXPECT_THAT(
      data->uniforms.Values(),
      Contains(Field(&MeshSpecificationData::Uniform::id,
                     MeshSpecificationData::UniformId::kNumTextureLayers)));
  EXPECT_THAT(
      data->uniforms.Values(),
      Contains(Field(&MeshSpecificationData::Uniform::id,
                     MeshSpecificationData::UniformId::kTextureMappings)));
  EXPECT_THAT(
      data->uniforms.Values(),
      Contains(Field(&MeshSpecificationData::Uniform::id,
                     MeshSpecificationData::UniformId::kTextureBlendModes)));
  EXPECT_THAT(data->vertex_shader_source.ascii_c_str(),
              Not(HasSubstr("uTextureMapping")));
  EXPECT_THAT(
      data->vertex_shader_source.ascii_c_str(),
      HasSubstr("varyings.textureCoords = calculateStampingTextureUv("));
  EXPECT_THAT(data->fragment_shader_source.ascii_c_str(),
              HasSubstr("convertOklabToLinearSrgb(varyings.color)"));
}

TEST(MeshSpecificationDataTest,
     CreateForStrokeWithChildShadersWithoutHclColorShiftIsOk) {
  MeshFormat format_without_hcl = MakeFormatWithSkippedAttribute(
      StrokeVertex::FullMeshFormat(), MeshFormat::AttributeId::kColorShiftHcl);
  absl::StatusOr<MeshSpecificationData> data =
      MeshSpecificationData::CreateForStrokeWithChildShaders(
          format_without_hcl);
  ASSERT_THAT(data, IsOk());
  EXPECT_THAT(data->vertex_shader_source.ascii_c_str(),
              HasSubstr("convertOklabToLinearSrgb(uBrushColorOklab)"));
  EXPECT_THAT(data->fragment_shader_source.ascii_c_str(),
              Not(HasSubstr("convertOklabToLinearSrgb(varyings.color)")));
  EXPECT_THAT(data->fragment_shader_source.ascii_c_str(),
              HasSubstr("uniform shader uTexture0;"));
}

TEST(MeshSpecificationDataTest,
     CreateForStrokeWithChildShadersWithoutSurfaceUvIsOk) {
  MeshFormat format_without_uv = MakeFormatWithSkippedAttribute(
      StrokeVertex::FullMeshFormat(), MeshFormat::AttributeId::kSurfaceUv);
  absl::StatusOr<MeshSpecificationData> data =
      MeshSpecificationData::CreateForStrokeWithChildShaders(format_without_uv);
  ASSERT_THAT(data, IsOk());
  EXPECT_THAT(
      data->vertex_shader_source.ascii_c_str(),
      Not(HasSubstr("varyings.textureCoords = calculateStampingTextureUv(")));
  EXPECT_THAT(data->vertex_shader_source.ascii_c_str(),
              HasSubstr("varyings.textureCoords = varyings.position;"));
}

TEST(MeshSpecificationDataTest,
     CreateForStrokeWithChildShadersWithoutRequiredAttributeReturnsError) {
  EXPECT_THAT(
      MeshSpecificationData::CreateForStrokeWithChildShaders(
          MakeFormatWithSkippedAttribute(
              StrokeVertex::FullMeshFormat(),
              MeshFormat::AttributeId::kOpacityShift)),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("are required")));
}

}  // namespace
}  // namespace ink::skia_common_internal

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

#include "ink/rendering/skia/native/internal/create_mesh_specification.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/log/absl_check.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "ink/geometry/mesh_format.h"
#include "ink/rendering/skia/common_internal/mesh_specification_data.h"
#include "ink/strokes/internal/stroke_vertex.h"
#include "include/core/SkColor.h"
#include "include/core/SkData.h"
#include "include/core/SkMesh.h"
#include "include/core/SkRect.h"
#include "include/core/SkRefCnt.h"
#include "include/core/SkShader.h"
#include "include/core/SkSpan.h"
#include "include/effects/SkRuntimeEffect.h"

namespace ink::skia_native_internal {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::absl_testing::StatusIs;
using ::ink::skia_common_internal::MeshSpecificationData;
using ::ink::strokes_internal::StrokeVertex;
using ::testing::HasSubstr;
using ::testing::NotNull;
using ::testing::Pointer;

TEST(CreateMeshSpecificationTest, MakeForInProgressStroke) {
  EXPECT_THAT(CreateMeshSpecification(
                  MeshSpecificationData::CreateForInProgressStroke()),
              IsOkAndHolds(Pointer(NotNull())));
}

TEST(CreateMeshSpecificationTest, MakeForStrokeWithFullMeshFormat) {
  absl::StatusOr<MeshSpecificationData> data =
      MeshSpecificationData::CreateForStroke(StrokeVertex::FullMeshFormat());
  ASSERT_THAT(data, IsOk());
  EXPECT_THAT(CreateMeshSpecification(*data), IsOkAndHolds(Pointer(NotNull())));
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

TEST(CreateMeshSpecificationTest, MakeForStrokeWithoutHclColorShift) {
  absl::StatusOr<MeshSpecificationData> data =
      MeshSpecificationData::CreateForStroke(MakeFormatWithSkippedAttribute(
          StrokeVertex::FullMeshFormat(),
          MeshFormat::AttributeId::kColorShiftHcl));
  ASSERT_THAT(data, IsOk());
  EXPECT_THAT(CreateMeshSpecification(*data), IsOkAndHolds(Pointer(NotNull())));
}

TEST(CreateMeshSpecificationTest, MakeForInProgressStrokeWithChildShaders) {
  absl::StatusOr<sk_sp<SkMeshSpecification>> spec = CreateMeshSpecification(
      MeshSpecificationData::CreateForInProgressStrokeWithChildShaders());
  ASSERT_THAT(spec, IsOkAndHolds(Pointer(NotNull())));
  ASSERT_EQ((*spec)->children().size(),
            MeshSpecificationData::kMaxChildShaders);
  for (int i = 0; i < MeshSpecificationData::kMaxChildShaders; ++i) {
    EXPECT_EQ((*spec)->children()[i].name,
              MeshSpecificationData::GetChildShaderName(i).ascii_c_str());
    EXPECT_EQ((*spec)->children()[i].type, SkRuntimeEffect::ChildType::kShader);
  }
  EXPECT_EQ((*spec)->findUniform("uTextureMapping"), nullptr);
  const SkMeshSpecification::Uniform* num_layers =
      (*spec)->findUniform("uNumTextureLayers");
  ASSERT_NE(num_layers, nullptr);
  EXPECT_EQ(num_layers->type, SkMeshSpecification::Uniform::Type::kInt);
  const SkMeshSpecification::Uniform* mappings =
      (*spec)->findUniform("uTextureMappings");
  ASSERT_NE(mappings, nullptr);
  EXPECT_EQ(mappings->type, SkMeshSpecification::Uniform::Type::kInt4);
  const SkMeshSpecification::Uniform* blend_modes =
      (*spec)->findUniform("uTextureBlendModes");
  ASSERT_NE(blend_modes, nullptr);
  EXPECT_EQ(blend_modes->type, SkMeshSpecification::Uniform::Type::kInt4);
}

TEST(CreateMeshSpecificationTest, MakeForStrokeWithChildShaders) {
  absl::StatusOr<MeshSpecificationData> full_data =
      MeshSpecificationData::CreateForStrokeWithChildShaders(
          StrokeVertex::FullMeshFormat());
  ASSERT_THAT(full_data, IsOk());
  absl::StatusOr<sk_sp<SkMeshSpecification>> full_spec =
      CreateMeshSpecification(*full_data);
  ASSERT_THAT(full_spec, IsOkAndHolds(Pointer(NotNull())));
  EXPECT_EQ((*full_spec)->children().size(),
            MeshSpecificationData::kMaxChildShaders);

  absl::StatusOr<MeshSpecificationData> no_hcl_data =
      MeshSpecificationData::CreateForStrokeWithChildShaders(
          MakeFormatWithSkippedAttribute(
              StrokeVertex::FullMeshFormat(),
              MeshFormat::AttributeId::kColorShiftHcl));
  ASSERT_THAT(no_hcl_data, IsOk());
  EXPECT_THAT(CreateMeshSpecification(*no_hcl_data),
              IsOkAndHolds(Pointer(NotNull())));

  MeshFormat no_uv_format = MakeFormatWithSkippedAttribute(
      MakeFormatWithSkippedAttribute(StrokeVertex::FullMeshFormat(),
                                     MeshFormat::AttributeId::kSurfaceUv),
      MeshFormat::AttributeId::kPaintAnimationOffset);
  absl::StatusOr<MeshSpecificationData> no_uv_data =
      MeshSpecificationData::CreateForStrokeWithChildShaders(no_uv_format);
  ASSERT_THAT(no_uv_data, IsOk());
  EXPECT_THAT(CreateMeshSpecification(*no_uv_data),
              IsOkAndHolds(Pointer(NotNull())));
}

TEST(CreateMeshSpecificationTest,
     MakeIndexedMeshWithChildShadersAndNullTrailingSlots) {
  absl::StatusOr<sk_sp<SkMeshSpecification>> spec = CreateMeshSpecification(
      MeshSpecificationData::CreateForInProgressStrokeWithChildShaders());
  ASSERT_THAT(spec, IsOkAndHolds(Pointer(NotNull())));

  constexpr int kVertexCount = 3;
  constexpr int kIndexCount = 3;
  std::vector<std::byte> vertex_bytes(kVertexCount * (*spec)->stride());
  std::array<uint16_t, kIndexCount> indices = {0, 1, 2};
  sk_sp<SkMesh::VertexBuffer> vertex_buffer =
      SkMeshes::MakeVertexBuffer(vertex_bytes.data(), vertex_bytes.size());
  sk_sp<SkMesh::IndexBuffer> index_buffer =
      SkMeshes::MakeIndexBuffer(indices.data(), sizeof(indices));
  sk_sp<SkData> uniforms = SkData::MakeZeroInitialized((*spec)->uniformSize());

  for (int active_layers = 0;
       active_layers <= MeshSpecificationData::kMaxChildShaders;
       ++active_layers) {
    SCOPED_TRACE(active_layers);
    std::array<SkMesh::ChildPtr, MeshSpecificationData::kMaxChildShaders>
        children;
    for (int i = 0; i < active_layers; ++i) {
      children[i] = SkShaders::Color(SK_ColorRED);
    }
    SkMesh::Result mesh_result = SkMesh::MakeIndexed(
        *spec, SkMesh::Mode::kTriangles, vertex_buffer, kVertexCount,
        /*vertexOffset=*/0, index_buffer, kIndexCount, /*indexOffset=*/0,
        uniforms, SkSpan(children), SkRect::MakeLTRB(0, 0, 1, 1));
    EXPECT_TRUE(mesh_result.mesh.isValid()) << mesh_result.error.c_str();
  }
}

TEST(CreateMeshSpecificationTest, TryCreateWithShaderSourceError) {
  EXPECT_THAT(CreateMeshSpecification({
                  .attributes = {{
                      .type = MeshSpecificationData::AttributeType::kFloat2,
                      .name = "position",
                  }},
                  .vertex_stride = 8,
                  .varyings = {},
                  .uniforms = {},
                  .vertex_shader_source = {R"(
                    Varyings main(const Attributes attributes) {
                      Varyings varyings;
                      varyings.position = attributes.position;
                      // ERROR - Missing return statement.
                    }
                  )"},
                  .fragment_shader_source = {R"(
                    float2 main(const Varyings varyings) {
                      return varyings.position;
                    }
                  )"},
              }),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("`SkMeshSpecification::Make()` failed")));
}

TEST(CreateMeshSpecificationTest, TryCreateWithUnexpectedUniform) {
  EXPECT_THAT(
      CreateMeshSpecification({
          .attributes = {{
              .type = MeshSpecificationData::AttributeType::kFloat2,
              .name = "position",
          }},
          .vertex_stride = 8,
          .varyings = {},
          .uniforms = {},
          .vertex_shader_source = {R"(
                    uniform float2 uPositionOffset;

                    Varyings main(const Attributes attributes) {
                      Varyings varyings;
                      varyings.position = uPositionOffset + attributes.position;
                      return varyings;
                    }
                  )"},
          .fragment_shader_source = {R"(
                    float2 main(const Varyings varyings) {
                      return varyings.position;
                    }
                  )"},
      }),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("uniform count")));
}

TEST(CreateMeshSpecificationTest, TryCreateWithMissingExpectedUniform) {
  EXPECT_THAT(CreateMeshSpecification({
                  .attributes = {{
                      .type = MeshSpecificationData::AttributeType::kFloat2,
                      .name = "position",
                  }},
                  .vertex_stride = 8,
                  .varyings = {},
                  .uniforms = {{
                      .type = MeshSpecificationData::UniformType::kFloat4,
                      .id = MeshSpecificationData::UniformId::kBrushColorOklab,
                  }},
                  .vertex_shader_source = {R"(
                    uniform float2 uPositionOffset;

                    Varyings main(const Attributes attributes) {
                      Varyings varyings;
                      varyings.position = uPositionOffset + attributes.position;
                      return varyings;
                    }
                  )"},
                  .fragment_shader_source = {R"(
                    float2 main(const Varyings varyings) {
                      return varyings.position;
                    }
                  )"},
              }),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("does not have uniform")));
}

TEST(CreateMeshSpecificationTest, TryCreateWithUnexpectedUniformType) {
  EXPECT_THAT(CreateMeshSpecification({
                  .attributes = {{
                      .type = MeshSpecificationData::AttributeType::kFloat2,
                      .name = "position",
                  }},
                  .vertex_stride = 8,
                  .varyings = {},
                  .uniforms = {{
                      .type = MeshSpecificationData::UniformType::kFloat4,
                      .id = MeshSpecificationData::UniformId::kBrushColorOklab,
                  }},
                  .vertex_shader_source = {R"(
                    Varyings main(const Attributes attributes) {
                      Varyings varyings;
                      varyings.position = attributes.position;
                      return varyings;
                    }
                  )"},
                  .fragment_shader_source = {R"(
                    uniform float3 uBrushColorOklab;  // WRONG TYPE

                    float2 main(const Varyings varyings, out float4 color) {
                      color = float4(uBrushColorOklab, 1.0);
                      return varyings.position;
                    }
                  )"},
              }),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("Unexpected type for uniform")));
}

TEST(CreateMeshSpecificationTest, TryCreateWithUnexpectedChildShader) {
  EXPECT_THAT(
      CreateMeshSpecification({
          .attributes = {{
              .type = MeshSpecificationData::AttributeType::kFloat2,
              .name = "position",
          }},
          .vertex_stride = 8,
          .varyings = {},
          .uniforms = {},
          .child_shader_names = {},
          .vertex_shader_source = {R"(
                    Varyings main(const Attributes attributes) {
                      Varyings varyings;
                      varyings.position = attributes.position;
                      return varyings;
                    }
                  )"},
          .fragment_shader_source = {R"(
                    uniform shader uTexture0;

                    float2 main(const Varyings varyings, out float4 color) {
                      color = float4(uTexture0.eval(varyings.position));
                      return varyings.position;
                    }
                  )"},
      }),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("child count")));
}

TEST(CreateMeshSpecificationTest, TryCreateWithUnexpectedChildName) {
  EXPECT_THAT(CreateMeshSpecification({
                  .attributes = {{
                      .type = MeshSpecificationData::AttributeType::kFloat2,
                      .name = "position",
                  }},
                  .vertex_stride = 8,
                  .varyings = {},
                  .uniforms = {},
                  .child_shader_names = {"uTexture0"},
                  .vertex_shader_source = {R"(
                    Varyings main(const Attributes attributes) {
                      Varyings varyings;
                      varyings.position = attributes.position;
                      return varyings;
                    }
                  )"},
                  .fragment_shader_source = {R"(
                    uniform shader uOtherTexture;

                    float2 main(const Varyings varyings, out float4 color) {
                      color = float4(uOtherTexture.eval(varyings.position));
                      return varyings.position;
                    }
                  )"},
              }),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("has name 'uOtherTexture'")));
}

TEST(CreateMeshSpecificationTest, TryCreateWithNonShaderChild) {
  EXPECT_THAT(CreateMeshSpecification({
                  .attributes = {{
                      .type = MeshSpecificationData::AttributeType::kFloat2,
                      .name = "position",
                  }},
                  .vertex_stride = 8,
                  .varyings = {},
                  .uniforms = {},
                  .child_shader_names = {"uTexture0"},
                  .vertex_shader_source = {R"(
                    Varyings main(const Attributes attributes) {
                      Varyings varyings;
                      varyings.position = attributes.position;
                      return varyings;
                    }
                  )"},
                  .fragment_shader_source = {R"(
                    uniform colorFilter uTexture0;

                    float2 main(const Varyings varyings, out float4 color) {
                      color = float4(uTexture0.eval(half4(1.0)));
                      return varyings.position;
                    }
                  )"},
              }),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("is not a shader")));
}

TEST(CreateMeshSpecificationDeathTest, MakeWithNonEnumeratorAttributeType) {
  EXPECT_DEATH_IF_SUPPORTED(
      CreateMeshSpecification(
          {
              .attributes = {{
                  .type = static_cast<MeshSpecificationData::AttributeType>(99),
                  .name = "position",
              }},
              .vertex_stride = 8,
              .varyings = {},
              .uniforms = {},
              .vertex_shader_source = {R"(
                    Varyings main(const Attributes attributes) {
                      Varyings varyings;
                      varyings.position = attributes.position;
                      return varyings;
                    }
                  )"},
              .fragment_shader_source = {R"(
                    float2 main(const Varyings varyings) {
                      return varyings.position;
                    }
                  )"},
          })
          .IgnoreError(),
      "Non-enumerator value");
}

TEST(CreateMeshSpecificationDeathTest, MakeWithEmptyAttributeName) {
  EXPECT_DEATH_IF_SUPPORTED(
      CreateMeshSpecification(
          {
              .attributes = {{
                  .type = MeshSpecificationData::AttributeType::kFloat2,
                  .name = "",
              }},
              .vertex_stride = 8,
              .varyings = {},
              .uniforms = {},
              .vertex_shader_source = {R"(
                    Varyings main(const Attributes attributes) {
                      Varyings varyings;
                      varyings.position = attributes.position;
                      return varyings;
                    }
                  )"},
              .fragment_shader_source = {R"(
                    float2 main(const Varyings varyings) {
                      return varyings.position;
                    }
                  )"},
          })
          .IgnoreError(),
      "");
}

TEST(CreateMeshSpecificationDeathTest, MakeWithNonEnumeratorVaryingType) {
  EXPECT_DEATH_IF_SUPPORTED(
      CreateMeshSpecification(
          {
              .attributes = {{
                  .type = MeshSpecificationData::AttributeType::kFloat2,
                  .name = "position",
              }},
              .vertex_stride = 8,
              .varyings = {{
                  .type = static_cast<MeshSpecificationData::VaryingType>(99),
                  .name = "position",
              }},
              .uniforms = {},
              .vertex_shader_source = {R"(
                    Varyings main(const Attributes attributes) {
                      Varyings varyings;
                      varyings.position = attributes.position;
                      return varyings;
                    }
                  )"},
              .fragment_shader_source = {R"(
                    float2 main(const Varyings varyings) {
                      return varyings.position;
                    }
                  )"},
          })
          .IgnoreError(),
      "Non-enumerator value");
}

TEST(CreateMeshSpecificationDeathTest, MakeWithEmptyVaryingName) {
  EXPECT_DEATH_IF_SUPPORTED(
      CreateMeshSpecification(
          {
              .attributes = {{
                  .type = MeshSpecificationData::AttributeType::kFloat2,
                  .name = "position",
              }},
              .vertex_stride = 8,
              .varyings = {{
                  .type = MeshSpecificationData::VaryingType::kFloat2,
                  .name = "",
              }},
              .uniforms = {},
              .vertex_shader_source = {R"(
                    Varyings main(const Attributes attributes) {
                      Varyings varyings;
                      varyings.position = attributes.position;
                      return varyings;
                    }
                  )"},
              .fragment_shader_source = {R"(
                    float2 main(const Varyings varyings, out float4 color) {
                      return varyings.position;
                    }
                  )"},
          })
          .IgnoreError(),
      "");
}

TEST(CreateMeshSpecificationDeathTest, MakeWithNonEnumeratorUniformType) {
  EXPECT_DEATH_IF_SUPPORTED(
      CreateMeshSpecification(
          {
              .attributes = {{
                  .type = MeshSpecificationData::AttributeType::kFloat2,
                  .name = "position",
              }},
              .vertex_stride = 8,
              .varyings = {},
              .uniforms = {{
                  .type = static_cast<MeshSpecificationData::UniformType>(99),
                  .id = MeshSpecificationData::UniformId::kBrushColorOklab,
              }},
              .vertex_shader_source = {R"(
                    Varyings main(const Attributes attributes) {
                      Varyings varyings;
                      varyings.position = attributes.position;
                      return varyings;
                    }
                  )"},
              .fragment_shader_source = {R"(
                    uniform float4 uBrushColorOklab;
                    float2 main(const Varyings varyings, out float4 color) {
                      color = float4(uBrushColorOklab.xyz * uBrushColorOklab.a,
                                     uBrushColorOklab.a);
                      return varyings.position;
                    }
                  )"},
          })
          .IgnoreError(),
      "Non-enumerator value");
}

TEST(CreateMeshSpecificationDeathTest, MakeWithNonEnumeratorUniformId) {
  EXPECT_DEATH_IF_SUPPORTED(
      CreateMeshSpecification(
          {
              .attributes = {{
                  .type = MeshSpecificationData::AttributeType::kFloat2,
                  .name = "position",
              }},
              .vertex_stride = 8,
              .varyings = {},
              .uniforms = {{
                  .type = MeshSpecificationData::UniformType::kFloat4,
                  .id = static_cast<MeshSpecificationData::UniformId>(99),
              }},
              .vertex_shader_source = {R"(
                    Varyings main(const Attributes attributes) {
                      Varyings varyings;
                      varyings.position = attributes.position;
                      return varyings;
                    }
                  )"},
              .fragment_shader_source = {R"(
                    uniform float4 uBrushColorOklab;
                    float2 main(const Varyings varyings, out float4 color) {
                      color = float4(uBrushColorOklab.xyz * uBrushColorOklab.a,
                                     uBrushColorOklab.a);
                      return varyings.position;
                    }
                  )"},
          })
          .IgnoreError(),
      "Non-enumerator value");
}

}  // namespace
}  // namespace ink::skia_native_internal

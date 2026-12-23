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

#include "ink/storage/mesh.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/container/inlined_vector.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/types/span.h"
#include "ink/geometry/fuzz_domains.h"
#include "ink/geometry/mesh.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/mesh_packing_types.h"
#include "ink/geometry/point.h"
#include "ink/geometry/type_matchers.h"
#include "ink/storage/mesh_format.h"
#include "ink/storage/numeric_run.h"
#include "ink/storage/proto/mesh.pb.h"
#include "ink/types/small_array.h"
#include "google/protobuf/text_format.h"

namespace ink {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::absl_testing::StatusIs;
using ::ink::proto::CodedMesh;
using ::google::protobuf::TextFormat;
using ::testing::ElementsAre;
using ::testing::FloatNear;
using ::testing::SizeIs;
using AttrType = MeshFormat::AttributeType;
using AttrId = MeshFormat::AttributeId;

TEST(MeshTest, EncodeEmptyMesh) {
  // Start with a non-empty CodedMesh.
  CodedMesh coded_mesh;
  ASSERT_TRUE(TextFormat::ParseFromString(R"pb(
                                            triangle_index { deltas: [ 0 ] }
                                            x_stroke_space { deltas: [ 0 ] }
                                            y_stroke_space { deltas: [ 0 ] }
                                          )pb",
                                          &coded_mesh));
  // Encoding an empty mesh should clear the CodedMesh.
  Mesh mesh;
  EncodeMesh(mesh, coded_mesh);
  EXPECT_FALSE(coded_mesh.has_triangle_index());
  EXPECT_FALSE(coded_mesh.has_x_stroke_space());
  EXPECT_FALSE(coded_mesh.has_y_stroke_space());
}

TEST(MeshTest, EncodeTriangleMesh) {
  // Start with a non-empty CodedMesh.
  CodedMesh coded_mesh;
  ASSERT_TRUE(TextFormat::ParseFromString(R"pb(
                                            triangle_index { deltas: [ 0 ] }
                                            x_stroke_space { deltas: [ 17 ] }
                                            y_stroke_space { deltas: [ 42 ] }
                                          )pb",
                                          &coded_mesh));

  std::vector<float> position_x = {1, 3, 5};
  std::vector<float> position_y = {2, 4, 6};
  std::vector<uint32_t> triangles = {0, 1, 2};

  absl::StatusOr<Mesh> mesh =
      Mesh::Create(MeshFormat(), {position_x, position_y}, triangles);
  ASSERT_THAT(mesh, IsOk());

  EncodeMesh(*mesh, coded_mesh);

  EXPECT_THAT(DecodeIntNumericRun(coded_mesh.triangle_index()),
              IsOkAndHolds(ElementsAre(0, 1, 2)));
  const float epsilon = 1e-3;
  EXPECT_THAT(
      DecodeFloatNumericRun(coded_mesh.x_stroke_space()),
      IsOkAndHolds(ElementsAre(FloatNear(1, epsilon), FloatNear(3, epsilon),
                               FloatNear(5, epsilon))));
  EXPECT_THAT(
      DecodeFloatNumericRun(coded_mesh.y_stroke_space()),
      IsOkAndHolds(ElementsAre(FloatNear(2, epsilon), FloatNear(4, epsilon),
                               FloatNear(6, epsilon))));
}

TEST(MeshTest, EncodeTriangleMeshOmittingFormat) {
  // Start with a non-empty format.
  CodedMesh coded_mesh;
  ASSERT_TRUE(TextFormat::ParseFromString(
      R"pb(
        format {
          attribute_types: [ ATTR_TYPE_FLOAT2_PACKED_IN_ONE_FLOAT ]
          attribute_ids: [ ATTR_ID_POSITION ]
        }
      )pb",
      &coded_mesh));

  absl::StatusOr<Mesh> mesh =
      Mesh::Create(MeshFormat(), {{1, 3, 5}, {2, 4, 6}}, {0, 1, 2});
  ASSERT_THAT(mesh, IsOk());
  EncodeMeshOmittingFormat(*mesh, coded_mesh);

  EXPECT_FALSE(coded_mesh.has_format());
  EXPECT_THAT(DecodeIntNumericRun(coded_mesh.triangle_index()),
              IsOkAndHolds(ElementsAre(0, 1, 2)));
}

TEST(MeshTest, EncodePackedTriangleMesh) {
  std::vector<float> position_x = {1, 3, 5};
  std::vector<float> position_y = {2, 4, 6};
  std::vector<uint32_t> triangles = {0, 1, 2};

  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  absl::StatusOr<Mesh> mesh =
      Mesh::Create(*format, {position_x, position_y}, triangles);
  ASSERT_THAT(mesh, IsOk());

  CodedMesh coded_mesh;
  EncodeMesh(*mesh, coded_mesh);

  EXPECT_THAT(DecodeIntNumericRun(coded_mesh.triangle_index()),
              IsOkAndHolds(ElementsAre(0, 1, 2)));
  const float epsilon = 1e-3;
  EXPECT_THAT(
      DecodeFloatNumericRun(coded_mesh.x_stroke_space()),
      IsOkAndHolds(ElementsAre(FloatNear(1, epsilon), FloatNear(3, epsilon),
                               FloatNear(5, epsilon))));
  EXPECT_THAT(
      DecodeFloatNumericRun(coded_mesh.y_stroke_space()),
      IsOkAndHolds(ElementsAre(FloatNear(2, epsilon), FloatNear(4, epsilon),
                               FloatNear(6, epsilon))));
}

TEST(MeshTest, EncodeSingleVertexMesh) {
  // Create a degenerate mesh that has only one vertex.
  std::vector<float> position_x = {-1.75};
  std::vector<float> position_y = {2.25};
  std::vector<uint32_t> triangles = {};
  absl::StatusOr<Mesh> mesh =
      Mesh::Create(MeshFormat(), {position_x, position_y}, triangles);
  ASSERT_THAT(mesh, IsOk());
  // Encode the mesh.
  CodedMesh coded_mesh;
  EncodeMesh(*mesh, coded_mesh);
  // The CodedMesh should be valid even though the envelope of vertices is empty
  // (we should avoid calculating an infinite scale).
  EXPECT_THAT(DecodeFloatNumericRun(coded_mesh.x_stroke_space()),
              IsOkAndHolds(ElementsAre(-1.75f)));
  EXPECT_THAT(DecodeFloatNumericRun(coded_mesh.y_stroke_space()),
              IsOkAndHolds(ElementsAre(2.25f)));
}

TEST(MeshTest, EncodeAndDecodeUnpackedMeshWithTinyNonZeroRange) {
  // Unpacked mesh whose 24-bit storage coding params would otherwise underflow
  // or round into subnormals.
  absl::StatusOr<Mesh> unpacked_mesh = Mesh::Create(
      MeshFormat(), {{0.f, 1e-43f, 3.4089337e-38f}, {0.f, 0.f, 1e-40f}},
      {0, 1, 2});
  ASSERT_THAT(unpacked_mesh, IsOk());
  CodedMesh coded_unpacked;
  EncodeMesh(*unpacked_mesh, coded_unpacked);
  EXPECT_THAT(DecodeMesh(coded_unpacked), IsOk());
}

TEST(MeshTest, EncodeAndDecodeUnpackedMeshWithRangeExceedingFloatMax) {
  constexpr float kMax = std::numeric_limits<float>::max();
  for (float min_coord : {-kMax, -1.2720288625773217e38f}) {
    absl::StatusOr<Mesh> mesh = Mesh::Create(
        MeshFormat(), {{min_coord, 0.f, kMax}, {min_coord, kMax, 0.f}},
        {0, 1, 2});
    ASSERT_THAT(mesh, IsOk());
    CodedMesh coded_mesh;
    EncodeMesh(*mesh, coded_mesh);
    EXPECT_THAT(DecodeMesh(coded_mesh), IsOk());
  }
}

TEST(MeshTest, EncodeAndDecodeUnpackedMeshNearFloatMaxWithoutDecodeOverflow) {
  constexpr float kMax = std::numeric_limits<float>::max();
  constexpr float kMin = 1.0737161829089452e38f;
  absl::StatusOr<Mesh> mesh = Mesh::Create(
      MeshFormat(), {{kMin, kMin, kMax}, {kMin, kMax, kMin}}, {0, 1, 2});
  ASSERT_THAT(mesh, IsOk());
  CodedMesh coded_mesh;
  EncodeMesh(*mesh, coded_mesh);
  EXPECT_THAT(DecodeMesh(coded_mesh), IsOk());
}

TEST(MeshTest, EncodeAndDecodePackedMeshWithTinyNonZeroRange) {
  // Packed mesh whose 12-bit coding params would otherwise underflow to zero
  // or exceed the 12-bit quantized range.
  absl::StatusOr<MeshFormat> packed_format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(packed_format, IsOk());
  absl::StatusOr<Mesh> packed_mesh = Mesh::Create(
      *packed_format, {{0.f, 1e-43f, 1e-43f}, {0.f, 0.f, 8.5e-42f}}, {0, 1, 2});
  ASSERT_THAT(packed_mesh, IsOk());
  CodedMesh coded_packed;
  EncodeMesh(*packed_mesh, coded_packed);
  EXPECT_THAT(DecodeMesh(coded_packed), IsOk());
}

TEST(MeshTest, EncodeAndDecodeMeshWithCustomFormat) {
  // Create a mesh format with custom, non-position attributes.
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat1Unpacked, AttrId::kCustom0}},
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  // Create a mesh using that format.
  std::vector<float> position_x = {1, 3, 5};
  std::vector<float> position_y = {2, 4, 6};
  std::vector<float> custom_attr = {-1, 7, 3};
  std::vector<uint32_t> triangles = {0, 1, 2};
  absl::StatusOr<Mesh> mesh =
      Mesh::Create(*format, {position_x, position_y, custom_attr}, triangles);
  ASSERT_THAT(mesh, IsOk());

  // Encode the mesh and ensure that the custom attribute data is included.
  CodedMesh coded_mesh;
  EncodeMesh(*mesh, coded_mesh);
  ASSERT_EQ(coded_mesh.other_attribute_components_size(), 1);
  EXPECT_THAT(DecodeFloatNumericRun(coded_mesh.other_attribute_components(0)),
              IsOkAndHolds(ElementsAre(-1, 7, 3)));

  // Decode the coded mesh, and ensure that the format is the same and that the
  // custom attribute data is still there.
  absl::StatusOr<Mesh> decoded = DecodeMesh(coded_mesh);
  ASSERT_THAT(decoded, IsOk());
  ASSERT_THAT(decoded->Format(), MeshFormatEq(*format));
  ASSERT_EQ(decoded->VertexCount(), 3);
  EXPECT_EQ(decoded->FloatVertexAttribute(0, 1)[0], -1);
  EXPECT_EQ(decoded->FloatVertexAttribute(1, 1)[0], 7);
  EXPECT_EQ(decoded->FloatVertexAttribute(2, 1)[0], 3);
}

// Encoding and decoding fully packed meshes take slightly different code paths
// than unpacked or partially packed meshes.
TEST(MeshTest, EncodeAndDecodeFullyPackedMesh) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
       {AttrType::kFloat1PackedInOneUnsignedByte, AttrId::kCustom0}},
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  std::vector<float> position_x = {1, 3, 5};
  std::vector<float> position_y = {2, 4, 6};
  std::vector<float> color_h = {.1, .2, .3};
  std::vector<float> color_s = {.2, .4, .6};
  std::vector<float> color_l = {.4, .8, 1.2};
  std::vector<float> color_0 = {.8, 1.6, 2.4};
  std::vector<float> custom_attr = {-1, 7, 3};
  std::vector<uint32_t> triangles = {0, 1, 2};
  absl::StatusOr<Mesh> mesh = Mesh::Create(
      *format,
      {position_x, position_y, color_h, color_s, color_l, color_0, custom_attr},
      triangles);
  ASSERT_THAT(mesh, IsOk());
  CodedMesh coded_mesh;
  EncodeMesh(*mesh, coded_mesh);

  absl::StatusOr<Mesh> decoded = DecodeMesh(coded_mesh);
  ASSERT_THAT(decoded, IsOk());
  ASSERT_THAT(decoded->Format(), MeshFormatEq(*format));
  ASSERT_EQ(decoded->VertexCount(), 3);
  EXPECT_EQ(decoded->TriangleCount(), 1);

  EXPECT_EQ(decoded->VertexCount(), 3);
  EXPECT_EQ(decoded->VertexPosition(0), mesh->VertexPosition(0));
  EXPECT_EQ(decoded->VertexPosition(1), mesh->VertexPosition(1));
  EXPECT_EQ(decoded->VertexPosition(2), mesh->VertexPosition(2));

  EXPECT_EQ(decoded->TriangleCount(), 1);
  EXPECT_THAT(decoded->TriangleIndices(0), ElementsAre(0, 1, 2));

  EXPECT_EQ(decoded->FloatVertexAttribute(0, 1),
            mesh->FloatVertexAttribute(0, 1));
  EXPECT_EQ(decoded->FloatVertexAttribute(1, 1),
            mesh->FloatVertexAttribute(1, 1));
  EXPECT_EQ(decoded->FloatVertexAttribute(2, 1),
            mesh->FloatVertexAttribute(2, 1));
  EXPECT_EQ(decoded->FloatVertexAttribute(0, 2),
            mesh->FloatVertexAttribute(0, 2));
  EXPECT_EQ(decoded->FloatVertexAttribute(1, 2),
            mesh->FloatVertexAttribute(1, 2));
  EXPECT_EQ(decoded->FloatVertexAttribute(2, 2),
            mesh->FloatVertexAttribute(2, 2));
}

TEST(MeshTest, DecodeEmptyMesh) {
  CodedMesh coded_mesh;
  absl::StatusOr<Mesh> mesh = DecodeMesh(coded_mesh);
  ASSERT_THAT(mesh, IsOk());
  EXPECT_THAT(mesh->VertexCount(), 0);
  EXPECT_THAT(mesh->TriangleCount(), 0);
}

TEST(MeshTest, DecodeTriangleMesh) {
  CodedMesh coded_mesh;
  ASSERT_TRUE(TextFormat::ParseFromString(
      R"pb(
        triangle_index { deltas: [ 0, 1, 1 ] }
        x_stroke_space {
          scale: 2.5
          deltas: [ 1, 2, 1 ]
        }
        y_stroke_space {
          scale: 2.5
          deltas: [ 1, -1, 1 ]
        }
      )pb",
      &coded_mesh));

  absl::StatusOr<Mesh> mesh = DecodeMesh(coded_mesh);
  ASSERT_THAT(mesh, IsOk());

  ASSERT_EQ(mesh->VertexCount(), 3);
  EXPECT_EQ(mesh->VertexPosition(0), (Point{2.5f, 2.5f}));
  EXPECT_EQ(mesh->VertexPosition(1), (Point{7.5f, 0.0f}));
  EXPECT_EQ(mesh->VertexPosition(2), (Point{10.0f, 2.5f}));

  ASSERT_EQ(mesh->TriangleCount(), 1);
  EXPECT_THAT(mesh->TriangleIndices(0), ElementsAre(0, 1, 2));
}

TEST(MeshTest, DecodeUnpackedMeshSkipsUnrecognizedAttributes) {
  CodedMesh coded_mesh;
  ASSERT_TRUE(TextFormat::ParseFromString(
      R"pb(
        format {
          attribute_types: [
            ATTR_TYPE_FLOAT2_UNPACKED,
            ATTR_TYPE_FLOAT2_UNPACKED,
            ATTR_TYPE_FLOAT1_UNPACKED,
            ATTR_TYPE_UNSPECIFIED
          ]
          attribute_ids: [
            ATTR_ID_POSITION,
            ATTR_ID_UNSPECIFIED,
            ATTR_ID_OPACITY_SHIFT,
            ATTR_ID_CUSTOM0
          ]
          attribute_component_counts: [ 2, 2, 1, 1 ]
        }
        triangle_index { deltas: [ 0, 1, 1 ] }
        x_stroke_space {
          scale: 2.5
          deltas: [ 1, 2, 1 ]
        }
        y_stroke_space {
          scale: 2.5
          deltas: [ 1, -1, 1 ]
        }
        other_attribute_components { deltas: [ 10, 10, 10 ] }
        other_attribute_components { deltas: [ 20, 20, 20 ] }
        other_attribute_components {
          offset: -0.5
          scale: 0.5
          deltas: [ 0, 1, 1 ]
        }
        other_attribute_components { deltas: [ 30, 30, 30 ] }
      )pb",
      &coded_mesh));

  absl::StatusOr<Mesh> decoded = DecodeMesh(coded_mesh);
  ASSERT_THAT(decoded, IsOk());

  absl::StatusOr<MeshFormat> expected_format =
      MeshFormat::Create({{AttrType::kFloat2Unpacked, AttrId::kPosition},
                          {AttrType::kFloat1Unpacked, AttrId::kOpacityShift}},
                         MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(expected_format, IsOk());
  EXPECT_THAT(decoded->Format(), MeshFormatEq(*expected_format));
  ASSERT_EQ(decoded->VertexCount(), 3u);
  EXPECT_THAT(decoded->FloatVertexAttribute(0, 1).Values(), ElementsAre(-0.5f));
  EXPECT_THAT(decoded->FloatVertexAttribute(1, 1).Values(), ElementsAre(0.0f));
  EXPECT_THAT(decoded->FloatVertexAttribute(2, 1).Values(), ElementsAre(0.5f));
}

TEST(MeshTest, DecodePackedMeshSkipsUnrecognizedAttributes) {
  CodedMesh coded_mesh;
  ASSERT_TRUE(TextFormat::ParseFromString(
      R"pb(
        format {
          attribute_types: [
            ATTR_TYPE_FLOAT2_PACKED_IN_ONE_FLOAT,
            ATTR_TYPE_FLOAT2_PACKED_IN_ONE_FLOAT,
            ATTR_TYPE_FLOAT1_PACKED_IN_ONE_BYTE,
            ATTR_TYPE_UNSPECIFIED
          ]
          attribute_ids: [
            ATTR_ID_POSITION,
            ATTR_ID_UNSPECIFIED,
            ATTR_ID_OPACITY_SHIFT,
            ATTR_ID_CUSTOM0
          ]
          attribute_component_counts: [ 2, 2, 1, 1 ]
        }
        triangle_index { deltas: [ 0, 1, 1 ] }
        x_stroke_space {
          scale: 2.5
          deltas: [ 1, 2, 1 ]
        }
        y_stroke_space {
          scale: 2.5
          deltas: [ 1, -1, 1 ]
        }
        other_attribute_components { deltas: [ 10, 10, 10 ] }
        other_attribute_components { deltas: [ 20, 20, 20 ] }
        other_attribute_components {
          offset: -0.5
          scale: 0.5
          deltas: [ 0, 1, 1 ]
        }
        other_attribute_components { deltas: [ 30, 30, 30 ] }
      )pb",
      &coded_mesh));

  absl::StatusOr<Mesh> decoded = DecodeMesh(coded_mesh);
  ASSERT_THAT(decoded, IsOk());

  absl::StatusOr<MeshFormat> expected_format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat1PackedInOneUnsignedByte, AttrId::kOpacityShift}},
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(expected_format, IsOk());
  EXPECT_THAT(decoded->Format(), MeshFormatEq(*expected_format));
  ASSERT_EQ(decoded->VertexCount(), 3u);
  EXPECT_THAT(decoded->FloatVertexAttribute(0, 1).Values(), ElementsAre(-0.5f));
  EXPECT_THAT(decoded->FloatVertexAttribute(1, 1).Values(), ElementsAre(0.0f));
  EXPECT_THAT(decoded->FloatVertexAttribute(2, 1).Values(), ElementsAre(0.5f));
}

TEST(MeshTest, DecodePackedMeshWithInvalidCodingParamsReturnsError) {
  auto make_packed_coded_mesh = [](float offset, float scale, int32_t delta) {
    CodedMesh coded_mesh;
    proto::MeshFormat* format = coded_mesh.mutable_format();
    format->add_attribute_types(
        proto::MeshFormat::ATTR_TYPE_FLOAT2_PACKED_IN_ONE_FLOAT);
    format->add_attribute_ids(proto::MeshFormat::ATTR_ID_POSITION);
    format->add_attribute_component_counts(2);
    coded_mesh.mutable_x_stroke_space()->set_offset(offset);
    coded_mesh.mutable_x_stroke_space()->set_scale(scale);
    coded_mesh.mutable_x_stroke_space()->add_deltas(delta);
    coded_mesh.mutable_y_stroke_space()->set_offset(0.0f);
    coded_mesh.mutable_y_stroke_space()->set_scale(1.0f);
    coded_mesh.mutable_y_stroke_space()->add_deltas(0);
    return coded_mesh;
  };

  EXPECT_THAT(DecodeMesh(make_packed_coded_mesh(0.0f, 0.0f, 1)),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(DecodeMesh(make_packed_coded_mesh(0.0f, -1.0f, 1)),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(DecodeMesh(make_packed_coded_mesh(
                  std::numeric_limits<float>::quiet_NaN(), 1.0f, 1)),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(DecodeMesh(make_packed_coded_mesh(
                  0.0f, std::numeric_limits<float>::infinity(), 1)),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(DecodeMesh(make_packed_coded_mesh(
                  std::numeric_limits<float>::max(), 1e36f, 4095)),
              StatusIs(absl::StatusCode::kInvalidArgument));
}

TEST(MeshTest, DecodeMeshUsingFormatPreservesCustomPackingParams) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInThreeUnsignedBytes_XY12, AttrId::kPosition},
       {AttrType::kFloat1PackedInOneUnsignedByte, AttrId::kOpacityShift}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  const MeshAttributeCodingParams kOpacityShiftParams = {
      .components = {{.offset = -1.f, .scale = 2.f / 254.f}}};
  absl::StatusOr<Mesh> mesh = Mesh::Create(
      *format, {{0.f, 10.f, 5.f}, {0.f, 0.f, 10.f}, {0.f, 0.f, 0.f}}, {0, 1, 2},
      {std::nullopt, kOpacityShiftParams});
  ASSERT_THAT(mesh, IsOk());
  ASSERT_THAT(mesh->VertexAttributeUnpackingParams(1),
              MeshAttributeCodingParamsEq(kOpacityShiftParams));
  for (uint32_t v = 0; v < mesh->VertexCount(); ++v) {
    ASSERT_THAT(mesh->PackedIntegersForFloatVertexAttribute(v, 1).Values(),
                ElementsAre(127u));
  }

  proto::MeshFormat format_proto;
  EncodeMeshFormat(*format, format_proto);
  absl::StatusOr<DecodedMeshFormat> decoded_format = DecodeMeshFormat(
      format_proto, MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(decoded_format, IsOk());

  CodedMesh coded_mesh;
  EncodeMeshOmittingFormat(*mesh, coded_mesh);

  absl::StatusOr<Mesh> decoded =
      DecodeMeshUsingFormat(*decoded_format, coded_mesh);
  ASSERT_THAT(decoded, IsOk());
  EXPECT_THAT(*decoded, MeshEq(*mesh));
  EXPECT_THAT(decoded->VertexAttributeUnpackingParams(1),
              MeshAttributeCodingParamsEq(kOpacityShiftParams));
  for (uint32_t v = 0; v < decoded->VertexCount(); ++v) {
    EXPECT_THAT(decoded->PackedIntegersForFloatVertexAttribute(v, 1).Values(),
                ElementsAre(127u));
  }
}

TEST(MeshTest,
     DecodeMeshUsingFormatRejectsMismatchedAttributeOffsetsForPackedFormat) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat1PackedInOneUnsignedByte, AttrId::kOpacityShift}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  const DecodedMeshFormat decoded_format = {
      .format = *format,
      .attribute_offsets = {0},
  };
  CodedMesh coded_mesh;
  EXPECT_THAT(DecodeMeshUsingFormat(decoded_format, coded_mesh),
              StatusIs(absl::StatusCode::kInvalidArgument));
}

TEST(MeshTest, DecodeMeshUsingFormatRejectsInvalidCodingParamsForPackedFormat) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  const DecodedMeshFormat decoded_format = {
      .format = *format,
      .attribute_offsets = {0},
  };
  auto make_coded_mesh = [](float offset, float scale, int32_t delta) {
    CodedMesh coded_mesh;
    coded_mesh.mutable_x_stroke_space()->set_offset(offset);
    coded_mesh.mutable_x_stroke_space()->set_scale(scale);
    coded_mesh.mutable_x_stroke_space()->add_deltas(delta);
    coded_mesh.mutable_y_stroke_space()->set_offset(0.0f);
    coded_mesh.mutable_y_stroke_space()->set_scale(1.0f);
    coded_mesh.mutable_y_stroke_space()->add_deltas(0);
    return coded_mesh;
  };

  EXPECT_THAT(
      DecodeMeshUsingFormat(decoded_format, make_coded_mesh(0.0f, 0.0f, 1)),
      StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(
      DecodeMeshUsingFormat(decoded_format, make_coded_mesh(0.0f, -1.0f, 1)),
      StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(
      DecodeMeshUsingFormat(
          decoded_format,
          make_coded_mesh(std::numeric_limits<float>::quiet_NaN(), 1.0f, 1)),
      StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(
      DecodeMeshUsingFormat(
          decoded_format,
          make_coded_mesh(0.0f, std::numeric_limits<float>::infinity(), 1)),
      StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(
      DecodeMeshUsingFormat(
          decoded_format,
          make_coded_mesh(std::numeric_limits<float>::max(), 1e36f, 4095)),
      StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(
      DecodeMeshUsingFormat(decoded_format, make_coded_mesh(0.0f, 1.0f, 4096)),
      StatusIs(absl::StatusCode::kInvalidArgument));
}

void DecodeMeshDoesNotCrashOnArbitraryInput(const CodedMesh& coded_mesh) {
  absl::StatusOr<Mesh> mesh = DecodeMesh(coded_mesh);
  if (!mesh.ok()) return;
  (void)mesh->Bounds();
  for (uint32_t v = 0; v < mesh->VertexCount(); ++v) {
    for (size_t a = 0; a < mesh->Format().Attributes().size(); ++a) {
      SmallArray<float, 4> value = mesh->FloatVertexAttribute(v, a);
      for (float component : value.Values()) {
        EXPECT_TRUE(std::isfinite(component));
      }
    }
  }
}
FUZZ_TEST(MeshTest, DecodeMeshDoesNotCrashOnArbitraryInput);

void EncodePositionOnlyMeshRoundTrip(const MutableMesh& mutable_mesh) {
  // Create a packed mesh from the mutable_mesh.
  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mutable_mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  const Mesh& mesh = (*meshes)[0];

  // Encode the mesh.
  CodedMesh mesh_proto;
  EncodeMesh(mesh, mesh_proto);

  // The decoded mesh should equal the initial packed mesh.
  EXPECT_THAT(DecodeMesh(mesh_proto), IsOkAndHolds(MeshEq(mesh)));
}
FUZZ_TEST(MeshTest, EncodePositionOnlyMeshRoundTrip)
    .WithDomains(ValidPackableNonEmptyMutableMesh(*MeshFormat::Create(
        {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
         {AttrType::kFloat2PackedInThreeUnsignedBytes_XY12,
          AttrId::kSideDerivative},
         {AttrType::kFloat1PackedInOneUnsignedByte, AttrId::kSideLabel},
         {AttrType::kFloat2PackedInThreeUnsignedBytes_XY12,
          AttrId::kForwardDerivative},
         {AttrType::kFloat1PackedInOneUnsignedByte, AttrId::kForwardLabel}},
        MeshFormat::IndexFormat::k32BitUnpacked16BitPacked)));

void EncodeUnpackedMeshRoundTripIsFinite(const std::vector<Point>& points) {
  std::vector<float> xs;
  std::vector<float> ys;
  xs.reserve(points.size());
  ys.reserve(points.size());
  for (Point p : points) {
    xs.push_back(p.x);
    ys.push_back(p.y);
  }
  absl::StatusOr<Mesh> mesh = Mesh::Create(MeshFormat(), {xs, ys}, {});
  ASSERT_THAT(mesh, IsOk());
  CodedMesh coded_mesh;
  EncodeMesh(*mesh, coded_mesh);
  EXPECT_THAT(DecodeMesh(coded_mesh), IsOk());
}
FUZZ_TEST(MeshTest, EncodeUnpackedMeshRoundTripIsFinite)
    .WithDomains(fuzztest::VectorOf(FinitePoint()).WithMaxSize(16));

}  // namespace
}  // namespace ink

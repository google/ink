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

#include "ink/storage/partitioned_mesh.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/types/span.h"
#include "ink/geometry/mesh.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/mesh_index_types.h"
#include "ink/geometry/mesh_packing_types.h"
#include "ink/geometry/partitioned_mesh.h"
#include "ink/geometry/point.h"
#include "ink/geometry/type_matchers.h"
#include "ink/storage/mesh_format.h"
#include "ink/storage/numeric_run.h"
#include "ink/storage/proto/mesh.pb.h"
#include "ink/strokes/internal/stroke_vertex.h"
#include "ink/types/iterator_range.h"
#include "google/protobuf/text_format.h"

namespace ink {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::StatusIs;
using ::ink::proto::CodedModeledShape;
using ::ink::strokes_internal::StrokeVertex;
using ::google::protobuf::TextFormat;
using ::testing::ElementsAre;
using ::testing::FloatNear;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::SizeIs;
using ::testing::UnorderedElementsAre;

using AttrId = ::ink::MeshFormat::AttributeId;
using AttrType = ::ink::MeshFormat::AttributeType;

TEST(PartitionedMeshTest, DecodePartitionedMeshWithGroupCountMismatch) {
  CodedModeledShape shape_proto;
  shape_proto.add_meshes();
  EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
  shape_proto.add_group_first_mesh_indices(0);
  shape_proto.add_group_first_mesh_indices(0);
  shape_proto.add_group_first_outline_indices(0);

  EXPECT_THAT(DecodePartitionedMesh(shape_proto),
              StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("group")));
}

TEST(PartitionedMeshTest, DecodePartitionedMeshWithNonzeroFirstMeshIndex) {
  CodedModeledShape shape_proto;
  shape_proto.add_meshes();
  shape_proto.add_meshes();
  EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
  shape_proto.add_group_first_mesh_indices(1);
  shape_proto.add_group_first_outline_indices(0);

  EXPECT_THAT(DecodePartitionedMesh(shape_proto),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("start with zero")));
}

TEST(PartitionedMeshTest, DecodePartitionedMeshWithNonzeroFirstOutlineIndex) {
  CodedModeledShape shape_proto;
  EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
  shape_proto.add_group_first_mesh_indices(0);
  shape_proto.add_group_first_outline_indices(1);

  EXPECT_THAT(DecodePartitionedMesh(shape_proto),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("start with zero")));
}

TEST(PartitionedMeshTest, DecodePartitionedMeshWithOutOfBoundsMeshIndex) {
  CodedModeledShape shape_proto;
  shape_proto.add_meshes();
  shape_proto.add_meshes();
  EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
  EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
  shape_proto.add_group_first_mesh_indices(0);
  shape_proto.add_group_first_mesh_indices(3);
  shape_proto.add_group_first_outline_indices(0);
  shape_proto.add_group_first_outline_indices(0);

  EXPECT_THAT(
      DecodePartitionedMesh(shape_proto),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("meshes_size")));
}

TEST(PartitionedMeshTest, DecodePartitionedMeshWithOutOfBoundsOutlineIndex) {
  CodedModeledShape shape_proto;
  shape_proto.add_meshes();
  shape_proto.add_meshes();
  EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
  EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
  shape_proto.add_group_first_mesh_indices(0);
  shape_proto.add_group_first_mesh_indices(1);
  shape_proto.add_group_first_outline_indices(0);
  shape_proto.add_group_first_outline_indices(1);

  EXPECT_THAT(
      DecodePartitionedMesh(shape_proto),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("outlines_size")));
}

TEST(PartitionedMeshTest, DecodePartitionedMeshWithDecreasingFirstMeshIndices) {
  CodedModeledShape shape_proto;
  shape_proto.add_meshes();
  shape_proto.add_meshes();
  shape_proto.add_meshes();
  EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
  EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
  EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
  shape_proto.add_group_first_mesh_indices(0);
  shape_proto.add_group_first_mesh_indices(2);
  shape_proto.add_group_first_mesh_indices(1);
  shape_proto.add_group_first_outline_indices(0);
  shape_proto.add_group_first_outline_indices(0);
  shape_proto.add_group_first_outline_indices(0);

  EXPECT_THAT(DecodePartitionedMesh(shape_proto),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("group_first_mesh_indices")));
}

TEST(PartitionedMeshTest,
     DecodePartitionedMeshWithDecreasingFirstOutlineIndices) {
  CodedModeledShape shape_proto;
  shape_proto.add_meshes();
  shape_proto.add_meshes();
  shape_proto.add_meshes();
  EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
  EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
  EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
  shape_proto.add_group_first_mesh_indices(0);
  shape_proto.add_group_first_mesh_indices(1);
  shape_proto.add_group_first_mesh_indices(2);
  shape_proto.add_group_first_outline_indices(0);
  shape_proto.add_group_first_outline_indices(2);
  shape_proto.add_group_first_outline_indices(1);

  EXPECT_THAT(DecodePartitionedMesh(shape_proto),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("group_first_outline_indices")));
}

TEST(PartitionedMeshTest, EncodeEmptyPartitionedMesh) {
  // Start with a non-empty proto.
  CodedModeledShape shape_proto;
  shape_proto.add_meshes();
  shape_proto.add_outlines();

  EncodePartitionedMesh(PartitionedMesh(), shape_proto);

  // The previous proto contents should be overwritten.
  EXPECT_THAT(shape_proto.meshes(), IsEmpty());
  EXPECT_THAT(shape_proto.outlines(), IsEmpty());
}

TEST(PartitionedMeshTest, DecodeEmptyCodedModeledShape) {
  absl::StatusOr<PartitionedMesh> shape =
      DecodePartitionedMesh(CodedModeledShape());
  ASSERT_THAT(shape, IsOk());
  EXPECT_THAT(*shape, PartitionedMeshDeepEq(PartitionedMesh()));
}

TEST(PartitionedMeshTest, EncodePartitionedMeshWithOneTriangleMesh) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  absl::StatusOr<Mesh> mesh =
      Mesh::Create(*format, {{10, 30, 20}, {5, 5, 25}}, {0, 1, 2});
  ASSERT_THAT(mesh, IsOk());

  std::vector<VertexIndexPair> outline = {{0, 0}, {0, 1}, {0, 2}};
  absl::StatusOr<PartitionedMesh> shape =
      PartitionedMesh::FromMeshes(absl::MakeSpan(&(*mesh), 1), {outline});
  ASSERT_THAT(shape, IsOk());

  CodedModeledShape shape_proto;
  EncodePartitionedMesh(*shape, shape_proto);

  ASSERT_EQ(shape_proto.group_formats_size(), 1u);
  EXPECT_THAT(
      shape_proto.group_formats(0).attribute_types(),
      ElementsAre(proto::MeshFormat::ATTR_TYPE_FLOAT2_PACKED_IN_ONE_FLOAT));
  ASSERT_EQ(shape_proto.meshes_size(), 1);
  ASSERT_EQ(shape_proto.outlines_size(), 1);
  absl::StatusOr<iterator_range<CodedNumericRunIterator<float>>> float_run =
      DecodeFloatNumericRun(shape_proto.outlines(0));
  ASSERT_THAT(float_run, IsOk());
  EXPECT_THAT(*float_run, ElementsAre(0, 1, 2));
}

TEST(PartitionedMeshTest, DecodePartitionedMeshWithOneTriangleMesh) {
  CodedModeledShape shape_proto;
  ASSERT_TRUE(TextFormat::ParseFromString(
      R"pb(
        group_formats {
          attribute_types: [ ATTR_TYPE_FLOAT2_PACKED_IN_ONE_FLOAT ]
          attribute_ids: [ ATTR_ID_POSITION ]
          attribute_component_counts: [ 2 ]
        }
        group_first_mesh_indices: [ 0 ]
        group_first_outline_indices: [ 0 ]
        meshes {
          x_stroke_space { deltas: [ 10, 20, -10 ] }
          y_stroke_space { deltas: [ 5, 0, 20 ] }
          triangle_index { deltas: [ 0, 1, 1 ] }
        }
        outlines { deltas: [ 0, 1, 1 ] }
      )pb",
      &shape_proto));

  absl::StatusOr<PartitionedMesh> shape =
      DecodePartitionedMesh(shape_proto, /*fill_missing_attributes=*/false);
  ASSERT_THAT(shape, IsOk());

  ASSERT_EQ(shape->RenderGroupCount(), 1);
  const MeshFormat& format = shape->RenderGroupFormat(0);
  ASSERT_THAT(format.Attributes(), SizeIs(1));
  EXPECT_EQ(format.Attributes()[0].type,
            MeshFormat::AttributeType::kFloat2PackedInOneFloat);
  ASSERT_THAT(shape->Meshes(), SizeIs(1));
  EXPECT_EQ(shape->Meshes()[0].VertexCount(), 3);
  EXPECT_EQ(shape->Meshes()[0].TriangleCount(), 1);
  ASSERT_EQ(shape->RenderGroupCount(), 1u);
  ASSERT_EQ(shape->OutlineCount(0), 1u);
  EXPECT_THAT(shape->Outline(0, 0),
              ElementsAre(VertexIndexPairEq({0, 0}), VertexIndexPairEq({0, 1}),
                          VertexIndexPairEq({0, 2})));
}

TEST(PartitionedMeshTest, EncodePartitionedMeshWithTwoTriangleMeshes) {
  MeshFormat format;

  // Create two meshes, each with one triangle, that together form a square.
  absl::StatusOr<Mesh> mesh0 =
      Mesh::Create(format, {{0, 1, 1}, {0, 0, 1}}, {0, 1, 2});
  ASSERT_THAT(mesh0, IsOk());

  absl::StatusOr<Mesh> mesh1 =
      Mesh::Create(format, {{1, 0, 0}, {1, 1, 0}}, {0, 1, 2});
  ASSERT_THAT(mesh1, IsOk());

  std::vector<Mesh> meshes;
  meshes.push_back(*std::move(mesh0));
  meshes.push_back(*std::move(mesh1));
  // The outline goes around the square, with two vertices from each mesh.
  std::vector<VertexIndexPair> outline = {{0, 0}, {0, 1}, {1, 0}, {1, 1}};

  absl::StatusOr<PartitionedMesh> shape =
      PartitionedMesh::FromMeshes(absl::MakeSpan(meshes), {outline});
  ASSERT_THAT(shape, IsOk());

  CodedModeledShape shape_proto;
  EncodePartitionedMesh(*shape, shape_proto);

  ASSERT_EQ(shape_proto.meshes_size(), 2);
  ASSERT_EQ(shape_proto.outlines_size(), 1);
  absl::StatusOr<iterator_range<CodedNumericRunIterator<float>>> float_run =
      DecodeFloatNumericRun(shape_proto.outlines(0));
  ASSERT_THAT(float_run, IsOk());
  EXPECT_THAT(*float_run, ElementsAre(0x00000, 0x00001, 0x10000, 0x10001));
}

TEST(PartitionedMeshTest, DecodePartitionedMeshWithTwoTriangleMeshes) {
  CodedModeledShape shape_proto;
  ASSERT_TRUE(TextFormat::ParseFromString(
      R"pb(
        meshes {
          x_stroke_space { deltas: [ 0, 1, 0 ] }
          y_stroke_space { deltas: [ 0, 0, 1 ] }
          triangle_index { deltas: [ 0, 1, 1 ] }
        }
        meshes {
          x_stroke_space { deltas: [ 1, -1, 0 ] }
          y_stroke_space { deltas: [ 1, 0, -1 ] }
          triangle_index { deltas: [ 0, 1, 1 ] }
        }
        outlines { deltas: [ 0, 1, 65535, 1 ] }
      )pb",
      &shape_proto));

  absl::StatusOr<PartitionedMesh> shape =
      DecodePartitionedMesh(shape_proto, /*fill_missing_attributes=*/false);
  ASSERT_THAT(shape, IsOk());

  ASSERT_EQ(shape->RenderGroupCount(), 1);
  EXPECT_THAT(shape->RenderGroupFormat(0), MeshFormatEq(MeshFormat()));
  ASSERT_THAT(shape->Meshes(), SizeIs(2));
  EXPECT_EQ(shape->Meshes()[0].VertexCount(), 3);
  EXPECT_EQ(shape->Meshes()[0].TriangleCount(), 1);
  EXPECT_EQ(shape->Meshes()[1].VertexCount(), 3);
  EXPECT_EQ(shape->Meshes()[1].TriangleCount(), 1);
  ASSERT_EQ(shape->RenderGroupCount(), 1u);
  ASSERT_EQ(shape->OutlineCount(0), 1u);
  EXPECT_THAT(
      shape->Outline(0, 0),
      ElementsAre(VertexIndexPairEq({0, 0}), VertexIndexPairEq({0, 1}),
                  VertexIndexPairEq({1, 0}), VertexIndexPairEq({1, 1})));
}

TEST(PartitionedMeshTest, DecodePartitionedMeshRejectsNegativeOutlineValue) {
  for (const char* outline_pb :
       {"deltas: [ -2147483648 ]", "deltas: [ 0, -1 ]"}) {
    CodedModeledShape shape_proto;
    ASSERT_TRUE(TextFormat::ParseFromString(
        R"pb(
          meshes {
            x_stroke_space { deltas: [ 0, 1, 0 ] }
            y_stroke_space { deltas: [ 0, 0, 1 ] }
            triangle_index { deltas: [ 0, 1, 1 ] }
          }
          group_first_mesh_indices: [ 0 ]
          group_first_outline_indices: [ 0 ]
        )pb",
        &shape_proto));
    EncodeMeshFormat(MeshFormat(), *shape_proto.add_group_formats());
    ASSERT_TRUE(
        TextFormat::ParseFromString(outline_pb, shape_proto.add_outlines()));
    EXPECT_THAT(
        DecodePartitionedMesh(shape_proto, /*fill_missing_attributes=*/false),
        StatusIs(absl::StatusCode::kInvalidArgument,
                 HasSubstr("negative packed vertex index")));
  }
}

TEST(PartitionedMeshTest, EncodeAndDecodePartitionedMeshAtMaxMeshesPerGroup) {
  absl::StatusOr<Mesh> mesh =
      Mesh::Create(MeshFormat(), {{0, 1, 0}, {0, 0, 1}}, {0, 1, 2});
  ASSERT_THAT(mesh, IsOk());

  std::vector<Mesh> meshes(32768, *mesh);
  std::vector<VertexIndexPair> outline = {{0, 0}, {32767, 2}, {0, 2}};
  absl::StatusOr<PartitionedMesh> original =
      PartitionedMesh::FromMeshes(absl::MakeSpan(meshes), {outline});
  ASSERT_THAT(original, IsOk());

  CodedModeledShape shape_proto;
  EncodePartitionedMesh(*original, shape_proto);

  absl::StatusOr<PartitionedMesh> decoded =
      DecodePartitionedMesh(shape_proto, /*fill_missing_attributes=*/false);
  ASSERT_THAT(decoded, IsOk());
  ASSERT_EQ(decoded->OutlineCount(0), 1u);
  EXPECT_THAT(decoded->Outline(0, 0), ElementsAre(VertexIndexPairEq({0, 0}),
                                                  VertexIndexPairEq({32767, 2}),
                                                  VertexIndexPairEq({0, 2})));
}

TEST(PartitionedMeshTest, EncodePartitionedMeshWithTwoGroups) {
  absl::StatusOr<Mesh> mesh0 =
      Mesh::Create(MeshFormat(), {{0, 1, 1}, {0, 0, 1}}, {0, 1, 2});
  ASSERT_THAT(mesh0, IsOk());

  absl::StatusOr<Mesh> mesh1 =
      Mesh::Create(MeshFormat(), {{1, 0, 0}, {1, 1, 0}}, {0, 1, 2});
  ASSERT_THAT(mesh1, IsOk());

  absl::StatusOr<PartitionedMesh> shape = PartitionedMesh::FromMeshGroups(
      {{.meshes = absl::MakeConstSpan(&*mesh0, 1)},
       {.meshes = absl::MakeConstSpan(&*mesh1, 1)}});
  ASSERT_THAT(shape, IsOk());

  CodedModeledShape shape_proto;
  EncodePartitionedMesh(*shape, shape_proto);

  EXPECT_EQ(shape_proto.meshes_size(), 2u);
  EXPECT_EQ(shape_proto.outlines_size(), 0u);
  EXPECT_EQ(shape_proto.group_formats_size(), 2u);
  EXPECT_THAT(shape_proto.group_first_mesh_indices(), ElementsAre(0, 1));
  EXPECT_THAT(shape_proto.group_first_outline_indices(), ElementsAre(0, 0));
}

TEST(PartitionedMeshTest, DecodePartitionedMeshWithTwoGroups) {
  CodedModeledShape shape_proto;
  ASSERT_TRUE(TextFormat::ParseFromString(
      R"pb(
        meshes {
          x_stroke_space { deltas: [ 0, 1, 0 ] }
          y_stroke_space { deltas: [ 0, 0, 1 ] }
          triangle_index { deltas: [ 0, 1, 1 ] }
        }
        meshes {
          x_stroke_space { deltas: [ 1, -1, 0 ] }
          y_stroke_space { deltas: [ 1, 0, -1 ] }
          triangle_index { deltas: [ 0, 1, 1 ] }
        }
        outlines { deltas: [ 0, 1, 1 ] }
        outlines { deltas: [ 0, 2, -1 ] }
        group_formats {
          attribute_types: [ ATTR_TYPE_FLOAT2_PACKED_IN_ONE_FLOAT ]
          attribute_ids: [ ATTR_ID_POSITION ]
          attribute_component_counts: [ 2 ]
        }
        group_formats {
          attribute_types: [ ATTR_TYPE_FLOAT2_UNPACKED ]
          attribute_ids: [ ATTR_ID_POSITION ]
          attribute_component_counts: [ 2 ]
        }
        group_first_mesh_indices: [ 0, 1 ]
        group_first_outline_indices: [ 0, 1 ]
      )pb",
      &shape_proto));

  absl::StatusOr<PartitionedMesh> shape =
      DecodePartitionedMesh(shape_proto, /*fill_missing_attributes=*/false);
  ASSERT_THAT(shape, IsOk());

  ASSERT_EQ(shape->RenderGroupCount(), 2u);
  ASSERT_THAT(shape->RenderGroupFormat(0).Attributes(), SizeIs(1));
  EXPECT_EQ(shape->RenderGroupFormat(0).Attributes()[0].type,
            MeshFormat::AttributeType::kFloat2PackedInOneFloat);
  ASSERT_THAT(shape->RenderGroupFormat(1).Attributes(), SizeIs(1));
  EXPECT_EQ(shape->RenderGroupFormat(1).Attributes()[0].type,
            MeshFormat::AttributeType::kFloat2Unpacked);
  ASSERT_THAT(shape->RenderGroupMeshes(0), SizeIs(1));
  EXPECT_EQ(shape->RenderGroupMeshes(0)[0].VertexCount(), 3);
  EXPECT_EQ(shape->RenderGroupMeshes(0)[0].TriangleCount(), 1);
  ASSERT_THAT(shape->RenderGroupMeshes(1), SizeIs(1));
  EXPECT_EQ(shape->RenderGroupMeshes(1)[0].VertexCount(), 3);
  EXPECT_EQ(shape->RenderGroupMeshes(1)[0].TriangleCount(), 1);
  ASSERT_EQ(shape->OutlineCount(0), 1u);
  EXPECT_THAT(shape->Outline(0, 0),
              ElementsAre(VertexIndexPairEq({0, 0}), VertexIndexPairEq({0, 1}),
                          VertexIndexPairEq({0, 2})));
  ASSERT_EQ(shape->OutlineCount(1), 1u);
  EXPECT_THAT(shape->Outline(1, 0),
              ElementsAre(VertexIndexPairEq({0, 0}), VertexIndexPairEq({0, 2}),
                          VertexIndexPairEq({0, 1})));
}

TEST(PartitionedMeshTest, DecodePartitionedMeshFillsMissingRequiredAttributes) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInThreeUnsignedBytes_XY12, AttrId::kPosition}},
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  absl::StatusOr<Mesh> mesh =
      Mesh::Create(*format, {{0, 10, 0, 10}, {0, 0, 2, 2}}, {0, 1, 2, 2, 1, 3});
  ASSERT_THAT(mesh, IsOk());

  absl::StatusOr<PartitionedMesh> original =
      PartitionedMesh::FromMeshes(absl::MakeSpan(&*mesh, 1));
  ASSERT_THAT(original, IsOk());

  CodedModeledShape shape_proto;
  EncodePartitionedMesh(*original, shape_proto);

  absl::StatusOr<PartitionedMesh> decoded = DecodePartitionedMesh(shape_proto);
  ASSERT_THAT(decoded, IsOk());

  absl::StatusOr<MeshFormat> expected_format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInThreeUnsignedBytes_XY12, AttrId::kPosition},
       {AttrType::kFloat1PackedInOneUnsignedByte, AttrId::kOpacityShift},
       {AttrType::kFloat2PackedInThreeUnsignedBytes_XY12,
        AttrId::kSideDerivative},
       {AttrType::kFloat1PackedInOneUnsignedByte, AttrId::kSideLabel},
       {AttrType::kFloat2PackedInThreeUnsignedBytes_XY12,
        AttrId::kForwardDerivative},
       {AttrType::kFloat1PackedInOneUnsignedByte, AttrId::kForwardLabel}},
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(expected_format, IsOk());
  ASSERT_EQ(decoded->RenderGroupCount(), 1u);
  EXPECT_THAT(decoded->RenderGroupFormat(0), MeshFormatEq(*expected_format));
  ASSERT_THAT(decoded->RenderGroupMeshes(0), SizeIs(1));
  const Mesh& decoded_mesh = decoded->RenderGroupMeshes(0)[0];
  ASSERT_GE(decoded_mesh.VertexCount(), 4u);
  for (uint32_t v = 0; v < 4; ++v) {
    EXPECT_THAT(decoded_mesh.FloatVertexAttribute(v, 1).Values(),
                ElementsAre(FloatNear(0.0f, 1e-2f)));
    EXPECT_TRUE(decoded_mesh.FloatVertexAttribute(v, 3)[0] != 0.0f ||
                decoded_mesh.FloatVertexAttribute(v, 5)[0] != 0.0f);
  }
  ASSERT_EQ(decoded->OutlineCount(0), 1u);
  ASSERT_EQ(decoded->OutlineVertexCount(0, 0), 4u);
  std::vector<Point> outline_positions;
  for (uint32_t i = 0; i < decoded->OutlineVertexCount(0, 0); ++i) {
    outline_positions.push_back(decoded->OutlinePosition(0, 0, i));
  }
  EXPECT_THAT(outline_positions,
              UnorderedElementsAre(
                  PointNear({0, 0}, 1e-2f), PointNear({10, 0}, 1e-2f),
                  PointNear({10, 2}, 1e-2f), PointNear({0, 2}, 1e-2f)));
}

TEST(PartitionedMeshTest,
     DecodePartitionedMeshRejectsNudgeOverflowWhenFillingMissingAttributes) {
  // Include the four anti-aliasing attributes and omit `kOpacityShift` so
  // `DecodePartitionedMesh` merges and repacks the meshes without recomputing
  // outlines or derivatives.
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInThreeUnsignedBytes_XY12, AttrId::kPosition},
       {AttrType::kFloat2PackedInThreeUnsignedBytes_XY12,
        AttrId::kSideDerivative},
       {AttrType::kFloat1PackedInOneUnsignedByte, AttrId::kSideLabel},
       {AttrType::kFloat2PackedInThreeUnsignedBytes_XY12,
        AttrId::kForwardDerivative},
       {AttrType::kFloat1PackedInOneUnsignedByte, AttrId::kForwardLabel}},
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  const MeshFormat mesh_format = *std::move(format);

  constexpr float kFltMax = std::numeric_limits<float>::max();
  constexpr float kOffsetY = 0.1f * kFltMax;
  constexpr float kScaleX = 1.f / 4095.f;
  const float scale_y = (kFltMax - kOffsetY) / 4095.f;
  const float y_m1 = kOffsetY + 4094.f * scale_y;
  const float y_m2 = kOffsetY + 4093.f * scale_y;

  const std::vector<float> kZeros = {0.f, 0.f, 0.f};
  auto make_mesh = [&](const std::vector<float>& xs,
                       const std::vector<float>& ys) {
    return Mesh::Create(
        mesh_format, {xs, ys, kZeros, kZeros, kZeros, kZeros, kZeros, kZeros},
        {0, 1, 2});
  };
  absl::StatusOr<Mesh> flipped = make_mesh(
      {kScaleX, 2.f * kScaleX, 0.f},
      {y_m1 - 0.4f * scale_y, y_m2 + 0.4f * scale_y, y_m1 + 0.4f * scale_y});
  absl::StatusOr<Mesh> low =
      make_mesh({0.f, 0.5f, 1.f}, {kOffsetY, kOffsetY, kOffsetY});
  absl::StatusOr<Mesh> high =
      make_mesh({0.f, 0.5f, 1.f}, {kFltMax, kFltMax, kFltMax});
  ASSERT_THAT(flipped, IsOk());
  ASSERT_THAT(low, IsOk());
  ASSERT_THAT(high, IsOk());

  std::vector<Mesh> meshes = {*std::move(flipped), *std::move(low),
                              *std::move(high)};
  absl::StatusOr<PartitionedMesh> original =
      PartitionedMesh::FromMeshes(meshes);
  ASSERT_THAT(original, IsOk());

  CodedModeledShape shape_proto;
  EncodePartitionedMesh(*original, shape_proto);

  // Each mesh is valid individually, while combining them gives y-bounds
  // `[0.1f * FLT_MAX, FLT_MAX]` whose top quantized value overflows to `+inf`.
  EXPECT_THAT(
      DecodePartitionedMesh(shape_proto, /*fill_missing_attributes=*/true),
      StatusIs(absl::StatusCode::kInvalidArgument));
}

absl::StatusOr<Mesh> MakePackedStrokeMeshWithConstantZeroShifts() {
  const MeshFormat format = StrokeVertex::FullMeshFormat();
  const StrokeVertex::CustomPackingArray packing_params =
      StrokeVertex::MakeCustomPackingArray(format);
  const std::vector<float> zeros = {0.f, 0.f, 0.f};
  return Mesh::Create(format,
                      {
                          /*position_x=*/{0.f, 10.f, 5.f},
                          /*position_y=*/{0.f, 0.f, 10.f},
                          /*opacity_shift=*/zeros,
                          /*hcl_h=*/zeros,
                          /*hcl_c=*/zeros,
                          /*hcl_l=*/zeros,
                          /*side_derivative_x=*/{0.f, 1.f, -1.f},
                          /*side_derivative_y=*/{1.f, 0.f, -1.f},
                          /*side_label=*/{0.f, 127.f, -127.f},
                          /*forward_derivative_x=*/{1.f, 0.f, 0.f},
                          /*forward_derivative_y=*/{0.f, 1.f, 0.f},
                          /*forward_label=*/{-127.f, 0.f, 127.f},
                          /*surface_u=*/{0.f, 0.5f, 1.f},
                          /*surface_v=*/{0.f, 0.5f, 1.f},
                          /*paint_animation_offset=*/zeros,
                      },
                      /*triangle_indices=*/{0, 1, 2}, packing_params.Values());
}

void ExpectPreservedStrokeMesh(const PartitionedMesh& decoded,
                               const Mesh& expected_mesh) {
  ASSERT_EQ(decoded.RenderGroupCount(), 1u);
  EXPECT_TRUE(MeshFormat::IsPackedEquivalent(decoded.RenderGroupFormat(0),
                                             expected_mesh.Format()));
  ASSERT_THAT(decoded.RenderGroupMeshes(0), SizeIs(1));
  const Mesh& decoded_mesh = decoded.RenderGroupMeshes(0)[0];
  ASSERT_EQ(decoded_mesh.Format().Attributes().size(),
            expected_mesh.Format().Attributes().size());
  for (size_t i = 0; i < expected_mesh.Format().Attributes().size(); ++i) {
    EXPECT_THAT(decoded_mesh.VertexAttributeUnpackingParams(i),
                MeshAttributeCodingParamsEq(
                    expected_mesh.VertexAttributeUnpackingParams(i)))
        << "attribute index " << i;
  }
  EXPECT_THAT(decoded_mesh.VertexAttributeUnpackingParams(
                  StrokeVertex::kFullFormatAttributeIndices.opacity_shift),
              MeshAttributeCodingParamsEq(MeshAttributeCodingParams{
                  .components = {{.offset = -1.f, .scale = 2.f / 254.f}}}));
  EXPECT_THAT(decoded_mesh.VertexAttributeUnpackingParams(
                  StrokeVertex::kFullFormatAttributeIndices.hcl_shift),
              MeshAttributeCodingParamsEq(MeshAttributeCodingParams{
                  .components = {{.offset = -1.f, .scale = 2.f / 1022.f},
                                 {.offset = -1.f, .scale = 2.f / 1022.f},
                                 {.offset = -1.f, .scale = 2.f / 1022.f}}}));
  EXPECT_EQ(decoded_mesh.RawVertexData(), expected_mesh.RawVertexData());
  EXPECT_EQ(decoded_mesh.RawIndexData(), expected_mesh.RawIndexData());
  ASSERT_EQ(decoded.OutlineCount(0), 1u);
  EXPECT_THAT(decoded.Outline(0, 0),
              ElementsAre(VertexIndexPairEq({0, 0}), VertexIndexPairEq({0, 1}),
                          VertexIndexPairEq({0, 2})));
}

TEST(PartitionedMeshTest,
     EncodeAndDecodePartitionedMeshPreservesCustomPackingParams) {
  absl::StatusOr<Mesh> mesh = MakePackedStrokeMeshWithConstantZeroShifts();
  ASSERT_THAT(mesh, IsOk());

  std::vector<VertexIndexPair> outline = {{0, 0}, {0, 1}, {0, 2}};
  absl::StatusOr<PartitionedMesh> original =
      PartitionedMesh::FromMeshes(absl::MakeSpan(&*mesh, 1), {outline});
  ASSERT_THAT(original, IsOk());

  CodedModeledShape shape_proto;
  EncodePartitionedMesh(*original, shape_proto);

  for (bool fill_missing_attributes : {true, false}) {
    SCOPED_TRACE(fill_missing_attributes ? "fill_missing_attributes=true"
                                         : "fill_missing_attributes=false");
    absl::StatusOr<PartitionedMesh> decoded =
        DecodePartitionedMesh(shape_proto, fill_missing_attributes);
    ASSERT_THAT(decoded, IsOk());
    ExpectPreservedStrokeMesh(*decoded, *mesh);
  }
}

void DecodePartitionedMeshDoesNotCrashOnArbitraryInput(
    const CodedModeledShape& shape_proto) {
  DecodePartitionedMesh(shape_proto, /*fill_missing_attributes=*/true)
      .IgnoreError();
  DecodePartitionedMesh(shape_proto, /*fill_missing_attributes=*/false)
      .IgnoreError();
}
FUZZ_TEST(PartitionedMeshTest,
          DecodePartitionedMeshDoesNotCrashOnArbitraryInput);

// TODO: b/294865374 - Once we can reliably round-trip arbitrary packed-format
// meshes through serialization, add a fuzz test for round-tripping arbitrary
// packed-format PartitionedMesh instances.

}  // namespace
}  // namespace ink

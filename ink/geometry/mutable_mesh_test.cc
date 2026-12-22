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

#include "ink/geometry/mutable_mesh.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/container/inlined_vector.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "absl/types/span.h"
#include "ink/geometry/box.h"
#include "ink/geometry/fuzz_domains.h"
#include "ink/geometry/internal/mesh_packing.h"
#include "ink/geometry/mesh.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/mesh_packing_types.h"
#include "ink/geometry/mesh_test_helpers.h"
#include "ink/geometry/point.h"
#include "ink/geometry/triangle.h"
#include "ink/geometry/type_matchers.h"
#include "ink/types/small_array.h"

namespace ink {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::absl_testing::StatusIs;
using ::testing::Each;
using ::testing::ElementsAre;
using ::testing::ElementsAreArray;
using ::testing::FloatEq;
using ::testing::FloatNear;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::Not;
using ::testing::Pointwise;
using ::testing::SizeIs;

MATCHER(MeshTrianglesHaveNonNegativeArea,
        absl::StrCat("the mesh contains ", negation ? "one or more" : "no",
                     " triangles with negative area")) {
  for (uint32_t i = 0; i < arg.TriangleCount(); ++i) {
    Triangle t = arg.GetTriangle(i);
    if (t.SignedArea() < 0) {
      *result_listener << absl::Substitute(
          "Triangle {$0, $1, $2} at index $3 has negative area", t.p0, t.p1,
          t.p2, i);
      return false;
    }
  }
  return true;
}

TEST(MutableMeshTest, DefaultCtor) {
  MutableMesh mesh;
  EXPECT_EQ(mesh.VertexCount(), 0);
  EXPECT_EQ(mesh.TriangleCount(), 0);
  EXPECT_THAT(mesh.Format(), MeshFormatEq(MeshFormat()));
  EXPECT_EQ(mesh.VertexPositionAttributeIndex(), 0);
  // The default `MeshFormat` has an unpacked vertex stride of 8 bytes and an
  // unpacked index stride of 4 bytes.
  EXPECT_EQ(mesh.VertexStride(), 8);
  EXPECT_EQ(mesh.IndexStride(), 4);
}

TEST(MutableMeshTest, ConstructWithFormat) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);
  EXPECT_EQ(mesh.VertexCount(), 0);
  EXPECT_EQ(mesh.TriangleCount(), 0);
  EXPECT_THAT(mesh.Format(), MeshFormatEq(*format));
  EXPECT_EQ(mesh.VertexPositionAttributeIndex(), 1);
  EXPECT_EQ(mesh.VertexStride(), 28);
  EXPECT_EQ(mesh.IndexStride(), 2);
}

TEST(MutableMeshTest, AppendVertex) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({3, 4});

  EXPECT_EQ(mesh.VertexCount(), 1);
  EXPECT_EQ(mesh.VertexPosition(0), (Point{3, 4}));
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 0).Values(),
              ElementsAre(0, 0, 0, 0));
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 1).Values(), ElementsAre(3, 4));
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 2).Values(), ElementsAre(0));
}

TEST(MutableMeshTest, AppendMultipleVertices) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({3, 4});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({-4, 2});
  mesh.AppendVertex({10, 100});

  EXPECT_EQ(mesh.VertexCount(), 4);
  EXPECT_EQ(mesh.VertexPosition(0), (Point{3, 4}));
  EXPECT_EQ(mesh.VertexPosition(1), (Point{1, 0}));
  EXPECT_EQ(mesh.VertexPosition(2), (Point{-4, 2}));
  EXPECT_EQ(mesh.VertexPosition(3), (Point{10, 100}));
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 0).Values(),
              ElementsAre(0, 0, 0, 0));
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 1).Values(), ElementsAre(3, 4));
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 2).Values(), ElementsAre(0));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 0).Values(),
              ElementsAre(0, 0, 0, 0));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 1).Values(), ElementsAre(1, 0));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 2).Values(), ElementsAre(0));
  EXPECT_THAT(mesh.FloatVertexAttribute(2, 0).Values(),
              ElementsAre(0, 0, 0, 0));
  EXPECT_THAT(mesh.FloatVertexAttribute(2, 1).Values(), ElementsAre(-4, 2));
  EXPECT_THAT(mesh.FloatVertexAttribute(2, 2).Values(), ElementsAre(0));
  EXPECT_THAT(mesh.FloatVertexAttribute(3, 0).Values(),
              ElementsAre(0, 0, 0, 0));
  EXPECT_THAT(mesh.FloatVertexAttribute(3, 1).Values(), ElementsAre(10, 100));
  EXPECT_THAT(mesh.FloatVertexAttribute(3, 2).Values(), ElementsAre(0));
}

void CanStorePositionsInAnyMeshFormat(MeshFormat format,
                                      const std::vector<Point>& vertices) {
  MutableMesh mesh(format);
  for (Point vertex : vertices) {
    mesh.AppendVertex(vertex);
  }
  ASSERT_EQ(mesh.VertexCount(), vertices.size());
  for (size_t i = 0; i < vertices.size(); ++i) {
    EXPECT_THAT(mesh.VertexPosition(i), NanSensitivePointEq(vertices[i]));
  }
}
FUZZ_TEST(MutableMeshTest, CanStorePositionsInAnyMeshFormat)
    .WithDomains(ArbitraryMeshFormat(), fuzztest::VectorOf(ArbitraryPoint()));

TEST(MutableMeshTest, CloneEmptyMesh) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);
  MutableMesh mesh2 = mesh.Clone();
  EXPECT_EQ(mesh2.VertexCount(), 0);
  EXPECT_EQ(mesh2.TriangleCount(), 0);
  EXPECT_THAT(mesh2.Format(), MeshFormatEq(*format));
  EXPECT_EQ(mesh2.VertexPositionAttributeIndex(), 1);
  EXPECT_EQ(mesh2.VertexStride(), 28);
  EXPECT_EQ(mesh2.IndexStride(), 2);
}

TEST(MutableMeshTest, ClonedEmptyMeshModificationsAreUnique) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);
  MutableMesh mesh2 = mesh.Clone();

  mesh.AppendVertex({3, 4});

  EXPECT_EQ(mesh.VertexCount(), 1);
  EXPECT_EQ(mesh.VertexPosition(0), (Point{3, 4}));
  EXPECT_EQ(mesh2.VertexCount(), 0);

  mesh2.AppendVertex({1, 0});
  mesh2.AppendVertex({-4, 2});

  EXPECT_EQ(mesh.VertexCount(), 1);
  EXPECT_EQ(mesh.VertexPosition(0), (Point{3, 4}));
  EXPECT_EQ(mesh2.VertexCount(), 2);
  EXPECT_EQ(mesh2.VertexPosition(0), (Point{1, 0}));
  EXPECT_EQ(mesh2.VertexPosition(1), (Point{-4, 2}));
}

TEST(MutableMeshTest, CloneNonEmptyMesh) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({3, 4});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({-4, 2});
  mesh.AppendVertex({10, 100});

  MutableMesh mesh2 = mesh.Clone();
  EXPECT_EQ(mesh2.VertexCount(), 4);
  EXPECT_EQ(mesh2.VertexPosition(0), (Point{3, 4}));
  EXPECT_EQ(mesh2.VertexPosition(1), (Point{1, 0}));
  EXPECT_EQ(mesh2.VertexPosition(2), (Point{-4, 2}));
  EXPECT_EQ(mesh2.VertexPosition(3), (Point{10, 100}));
  EXPECT_THAT(mesh2.FloatVertexAttribute(0, 0).Values(),
              ElementsAre(0, 0, 0, 0));
  EXPECT_THAT(mesh2.FloatVertexAttribute(0, 1).Values(), ElementsAre(3, 4));
  EXPECT_THAT(mesh2.FloatVertexAttribute(0, 2).Values(), ElementsAre(0));
  EXPECT_THAT(mesh2.FloatVertexAttribute(1, 0).Values(),
              ElementsAre(0, 0, 0, 0));
  EXPECT_THAT(mesh2.FloatVertexAttribute(1, 1).Values(), ElementsAre(1, 0));
  EXPECT_THAT(mesh2.FloatVertexAttribute(1, 2).Values(), ElementsAre(0));
  EXPECT_THAT(mesh2.FloatVertexAttribute(2, 0).Values(),
              ElementsAre(0, 0, 0, 0));
  EXPECT_THAT(mesh2.FloatVertexAttribute(2, 1).Values(), ElementsAre(-4, 2));
  EXPECT_THAT(mesh2.FloatVertexAttribute(2, 2).Values(), ElementsAre(0));
  EXPECT_THAT(mesh2.FloatVertexAttribute(3, 0).Values(),
              ElementsAre(0, 0, 0, 0));
  EXPECT_THAT(mesh2.FloatVertexAttribute(3, 1).Values(), ElementsAre(10, 100));
  EXPECT_THAT(mesh2.FloatVertexAttribute(3, 2).Values(), ElementsAre(0));
}

TEST(MutableMeshTest, ClonedNonEmptyMeshModificationsAreUnique) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);
  mesh.AppendVertex({10, 100});
  MutableMesh mesh2 = mesh.Clone();

  mesh.AppendVertex({3, 4});

  EXPECT_EQ(mesh.VertexCount(), 2);
  EXPECT_EQ(mesh.VertexPosition(0), (Point{10, 100}));
  EXPECT_EQ(mesh.VertexPosition(1), (Point{3, 4}));
  EXPECT_EQ(mesh2.VertexCount(), 1);
  EXPECT_EQ(mesh2.VertexPosition(0), (Point{10, 100}));

  mesh2.AppendVertex({1, 0});
  mesh2.AppendVertex({-4, 2});

  EXPECT_EQ(mesh.VertexCount(), 2);
  EXPECT_EQ(mesh.VertexPosition(0), (Point{10, 100}));
  EXPECT_EQ(mesh.VertexPosition(1), (Point{3, 4}));
  EXPECT_EQ(mesh2.VertexCount(), 3);
  EXPECT_EQ(mesh2.VertexPosition(0), (Point{10, 100}));
  EXPECT_EQ(mesh2.VertexPosition(1), (Point{1, 0}));
  EXPECT_EQ(mesh2.VertexPosition(2), (Point{-4, 2}));
}

TEST(MutableMeshTest, ClearEmptyMesh) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);
  EXPECT_EQ(mesh.VertexCount(), 0);
  mesh.Clear();
  EXPECT_EQ(mesh.VertexCount(), 0);
  EXPECT_THAT(mesh.Format(), MeshFormatEq(*format));
}

TEST(MutableMeshTest, ClearNonEmptyMesh) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({3, 4});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({-4, 2});
  mesh.AppendVertex({10, 100});
  EXPECT_EQ(mesh.VertexCount(), 4);

  mesh.Clear();
  EXPECT_EQ(mesh.VertexCount(), 0);
  EXPECT_THAT(mesh.Format(), MeshFormatEq(*format));
}

TEST(MutableMeshTest, ResetEmptyMesh) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh;
  EXPECT_EQ(mesh.VertexCount(), 0);
  EXPECT_THAT(mesh.Format(), Not(MeshFormatEq(*format)));

  mesh.Reset(*format);
  EXPECT_EQ(mesh.VertexCount(), 0);
  EXPECT_THAT(mesh.Format(), MeshFormatEq(*format));
}

TEST(MutableMeshTest, ResetNonEmptyMesh) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh;

  mesh.AppendVertex({3, 4});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({-4, 2});
  mesh.AppendVertex({10, 100});
  EXPECT_EQ(mesh.VertexCount(), 4);
  EXPECT_THAT(mesh.Format(), Not(MeshFormatEq(*format)));

  mesh.Reset(*format);
  EXPECT_EQ(mesh.VertexCount(), 0);
  EXPECT_THAT(mesh.Format(), MeshFormatEq(*format));
}

TEST(MutableMeshTest, SetVertexPosition) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({3, 4});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({-4, 2});

  mesh.SetVertexPosition(1, {10, 20});
  mesh.SetVertexPosition(2, {20, 30});

  EXPECT_EQ(mesh.VertexCount(), 3);
  EXPECT_EQ(mesh.VertexPosition(1), (Point{10, 20}));
  EXPECT_EQ(mesh.VertexPosition(2), (Point{20, 30}));
}

TEST(MutableMeshTest, SetFloatVertexAttribute) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({3, 4});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({-4, 2});

  mesh.SetFloatVertexAttribute(0, 2, {5});
  mesh.SetFloatVertexAttribute(2, 0, {3, 4, 5, 6});

  EXPECT_THAT(mesh.FloatVertexAttribute(0, 2).Values(), ElementsAre(5));
  EXPECT_THAT(mesh.FloatVertexAttribute(2, 0).Values(),
              ElementsAre(3, 4, 5, 6));
}

TEST(MutableMeshTest, SetFloatVertexAttributeBytePacked) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{MeshFormat::AttributeType::kFloat2PackedInOneFloat,
        MeshFormat::AttributeId::kPosition},
       {MeshFormat::AttributeType::kFloat1PackedInOneUnsignedByte,
        MeshFormat::AttributeId::kCustom0}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({-1, 3});

  mesh.SetFloatVertexAttribute(0, 1, {9});

  EXPECT_EQ(mesh.VertexPosition(0), (Point{-1, 3}));
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 1).Values(), ElementsAre(9));
}

TEST(MutableMeshTest, VertexAccessorsAlternateFormat) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat3PackedInTwoFloats,
                           MeshFormat::AttributeId::kTexture}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({5, 10});
  mesh.SetFloatVertexAttribute(0, 1, {2, 4, 6});

  EXPECT_EQ(mesh.VertexPosition(0), (Point{5, 10}));
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 1).Values(), ElementsAre(2, 4, 6));
}

TEST(MutableMeshTest, AppendTriangleIndices) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendTriangleIndices({0, 1, 2});

  EXPECT_EQ(mesh.TriangleCount(), 1);
  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
}

TEST(MutableMeshTest, AppendMultipleTriangles) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendTriangleIndices({0, 1, 2});
  mesh.AppendTriangleIndices({3, 5, 7});
  mesh.AppendTriangleIndices({2, 3, 1});
  mesh.AppendTriangleIndices({4, 5, 7});

  EXPECT_EQ(mesh.TriangleCount(), 4);
  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(mesh.TriangleIndices(1), ElementsAre(3, 5, 7));
  EXPECT_THAT(mesh.TriangleIndices(2), ElementsAre(2, 3, 1));
  EXPECT_THAT(mesh.TriangleIndices(3), ElementsAre(4, 5, 7));
}

TEST(MutableMeshTest, SetTriangleIndices) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendTriangleIndices({0, 1, 2});
  mesh.AppendTriangleIndices({3, 5, 7});
  mesh.AppendTriangleIndices({2, 3, 1});

  mesh.SetTriangleIndices(1, {7, 8, 9});

  EXPECT_EQ(mesh.TriangleCount(), 3);
  EXPECT_THAT(mesh.TriangleIndices(1), ElementsAre(7, 8, 9));
}

TEST(MutableMeshTest, InsertTriangleIndices) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendTriangleIndices({0, 1, 2});
  mesh.AppendTriangleIndices({3, 5, 7});
  mesh.AppendTriangleIndices({2, 3, 1});

  mesh.InsertTriangleIndices(1, {7, 8, 9});

  EXPECT_EQ(mesh.TriangleCount(), 4);
  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(mesh.TriangleIndices(1), ElementsAre(7, 8, 9));
  EXPECT_THAT(mesh.TriangleIndices(2), ElementsAre(3, 5, 7));
  EXPECT_THAT(mesh.TriangleIndices(3), ElementsAre(2, 3, 1));
}

TEST(MutableMeshTest, InsertTriangleIndicesAtEnd) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendTriangleIndices({0, 1, 2});
  mesh.AppendTriangleIndices({3, 5, 7});

  mesh.InsertTriangleIndices(2, {7, 8, 9});

  EXPECT_EQ(mesh.TriangleCount(), 3);
  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(mesh.TriangleIndices(1), ElementsAre(3, 5, 7));
  EXPECT_THAT(mesh.TriangleIndices(2), ElementsAre(7, 8, 9));
}

TEST(MutableMeshTest, ResizeEnlargingMesh) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({3, 4});
  mesh.SetFloatVertexAttribute(0, 0, {3, 4, 5, 6});
  mesh.SetFloatVertexAttribute(0, 2, {5});

  mesh.AppendTriangleIndices({0, 1, 2});
  mesh.AppendTriangleIndices({3, 5, 7});

  ASSERT_EQ(mesh.VertexCount(), 1);
  ASSERT_EQ(mesh.TriangleCount(), 2);
  mesh.Resize(2, 4);

  EXPECT_EQ(mesh.VertexCount(), 2);
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 0).Values(),
              ElementsAre(3, 4, 5, 6));
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 1).Values(), ElementsAre(3, 4));
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 2).Values(), ElementsAre(5));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 0).Values(),
              ElementsAre(0, 0, 0, 0));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 1).Values(), ElementsAre(0, 0));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 2).Values(), ElementsAre(0));

  EXPECT_EQ(mesh.TriangleCount(), 4);
  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(mesh.TriangleIndices(1), ElementsAre(3, 5, 7));
  EXPECT_THAT(mesh.TriangleIndices(2), ElementsAre(0, 0, 0));
  EXPECT_THAT(mesh.TriangleIndices(3), ElementsAre(0, 0, 0));
}

TEST(MutableMeshTest, ResizeShrinkingMesh) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({3, 4});
  mesh.AppendVertex({1, 5});
  mesh.AppendVertex({-4, 2});
  mesh.SetFloatVertexAttribute(0, 2, {5});
  mesh.SetFloatVertexAttribute(1, 2, {8});
  mesh.SetFloatVertexAttribute(2, 0, {3, 4, 5, 6});

  mesh.AppendTriangleIndices({0, 1, 2});
  mesh.AppendTriangleIndices({3, 5, 7});

  ASSERT_EQ(mesh.VertexCount(), 3);
  ASSERT_EQ(mesh.TriangleCount(), 2);
  mesh.Resize(2, 1);

  EXPECT_EQ(mesh.VertexCount(), 2);
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 1).Values(), ElementsAre(3, 4));
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 2).Values(), ElementsAre(5));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 1).Values(), ElementsAre(1, 5));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 2).Values(), ElementsAre(8));

  EXPECT_EQ(mesh.TriangleCount(), 1);
  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
}

TEST(MutableMeshTest, ValidateTrianglesValidCase) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({0, 0});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({2, 0});
  mesh.AppendVertex({0, 1});
  mesh.AppendVertex({1, 1});
  mesh.AppendVertex({2, 1});
  mesh.AppendTriangleIndices({0, 4, 3});
  mesh.AppendTriangleIndices({0, 1, 4});
  mesh.AppendTriangleIndices({1, 5, 4});
  mesh.AppendTriangleIndices({1, 2, 5});

  EXPECT_THAT(mesh.ValidateTriangles(), IsOk());
}

TEST(MutableMeshTest, ValidateTrianglesNonExistentVertex) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({0, 0});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({2, 0});
  mesh.AppendVertex({0, 1});
  mesh.AppendVertex({1, 1});
  mesh.AppendVertex({2, 1});
  mesh.AppendTriangleIndices({0, 4, 3});
  mesh.AppendTriangleIndices({0, 1, 4});
  mesh.AppendTriangleIndices({1, 6, 4});
  mesh.AppendTriangleIndices({1, 2, 5});

  EXPECT_THAT(mesh.ValidateTriangles(),
              StatusIs(absl::StatusCode::kFailedPrecondition,
                       HasSubstr("non-existent vertex")));
}

TEST(MutableMeshTest, ValidateTrianglesAllowsTrianglesWithNegativeArea) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({0, 0});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({2, 0});
  mesh.AppendVertex({0, 1});
  mesh.AppendVertex({1, 1});
  mesh.AppendVertex({2, 1});
  mesh.AppendTriangleIndices({0, 4, 3});
  mesh.AppendTriangleIndices({0, 1, 4});
  mesh.AppendTriangleIndices({1, 4, 5});
  mesh.AppendTriangleIndices({1, 2, 5});

  EXPECT_THAT(mesh.ValidateTriangles(), IsOk());
}

TEST(MutableMeshTest, ValidateTrianglesRepeatedVertex) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({0, 0});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({2, 0});
  mesh.AppendVertex({0, 1});
  mesh.AppendVertex({1, 1});
  mesh.AppendVertex({2, 1});
  mesh.AppendTriangleIndices({0, 4, 3});
  mesh.AppendTriangleIndices({0, 1, 4});
  mesh.AppendTriangleIndices({1, 4, 4});
  mesh.AppendTriangleIndices({1, 2, 5});

  EXPECT_THAT(mesh.ValidateTriangles(),
              StatusIs(absl::StatusCode::kFailedPrecondition,
                       HasSubstr("does not refer to three distinct vertices")));
}

TEST(MutableMeshTest, ValidateTrianglesDoesNotDetectExtraVertices) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({0, 0});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({2, 0});
  mesh.AppendVertex({0, 1});
  mesh.AppendVertex({1, 1});
  mesh.AppendVertex({2, 1});
  mesh.AppendVertex({3, 3});
  mesh.AppendTriangleIndices({0, 4, 3});
  mesh.AppendTriangleIndices({0, 1, 4});
  mesh.AppendTriangleIndices({1, 5, 4});
  mesh.AppendTriangleIndices({1, 2, 5});

  EXPECT_THAT(mesh.ValidateTriangles(), IsOk());
}

TEST(MutableMeshTest, GetTriangle) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({0, 0});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({0, 1});
  mesh.AppendVertex({1, 1});
  mesh.AppendTriangleIndices({0, 1, 2});
  mesh.AppendTriangleIndices({1, 3, 2});

  EXPECT_EQ(mesh.GetTriangle(0),
            (Triangle{.p0 = {0, 0}, .p1 = {1, 0}, .p2 = {0, 1}}));
  EXPECT_EQ(mesh.GetTriangle(1),
            (Triangle{.p0 = {1, 0}, .p1 = {1, 1}, .p2 = {0, 1}}));
}

TEST(MutableMeshTest, TriangleAccessorsAlternateFormat) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kPosition}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);
  mesh.AppendVertex({0, 0});
  mesh.AppendVertex({2, 0});
  mesh.AppendVertex({4, 0});
  mesh.AppendVertex({1, 1});
  mesh.AppendVertex({3, 1});

  mesh.AppendTriangleIndices({0, 1, 3});
  mesh.AppendTriangleIndices({1, 2, 5});
  mesh.InsertTriangleIndices(1, {1, 4, 3});
  mesh.SetTriangleIndices(2, {1, 2, 4});

  EXPECT_EQ(mesh.TriangleCount(), 3);
  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 3));
  EXPECT_THAT(mesh.TriangleIndices(1), ElementsAre(1, 4, 3));
  EXPECT_THAT(mesh.TriangleIndices(2), ElementsAre(1, 2, 4));
  EXPECT_EQ(mesh.GetTriangle(0),
            (Triangle{.p0 = {0, 0}, .p1 = {2, 0}, .p2 = {1, 1}}));
  EXPECT_EQ(mesh.GetTriangle(1),
            (Triangle{.p0 = {2, 0}, .p1 = {3, 1}, .p2 = {1, 1}}));
  EXPECT_EQ(mesh.GetTriangle(2),
            (Triangle{.p0 = {2, 0}, .p1 = {4, 0}, .p2 = {3, 1}}));
}

template <typename T>
std::vector<std::byte> CopyToBytes(absl::Span<const T> t_data) {
  std::vector<std::byte> byte_data(sizeof(T) * t_data.size());
  std::memcpy(byte_data.data(), t_data.data(), byte_data.size());
  return byte_data;
}

TEST(MutableMeshTest, RawVertexDataWhenEmpty) {
  MutableMesh mesh;
  EXPECT_TRUE(mesh.RawVertexData().empty());
}

TEST(MutableMeshTest, RawVertexDataWhenNonEmpty) {
  MutableMesh mesh;
  mesh.AppendVertex({4, 9});
  std::vector<std::byte> vertex_byte_data_1 = CopyToBytes<float>({4, 9});
  EXPECT_THAT(mesh.RawVertexData(), ElementsAreArray(vertex_byte_data_1));

  mesh.AppendVertex({3, 5});
  std::vector<std::byte> vertex_byte_data_2 = CopyToBytes<float>({4, 9, 3, 5});
  EXPECT_THAT(mesh.RawVertexData(), ElementsAreArray(vertex_byte_data_2));
}

TEST(MutableMeshTest, RawVertexDataWhenNonEmptyWithDifferentFormat) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({4, 9});
  mesh.AppendVertex({3, 5});

  std::vector<std::byte> vertex_byte_data_1 =
      CopyToBytes<float>({0, 0, 0, 0, 4, 9, 0, 0, 0, 0, 0, 3, 5, 0});
  EXPECT_THAT(mesh.RawVertexData(), ElementsAreArray(vertex_byte_data_1));

  mesh.SetFloatVertexAttribute(0, 0, {3, 4, 5, 6});
  mesh.SetFloatVertexAttribute(1, 2, {2});

  std::vector<std::byte> vertex_byte_data_2 =
      CopyToBytes<float>({3, 4, 5, 6, 4, 9, 0, 0, 0, 0, 0, 3, 5, 2});
  EXPECT_THAT(mesh.RawVertexData(), ElementsAreArray(vertex_byte_data_2));
}

TEST(MutableMeshTest, RawIndexDataWhenEmpty) {
  MutableMesh mesh;
  EXPECT_TRUE(mesh.RawIndexData().empty());
}

TEST(MutableMeshTest, RawIndexDataWhenNonEmpty) {
  MutableMesh mesh;
  mesh.AppendVertex({0, 0});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({0, 1});
  mesh.AppendVertex({1, 1});

  mesh.AppendTriangleIndices({0, 1, 2});
  std::vector<std::byte> index_byte_data_1 = CopyToBytes<uint32_t>({0, 1, 2});
  EXPECT_THAT(mesh.RawIndexData(), ElementsAreArray(index_byte_data_1));

  mesh.AppendTriangleIndices({1, 3, 2});
  std::vector<std::byte> index_byte_data_2 =
      CopyToBytes<uint32_t>({0, 1, 2, 1, 3, 2});
  EXPECT_THAT(mesh.RawIndexData(), ElementsAreArray(index_byte_data_2));
}

TEST(MutableMeshTest, RawIndexDataWhenNonEmptyWithDifferentFormat) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({0, 0});
  mesh.AppendVertex({1, 0});
  mesh.AppendVertex({0, 1});
  mesh.AppendVertex({1, 1});

  mesh.AppendTriangleIndices({0, 1, 2});
  std::vector<std::byte> index_byte_data_1 = CopyToBytes<uint16_t>({0, 1, 2});
  EXPECT_THAT(mesh.RawIndexData(), ElementsAreArray(index_byte_data_1));

  mesh.AppendTriangleIndices({1, 3, 2});
  std::vector<std::byte> index_byte_data_2 =
      CopyToBytes<uint16_t>({0, 1, 2, 1, 3, 2});
  EXPECT_THAT(mesh.RawIndexData(), ElementsAreArray(index_byte_data_2));
}

TEST(MutableMeshTest, FromMeshDefaultFormat) {
  absl::StatusOr<Mesh> mesh = Mesh::Create(MeshFormat(),
                                           {// Position
                                            {1, 2, 3, 4},
                                            {5, 6, 7, 8}},
                                           // Triangles
                                           {0, 1, 2,  //
                                            0, 2, 3});
  ASSERT_THAT(mesh, IsOk());

  MutableMesh mutable_mesh = MutableMesh::FromMesh(*mesh);

  EXPECT_THAT(mutable_mesh.Format(), MeshFormatEq(MeshFormat()));
  EXPECT_EQ(mutable_mesh.VertexCount(), 4);
  EXPECT_EQ(mutable_mesh.TriangleCount(), 2);
  EXPECT_EQ(mutable_mesh.VertexPosition(0), (Point{1, 5}));
  EXPECT_EQ(mutable_mesh.VertexPosition(1), (Point{2, 6}));
  EXPECT_EQ(mutable_mesh.VertexPosition(2), (Point{3, 7}));
  EXPECT_EQ(mutable_mesh.VertexPosition(3), (Point{4, 8}));
  EXPECT_THAT(mutable_mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(mutable_mesh.TriangleIndices(1), ElementsAre(0, 2, 3));
}

TEST(MutableMeshTest, FromMeshCustomFormat) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  absl::StatusOr<Mesh> mesh = Mesh::Create(*format,
                                           {// Color
                                            {.1, .3, .5, .9},
                                            {1, 0, .75, .125},
                                            {.3, .7, .4, .5},
                                            {1, 0, 1, 0},
                                            // Position
                                            {1, 2, 3, 4},
                                            {5, 6, 7, 8},
                                            // Custom attribute
                                            {100, 0, 200, 400}},
                                           // Triangles
                                           {0, 1, 2,  //
                                            0, 2, 3});
  ASSERT_THAT(mesh, IsOk());

  MutableMesh mutable_mesh = MutableMesh::FromMesh(*mesh);

  EXPECT_THAT(mutable_mesh.Format(), MeshFormatEq(*format));
  EXPECT_EQ(mutable_mesh.VertexCount(), 4);
  EXPECT_EQ(mutable_mesh.TriangleCount(), 2);
  EXPECT_EQ(mutable_mesh.VertexPosition(0), (Point{1, 5}));
  EXPECT_EQ(mutable_mesh.VertexPosition(1), (Point{2, 6}));
  EXPECT_EQ(mutable_mesh.VertexPosition(2), (Point{3, 7}));
  EXPECT_EQ(mutable_mesh.VertexPosition(3), (Point{4, 8}));
  EXPECT_THAT(mutable_mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(mutable_mesh.TriangleIndices(1), ElementsAre(0, 2, 3));

  // The maximum error values for each color are 6.35e-3, 7.94e-3, 3.17e-3, and
  // 7.94e-3.
  EXPECT_THAT(mutable_mesh.FloatVertexAttribute(0, 0).Values(),
              Pointwise(FloatNear(0.008), std::vector<float>{.1, 1, .3, 1}));
  EXPECT_THAT(mutable_mesh.FloatVertexAttribute(1, 0).Values(),
              Pointwise(FloatNear(0.008), std::vector<float>{.3, 0, .7, 0}));
  EXPECT_THAT(mutable_mesh.FloatVertexAttribute(2, 0).Values(),
              Pointwise(FloatNear(0.008), std::vector<float>{.5, .75, .4, 1}));
  EXPECT_THAT(mutable_mesh.FloatVertexAttribute(3, 0).Values(),
              Pointwise(FloatNear(0.008), std::vector<float>{.9, .125, .5, 0}));

  // The custom attribute is stored unpacked, so there is no error.
  EXPECT_THAT(mutable_mesh.FloatVertexAttribute(0, 2).Values(),
              ElementsAre(100));
  EXPECT_THAT(mutable_mesh.FloatVertexAttribute(1, 2).Values(), ElementsAre(0));
  EXPECT_THAT(mutable_mesh.FloatVertexAttribute(2, 2).Values(),
              ElementsAre(200));
  EXPECT_THAT(mutable_mesh.FloatVertexAttribute(3, 2).Values(),
              ElementsAre(400));
}

TEST(MutableMeshTest, FromMeshCopiesAllIndexBytes) {
  // In order to test that all bytes are copied from the index, we a vertex
  // whose index has a least one `1` in each byte, the smallest of which is
  // 0x0101 (257 in decimal).
  std::vector<float> position_placeholder(258, 0);
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kPosition}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  absl::StatusOr<Mesh> mesh =
      Mesh::Create(*format,
                   {// Position
                    position_placeholder, position_placeholder},
                   // Triangles
                   {0, 1, 0x0101});
  ASSERT_THAT(mesh, IsOk());

  MutableMesh mutable_mesh = MutableMesh::FromMesh(*mesh);

  EXPECT_THAT(mutable_mesh.TriangleIndices(0), ElementsAre(0, 1, 0x0101));
}

TEST(MutableMeshTest, AsMeshesEmpty) {
  auto empty_meshes = MutableMesh().AsMeshes();
  ASSERT_THAT(empty_meshes, IsOk());
  EXPECT_THAT(*empty_meshes, IsEmpty());
}

TEST(MutableMeshtest, AsMeshesEmptyWithFormat) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  EXPECT_THAT(MutableMesh(*format).AsMeshes(), IsOkAndHolds(IsEmpty()));
}

TEST(MutableMeshTest, AsMeshesDefaultFormat) {
  MutableMesh mutable_mesh;
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({2, 0});
  mutable_mesh.AppendVertex({1, 1});
  mutable_mesh.AppendVertex({3, 2});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({1, 3, 2});

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mutable_mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  const Mesh& mesh = (*meshes)[0];

  EXPECT_THAT(mesh.Format(), MeshFormatEq(MeshFormat()));
  ASSERT_EQ(mesh.VertexCount(), 4);
  ASSERT_EQ(mesh.TriangleCount(), 2);

  EXPECT_THAT(mesh.VertexPosition(0), PointEq({0, 0}));
  EXPECT_THAT(mesh.VertexPosition(1), PointEq({2, 0}));
  EXPECT_THAT(mesh.VertexPosition(2), PointEq({1, 1}));
  EXPECT_THAT(mesh.VertexPosition(3), PointEq({3, 2}));
  EXPECT_THAT(mesh.Bounds(),
              BoxAccumulatorEq(Box::FromTwoPoints({0, 0}, {3, 2})));
  EXPECT_THAT(
      mesh.AttributeBounds(0),
      Optional(MeshAttributeBoundsEq({.minimum = {0, 0}, .maximum = {3, 2}})));

  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(mesh.TriangleIndices(1), ElementsAre(1, 3, 2));
}

TEST(MutableMeshTest, AsMeshesCustomFormat) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mutable_mesh(*format);

  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({2, 0});
  mutable_mesh.AppendVertex({1, 1});
  mutable_mesh.AppendVertex({3, 2});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({1, 3, 2});
  mutable_mesh.SetFloatVertexAttribute(0, 0, {1, 0, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(1, 0, {0, 1, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(2, 0, {0, 0, 1, 1});
  mutable_mesh.SetFloatVertexAttribute(3, 0, {0.5, 0.5, 0.5, 0.5});
  mutable_mesh.SetFloatVertexAttribute(0, 2, {5});
  mutable_mesh.SetFloatVertexAttribute(1, 2, {15});
  mutable_mesh.SetFloatVertexAttribute(2, 2, {-5});
  mutable_mesh.SetFloatVertexAttribute(3, 2, {25});

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mutable_mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  const Mesh& mesh = (*meshes)[0];

  EXPECT_THAT(mesh.Format(), MeshFormatEq(*format));
  ASSERT_EQ(mesh.VertexCount(), 4);
  ASSERT_EQ(mesh.TriangleCount(), 2);
  // The maximum error for position is 0.5 * 3 / 4095 ~= 3.67e-4.
  EXPECT_THAT(mesh.VertexPosition(0), PointNear({0, 0}, 3.67e-4));
  EXPECT_THAT(mesh.VertexPosition(1), PointNear({2, 0}, 3.67e-4));
  EXPECT_THAT(mesh.VertexPosition(2), PointNear({1, 1}, 3.67e-4));
  EXPECT_THAT(mesh.VertexPosition(3), PointNear({3, 2}, 3.67e-4));
  EXPECT_THAT(mesh.Bounds(),
              BoxAccumulatorNear(Box::FromTwoPoints({0, 0}, {3, 2}), 3.67e-4));
  EXPECT_THAT(mesh.AttributeBounds(1),
              Optional(MeshAttributeBoundsNear(
                  {.minimum = {0, 0}, .maximum = {3, 2}}, 3.67e-4)));
  // The maximum error for color is 0.5 * 1 / 63 ~= 7.94e-3.
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 0).Values(),
              Pointwise(FloatNear(7.94e-3), std::vector{1, 0, 0, 1}));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 0).Values(),
              Pointwise(FloatNear(7.94e-3), std::vector{0, 1, 0, 1}));
  EXPECT_THAT(mesh.FloatVertexAttribute(2, 0).Values(),
              Pointwise(FloatNear(7.94e-3), std::vector{0, 0, 1, 1}));
  EXPECT_THAT(mesh.FloatVertexAttribute(3, 0).Values(),
              Pointwise(FloatNear(7.94e-3), std::vector{0.5, 0.5, 0.5, 0.5}));
  EXPECT_THAT(
      mesh.AttributeBounds(0),
      Optional(MeshAttributeBoundsNear(
          {.minimum = {0, 0, 0, 0.5}, .maximum = {1, 1, 1, 1}}, 7.94e-3)));
  // The custom attribute is stored unpacked, an so has no error.
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 2).Values(), ElementsAre(5));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 2).Values(), ElementsAre(15));
  EXPECT_THAT(mesh.FloatVertexAttribute(2, 2).Values(), ElementsAre(-5));
  EXPECT_THAT(mesh.FloatVertexAttribute(3, 2).Values(), ElementsAre(25));
  EXPECT_THAT(
      mesh.AttributeBounds(2),
      Optional(MeshAttributeBoundsEq({.minimum = {-5}, .maximum = {25}})));

  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(mesh.TriangleIndices(1), ElementsAre(1, 3, 2));
}

TEST(MutableMeshTest, AsMeshesExcludesUnusedVertices) {
  MutableMesh mutable_mesh;
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({1, -1});
  mutable_mesh.AppendVertex({2, 0});
  mutable_mesh.AppendVertex({3, -1});
  mutable_mesh.AppendVertex({4, 0});
  mutable_mesh.AppendVertex({1, 1});
  mutable_mesh.AppendVertex({3, 1});
  mutable_mesh.AppendTriangleIndices({0, 2, 5});
  mutable_mesh.AppendTriangleIndices({2, 6, 5});
  mutable_mesh.AppendTriangleIndices({2, 4, 6});

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mutable_mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  const Mesh& mesh = (*meshes)[0];

  EXPECT_THAT(mesh.Format(), MeshFormatEq(MeshFormat()));
  ASSERT_EQ(mesh.VertexCount(), 5);
  ASSERT_EQ(mesh.TriangleCount(), 3);
  // Vertices at indices 1 and 3 in the original mesh we skipped, so the
  // remaining vertices get remapped to new indices:
  // 0 -> 0
  // 2 -> 1
  // 4 -> 4
  // 5 -> 2
  // 6 -> 3
  EXPECT_THAT(mesh.VertexPosition(0), PointEq({0, 0}));
  EXPECT_THAT(mesh.VertexPosition(1), PointEq({2, 0}));
  EXPECT_THAT(mesh.VertexPosition(2), PointEq({1, 1}));
  EXPECT_THAT(mesh.VertexPosition(3), PointEq({3, 1}));
  EXPECT_THAT(mesh.VertexPosition(4), PointEq({4, 0}));
  EXPECT_THAT(mesh.Bounds(),
              BoxAccumulatorEq(Box::FromTwoPoints({0, 0}, {4, 1})));
  EXPECT_THAT(
      mesh.AttributeBounds(0),
      Optional(MeshAttributeBoundsEq({.minimum = {0, 0}, .maximum = {4, 1}})));

  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(mesh.TriangleIndices(1), ElementsAre(1, 3, 2));
  EXPECT_THAT(mesh.TriangleIndices(2), ElementsAre(1, 4, 3));
}

TEST(MutableMeshTest, AsMeshes16BitReturnsMultiplePartitionsForLargeMesh) {
  // The maximum number of vertices for a 16-bit index is 65536, so 1e5
  // triangles will give us two meshes.
  MutableMesh mutable_mesh = MakeStraightLineMutableMesh(1e5);

  // The resulting meshes will still be triangle strips, and so will have two
  // more vertices than triangles.
  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mutable_mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(2)));
  const Mesh& mesh1 = (*meshes)[0];
  const Mesh& mesh2 = (*meshes)[1];

  EXPECT_THAT(mesh1.Format(), MeshFormatEq(MeshFormat()));
  EXPECT_THAT(mesh2.Format(), MeshFormatEq(MeshFormat()));
  // The first mesh has the maximum number of vertices (2^16).
  EXPECT_EQ(mesh1.VertexCount(), 65536);
  EXPECT_EQ(mesh1.TriangleCount(), 65534);
  EXPECT_THAT(mesh1.Bounds(),
              BoxAccumulatorEq(Box::FromTwoPoints({0, -1}, {65535, 0})));
  // The second mesh has the remainder, plus two that overlap
  // ((1e5 + 2) - 2^16 + 2).
  EXPECT_EQ(mesh2.VertexCount(), 34468);
  EXPECT_EQ(mesh2.TriangleCount(), 34466);
  EXPECT_THAT(mesh2.Bounds(),
              BoxAccumulatorEq(Box::FromTwoPoints({65534, -1}, {100001, 0})));
}

TEST(MutableMeshTest, AsMeshesPartitionsUseSameUnpackingParams) {
  MutableMesh mutable_mesh =
      MakeStraightLineMutableMesh(1e5, MakeSinglePackedPositionFormat());
  // The `MutableMesh`'s bounds are (0, -1) -> (99999, 0), and we have 12 bits
  // of precision per component.
  MeshAttributeCodingParams expected_unpacking_params{
      .components = {{.offset = 0, .scale = 100001. / 4095},
                     {.offset = -1, .scale = 1. / 4095}}};

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mutable_mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(2)));
  const Mesh& mesh1 = (*meshes)[0];
  const Mesh& mesh2 = (*meshes)[1];

  EXPECT_THAT(mesh1.VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq(expected_unpacking_params));
  EXPECT_THAT(mesh2.VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq(expected_unpacking_params));
}

TEST(MutableMeshTest, AsMeshes16BitMultiplePartitionsPreservesMinimumBounds) {
  MutableMesh mutable_mesh =
      MakeStraightLineMutableMesh(1e5, MakeSinglePackedPositionFormat());
  // Add one more triangle to ensure that the minimum value is not in the first
  // partition.
  mutable_mesh.AppendVertex({-100, -100});
  mutable_mesh.AppendTriangleIndices({mutable_mesh.VertexCount() - 1, 1, 0});
  // The `MutableMesh`'s bounds are (-100, -100) -> (100001, 0), and we have
  // 12 bits of precision per component.
  MeshAttributeCodingParams expected_unpacking_params{
      .components = {{.offset = -100, .scale = 100101. / 4095},
                     {.offset = -100, .scale = 100. / 4095}}};

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mutable_mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(2)));
  const Mesh& mesh1 = (*meshes)[0];
  const Mesh& mesh2 = (*meshes)[1];

  // Partition bounds are snapped post-quantization (up to 0.5 * scale shift).
  EXPECT_THAT(
      mesh1.Bounds(),
      BoxAccumulatorNear(Box::FromTwoPoints({0, -1}, {65535, 0}), 12.5f));
  EXPECT_THAT(mesh1.VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq(expected_unpacking_params));
  EXPECT_THAT(
      mesh2.Bounds(),
      BoxAccumulatorNear(Box::FromTwoPoints({-100, -100}, {100001, 0}), 12.5f));
  EXPECT_THAT(mesh2.VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq(expected_unpacking_params));
  for (const Mesh& mesh : *meshes) {
    for (uint32_t i = 0; i < mesh.VertexCount(); ++i) {
      EXPECT_TRUE(mesh.Bounds().AsBox()->Contains(mesh.VertexPosition(i)));
    }
  }
}

TEST(MutableMeshTest, AsMeshesWithCustomPackingParams) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mutable_mesh(*format);
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({2, 0});
  mutable_mesh.AppendVertex({1, 1});
  mutable_mesh.AppendVertex({3, 2});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({1, 3, 2});
  mutable_mesh.SetFloatVertexAttribute(0, 0, {1, 0, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(1, 0, {0, 1, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(2, 0, {0, 0, 1, 1});
  mutable_mesh.SetFloatVertexAttribute(3, 0, {0.5, 0.5, 0.5, 0.5});
  mutable_mesh.SetFloatVertexAttribute(0, 2, {5});
  mutable_mesh.SetFloatVertexAttribute(1, 2, {15});
  mutable_mesh.SetFloatVertexAttribute(2, 2, {-5});
  mutable_mesh.SetFloatVertexAttribute(3, 2, {25});

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mutable_mesh.AsMeshes(
      {MeshAttributeCodingParams{{{.offset = -1.1, .scale = .1},
                                  {.offset = -1.2, .scale = .1},
                                  {.offset = -1.3, .scale = .1},
                                  {.offset = -1.4, .scale = .1}}},
       MeshAttributeCodingParams{
           {{.offset = -5, .scale = .01}, {.offset = -4, .scale = .05}}},
       std::nullopt});
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  const Mesh& mesh = (*meshes)[0];

  ASSERT_THAT(mesh.Format(), MeshFormatEq(*format));
  ASSERT_EQ(mesh.VertexCount(), 4);
  ASSERT_EQ(mesh.TriangleCount(), 2);

  EXPECT_THAT(mesh.VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq({{{.offset = -1.1, .scale = .1},
                                            {.offset = -1.2, .scale = .1},
                                            {.offset = -1.3, .scale = .1},
                                            {.offset = -1.4, .scale = .1}}}));
  EXPECT_THAT(mesh.VertexAttributeUnpackingParams(1),
              MeshAttributeCodingParamsEq({{{.offset = -5, .scale = .01},
                                            {.offset = -4, .scale = .05}}}));
  EXPECT_THAT(mesh.VertexAttributeUnpackingParams(2),
              MeshAttributeCodingParamsEq({{{.offset = 0, .scale = 1}}}));

  // The chosen packing transforms can represent these values nearly exactly.
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 0).Values(),
              Pointwise(FloatNear(1e-6), std::vector{1, 0, 0, 1}));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 0).Values(),
              Pointwise(FloatNear(1e-6), std::vector{0, 1, 0, 1}));
  EXPECT_THAT(mesh.FloatVertexAttribute(2, 0).Values(),
              Pointwise(FloatNear(1e-6), std::vector{0, 0, 1, 1}));
  EXPECT_THAT(mesh.FloatVertexAttribute(3, 0).Values(),
              Pointwise(FloatNear(1e-6), std::vector{0.5, 0.5, 0.5, 0.5}));

  // The chosen packing transforms can represent these values exactly.
  EXPECT_THAT(mesh.VertexPosition(0), PointEq({0, 0}));
  EXPECT_THAT(mesh.VertexPosition(1), PointEq({2, 0}));
  EXPECT_THAT(mesh.VertexPosition(2), PointEq({1, 1}));
  EXPECT_THAT(mesh.VertexPosition(3), PointEq({3, 2}));

  // The custom attribute is stored unpacked, an so has no error.
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 2).Values(), ElementsAre(5));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 2).Values(), ElementsAre(15));
  EXPECT_THAT(mesh.FloatVertexAttribute(2, 2).Values(), ElementsAre(-5));
  EXPECT_THAT(mesh.FloatVertexAttribute(3, 2).Values(), ElementsAre(25));
}

TEST(MutableMeshTest,
     AsMeshesWithCustomPackingParamsUsingDefaultForPackedType) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  MutableMesh mutable_mesh(*format);
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({2, 0});
  mutable_mesh.AppendVertex({1, 1});
  mutable_mesh.AppendVertex({3, 2});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({1, 3, 2});
  mutable_mesh.SetFloatVertexAttribute(0, 0, {1, 0, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(1, 0, {0, 1, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(2, 0, {0, 0, 1, 1});
  mutable_mesh.SetFloatVertexAttribute(3, 0, {0.5, 0.5, 0.5, 0.5});
  mutable_mesh.SetFloatVertexAttribute(0, 2, {5});
  mutable_mesh.SetFloatVertexAttribute(1, 2, {15});
  mutable_mesh.SetFloatVertexAttribute(2, 2, {-5});
  mutable_mesh.SetFloatVertexAttribute(3, 2, {25});

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mutable_mesh.AsMeshes(
      {MeshAttributeCodingParams{{{.offset = -1.1, .scale = .1},
                                  {.offset = -1.2, .scale = .1},
                                  {.offset = -1.3, .scale = .1},
                                  {.offset = -1.4, .scale = .1}}},
       std::nullopt, std::nullopt});
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  const Mesh& mesh = (*meshes)[0];

  ASSERT_THAT(mesh.Format(), MeshFormatEq(*format));
  ASSERT_EQ(mesh.VertexCount(), 4);
  ASSERT_EQ(mesh.TriangleCount(), 2);

  EXPECT_THAT(mesh.VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq({{{.offset = -1.1, .scale = .1},
                                            {.offset = -1.2, .scale = .1},
                                            {.offset = -1.3, .scale = .1},
                                            {.offset = -1.4, .scale = .1}}}));
  constexpr int k12BitMax = mesh_internal::MaxValueForBits(12);
  EXPECT_THAT(
      mesh.VertexAttributeUnpackingParams(1),
      MeshAttributeCodingParamsEq({{{.offset = 0, .scale = 3.f / k12BitMax},
                                    {.offset = 0, .scale = 2.f / k12BitMax}}}));
  EXPECT_THAT(mesh.VertexAttributeUnpackingParams(2),
              MeshAttributeCodingParamsEq({{{.offset = 0, .scale = 1}}}));

  // The chosen packing transforms can represent these values nearly exactly.
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 0).Values(),
              Pointwise(FloatNear(1e-6), std::vector{1, 0, 0, 1}));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 0).Values(),
              Pointwise(FloatNear(1e-6), std::vector{0, 1, 0, 1}));
  EXPECT_THAT(mesh.FloatVertexAttribute(2, 0).Values(),
              Pointwise(FloatEq(), std::vector{0, 0, 1, 1}));
  EXPECT_THAT(mesh.FloatVertexAttribute(3, 0).Values(),
              Pointwise(FloatEq(), std::vector{0.5, 0.5, 0.5, 0.5}));

  // The default packing transform was used; the maximum error is ~3.66e-4 for
  // the x-component, and ~2.44e-4 for the y-component.
  EXPECT_THAT(mesh.VertexPosition(0), PointNear({0, 0}, 3.67e-4, 2.45e-4));
  EXPECT_THAT(mesh.VertexPosition(1), PointNear({2, 0}, 3.67e-4, 2.45e-4));
  EXPECT_THAT(mesh.VertexPosition(2), PointNear({1, 1}, 3.67e-4, 2.45e-4));
  EXPECT_THAT(mesh.VertexPosition(3), PointNear({3, 2}, 3.67e-4, 2.45e-4));

  // The custom attribute is stored unpacked, an so has no error.
  EXPECT_THAT(mesh.FloatVertexAttribute(0, 2).Values(), ElementsAre(5));
  EXPECT_THAT(mesh.FloatVertexAttribute(1, 2).Values(), ElementsAre(15));
  EXPECT_THAT(mesh.FloatVertexAttribute(2, 2).Values(), ElementsAre(-5));
  EXPECT_THAT(mesh.FloatVertexAttribute(3, 2).Values(), ElementsAre(25));
}

TEST(MutableMeshTest, AsMeshesFailsIfNonExistentVertexIsReferenced) {
  MutableMesh mutable_mesh;
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({2, 0});
  mutable_mesh.AppendVertex({1, 1});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({1, 3, 2});

  EXPECT_THAT(mutable_mesh.AsMeshes(),
              StatusIs(absl::StatusCode::kFailedPrecondition,
                       HasSubstr("non-existent vertex")));
}

TEST(MutableMeshTest, AsMeshesAllowsTrianglesWithNegativeArea) {
  MutableMesh mutable_mesh;
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({2, 0});
  mutable_mesh.AppendVertex({1, 1});
  mutable_mesh.AppendVertex({3, 2});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({1, 2, 3});

  EXPECT_THAT(mutable_mesh.AsMeshes(), IsOk());
}

TEST(MutableMeshTest, AsMeshesRejectsNonFiniteValues) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh baseline(*format);

  baseline.AppendVertex({0, 0});
  baseline.SetFloatVertexAttribute(0, 0, {.25, .5, .75, 1});
  baseline.SetFloatVertexAttribute(0, 2, {5000});
  baseline.AppendVertex({2, 0});
  baseline.SetFloatVertexAttribute(1, 0, {.1, .2, .3, .4});
  baseline.SetFloatVertexAttribute(1, 2, {-777});
  baseline.AppendVertex({1, 1});
  baseline.SetFloatVertexAttribute(2, 0, {.9, .7, .5, 1});
  baseline.SetFloatVertexAttribute(2, 2, {0});
  baseline.AppendTriangleIndices({0, 1, 2});

  MutableMesh with_infinite_attr = baseline.Clone();
  with_infinite_attr.SetFloatVertexAttribute(
      2, 0, {std::numeric_limits<float>::infinity(), 0, 0, 1});

  MutableMesh with_nan_attr = baseline.Clone();
  with_nan_attr.SetVertexPosition(0, {std::nanf(""), 0});

  MutableMesh with_non_finite_unpacked_value = baseline.Clone();
  with_non_finite_unpacked_value.SetFloatVertexAttribute(0, 2, {std::nanf("")});

  MutableMesh with_finite_values_but_infinite_bounds = baseline.Clone();
  with_finite_values_but_infinite_bounds.SetVertexPosition(1, {0, 3e38});
  with_finite_values_but_infinite_bounds.SetVertexPosition(2, {0, -3e38});

  EXPECT_THAT(baseline.AsMeshes(), IsOk());
  EXPECT_THAT(with_infinite_attr.AsMeshes(),
              StatusIs(absl::StatusCode::kFailedPrecondition,
                       HasSubstr("non-finite value")));
  EXPECT_THAT(with_nan_attr.AsMeshes(),
              StatusIs(absl::StatusCode::kFailedPrecondition,
                       HasSubstr("non-finite value")));
  EXPECT_THAT(with_non_finite_unpacked_value.AsMeshes(),
              StatusIs(absl::StatusCode::kFailedPrecondition,
                       HasSubstr("non-finite value")));
  EXPECT_THAT(with_finite_values_but_infinite_bounds.AsMeshes(),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("exceeds float precision")));
}

TEST(MutableMeshTest, AsMeshesFailsWrongNumberOfPackingParams) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mutable_mesh(*format);

  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({2, 0});
  mutable_mesh.AppendVertex({1, 1});
  mutable_mesh.AppendVertex({3, 2});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({1, 3, 2});
  mutable_mesh.SetFloatVertexAttribute(0, 0, {1, 0, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(1, 0, {0, 1, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(2, 0, {0, 0, 1, 1});
  mutable_mesh.SetFloatVertexAttribute(3, 0, {0.5, 0.5, 0.5, 0.5});
  mutable_mesh.SetFloatVertexAttribute(0, 2, {5});
  mutable_mesh.SetFloatVertexAttribute(1, 2, {15});
  mutable_mesh.SetFloatVertexAttribute(2, 2, {-5});
  mutable_mesh.SetFloatVertexAttribute(3, 2, {25});

  EXPECT_THAT(mutable_mesh.AsMeshes(
                  {MeshAttributeCodingParams{{{.offset = -1.1, .scale = .1},
                                              {.offset = -1.2, .scale = .1},
                                              {.offset = -1.3, .scale = .1},
                                              {.offset = -1.4, .scale = .1}}},
                   MeshAttributeCodingParams{{{.offset = -5, .scale = .01},
                                              {.offset = -4, .scale = .05}}},
                   std::nullopt, std::nullopt}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("Wrong number of coding params")));
}

TEST(MutableMeshTest, AsMeshesFailsPackingParamsForUnpackedType) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mutable_mesh(*format);

  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({2, 0});
  mutable_mesh.AppendVertex({1, 1});
  mutable_mesh.AppendVertex({3, 2});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({1, 3, 2});
  mutable_mesh.SetFloatVertexAttribute(0, 0, {1, 0, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(1, 0, {0, 1, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(2, 0, {0, 0, 1, 1});
  mutable_mesh.SetFloatVertexAttribute(3, 0, {0.5, 0.5, 0.5, 0.5});
  mutable_mesh.SetFloatVertexAttribute(0, 2, {5});
  mutable_mesh.SetFloatVertexAttribute(1, 2, {15});
  mutable_mesh.SetFloatVertexAttribute(2, 2, {-5});
  mutable_mesh.SetFloatVertexAttribute(3, 2, {25});

  EXPECT_THAT(mutable_mesh.AsMeshes(
                  {MeshAttributeCodingParams{{{.offset = -1.1, .scale = .1},
                                              {.offset = -1.2, .scale = .1},
                                              {.offset = -1.3, .scale = .1},
                                              {.offset = -1.4, .scale = .1}}},
                   MeshAttributeCodingParams{{{.offset = -5, .scale = .01},
                                              {.offset = -4, .scale = .05}}},
                   MeshAttributeCodingParams{{{.offset = 10, .scale = 10}}}}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("but the attribute type is unpacked")));
}

TEST(MutableMeshTest, AsMeshesFailsInvalidPackingParams) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mutable_mesh(*format);

  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({2, 0});
  mutable_mesh.AppendVertex({1, 1});
  mutable_mesh.AppendVertex({3, 2});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({1, 3, 2});
  mutable_mesh.SetFloatVertexAttribute(0, 0, {1, 0, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(1, 0, {0, 1, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(2, 0, {0, 0, 1, 1});
  mutable_mesh.SetFloatVertexAttribute(3, 0, {0.5, 0.5, 0.5, 0.5});
  mutable_mesh.SetFloatVertexAttribute(0, 2, {5});
  mutable_mesh.SetFloatVertexAttribute(1, 2, {15});
  mutable_mesh.SetFloatVertexAttribute(2, 2, {-5});
  mutable_mesh.SetFloatVertexAttribute(3, 2, {25});

  EXPECT_THAT(mutable_mesh.AsMeshes(
                  {MeshAttributeCodingParams{{{.offset = -1.1, .scale = .1},
                                              {.offset = -1.2, .scale = .1},
                                              {.offset = -1.3, .scale = .1},
                                              {.offset = -1.4, .scale = .1}}},
                   // Wrong number of components.
                   MeshAttributeCodingParams{{{.offset = -5, .scale = .01},
                                              {.offset = -4, .scale = .05},
                                              {.offset = 3, .scale = 17}}},
                   std::nullopt}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("not valid for that type")));

  EXPECT_THAT(
      mutable_mesh.AsMeshes(
          // Non-finite values.
          {MeshAttributeCodingParams{{{.offset = -1.1, .scale = .1},
                                      {.offset = -1.2, .scale = .1},
                                      {.offset = -1.3, .scale = std::nanf("")},
                                      {.offset = -1.4, .scale = .1}}},
           MeshAttributeCodingParams{
               {{.offset = -5, .scale = .01}, {.offset = -4, .scale = .05}}},
           std::nullopt}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("not valid for that type")));
}

TEST(MutableMeshTest,
     AsMeshesFailsPackingParamsCannotRepresentAttributeValues) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mutable_mesh(*format);

  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({2, 0});
  mutable_mesh.AppendVertex({1, 1});
  mutable_mesh.AppendVertex({3, 2});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({1, 3, 2});
  mutable_mesh.SetFloatVertexAttribute(0, 0, {1, 0, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(1, 0, {0, 1, 0, 1});
  mutable_mesh.SetFloatVertexAttribute(2, 0, {0, 0, 1, 1});
  mutable_mesh.SetFloatVertexAttribute(3, 0, {0.5, 0.5, 0.5, 0.5});
  mutable_mesh.SetFloatVertexAttribute(0, 2, {5});
  mutable_mesh.SetFloatVertexAttribute(1, 2, {15});
  mutable_mesh.SetFloatVertexAttribute(2, 2, {-5});
  mutable_mesh.SetFloatVertexAttribute(3, 2, {25});

  EXPECT_THAT(mutable_mesh.AsMeshes(
                  // Can't represent minimum value.
                  {MeshAttributeCodingParams{{{.offset = -1.1, .scale = .1},
                                              {.offset = -1.2, .scale = .1},
                                              {.offset = .5, .scale = .1},
                                              {.offset = -1.4, .scale = .1}}},
                   MeshAttributeCodingParams{{{.offset = -5, .scale = .01},
                                              {.offset = -4, .scale = .05}}},
                   std::nullopt}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("cannot represent all values")));
  EXPECT_THAT(mutable_mesh.AsMeshes(
                  {MeshAttributeCodingParams{{{.offset = -1.1, .scale = .1},
                                              {.offset = -1.2, .scale = .1},
                                              {.offset = -5, .scale = .1},
                                              {.offset = -1.4, .scale = .1}}},
                   // Can't represent maximum value.
                   MeshAttributeCodingParams{{{.offset = 0, .scale = .00005},
                                              {.offset = -4, .scale = .05}}},
                   std::nullopt}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("cannot represent all values")));
}

TEST(MutableMeshTest, AsMeshesCorrectsSingleFlippedTriangle) {
  constexpr float kTol = 1.f;
  MutableMesh mutable_mesh(MakeSinglePackedPositionFormat());
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({4095, 0});
  mutable_mesh.AppendVertex({4095, 4095});
  mutable_mesh.AppendVertex({0.4, 0.6});
  mutable_mesh.AppendVertex({3967.4, 4094.6});
  mutable_mesh.AppendVertex({793.73, 819.47});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({3, 4, 5});  // Flipped

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mutable_mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  const Mesh& mesh = (*meshes)[0];

  ASSERT_EQ(mesh.VertexCount(), 6);
  ASSERT_EQ(mesh.TriangleCount(), 2);

  EXPECT_THAT(mesh.VertexPosition(0), PointNear({0, 0}, kTol));
  EXPECT_THAT(mesh.VertexPosition(1), PointNear({4095, 0}, kTol));
  EXPECT_THAT(mesh.VertexPosition(2), PointNear({4095, 4095}, kTol));
  EXPECT_THAT(mesh.VertexPosition(3), PointNear({0.4, 0.6}, kTol));
  EXPECT_THAT(mesh.VertexPosition(4), PointNear({3967.4, 4094.6}, kTol));
  EXPECT_THAT(mesh.VertexPosition(5), PointNear({793.73, 819.47}, kTol));

  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(mesh.TriangleIndices(1), ElementsAre(3, 4, 5));

  EXPECT_THAT(mesh, MeshTrianglesHaveNonNegativeArea());
}

TEST(MutableMeshTest, AsMeshesCorrectsSingleFlippedTriangleWithNonUnitScale) {
  MutableMesh mutable_mesh(MakeSinglePackedPositionFormat());
  // This mesh is the same as the one in AsMeshesCorrectsSingleFlippedTriangle,
  // but scaled by 0.5 in the x-direction and 2 in the y-direction.
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({2047.5, 0});
  mutable_mesh.AppendVertex({2047.5, 8190});
  mutable_mesh.AppendVertex({0.2, 1.2});
  mutable_mesh.AppendVertex({1983.7, 8189.2});
  mutable_mesh.AppendVertex({396.865, 1638.94});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({3, 4, 5});  // Flipped

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mutable_mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  const Mesh& mesh = (*meshes)[0];

  ASSERT_EQ(mesh.VertexCount(), 6);
  ASSERT_EQ(mesh.TriangleCount(), 2);

  EXPECT_THAT(mesh.VertexPosition(0), PointNear({0, 0}, .5, 2));
  EXPECT_THAT(mesh.VertexPosition(1), PointNear({2047.5, 0}, .5, 2));
  EXPECT_THAT(mesh.VertexPosition(2), PointNear({2047.5, 8190}, .5, 2));
  EXPECT_THAT(mesh.VertexPosition(3), PointNear({0.2, 1.2}, .5, 2));
  EXPECT_THAT(mesh.VertexPosition(4), PointNear({1983.7, 8189.2}, .5, 2));
  EXPECT_THAT(mesh.VertexPosition(5), PointNear({396.865, 1638.94}, .5, 2));

  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(mesh.TriangleIndices(1), ElementsAre(3, 4, 5));

  EXPECT_THAT(mesh, MeshTrianglesHaveNonNegativeArea());
}

TEST(MutableMeshTest, AsMeshesMultipleFlippedTrianglesWithSharedVertices) {
  constexpr float kTol = 1.f;
  MutableMesh mutable_mesh(MakeSinglePackedPositionFormat());
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({4095, 0});
  mutable_mesh.AppendVertex({4095, 4095});
  mutable_mesh.AppendVertex({2358.52, 3913.05});
  mutable_mesh.AppendVertex({255.948, 424.528});
  mutable_mesh.AppendVertex({1668.59, 2436.19});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({3, 0, 4});  // Flipped
  mutable_mesh.AppendTriangleIndices({5, 4, 0});
  mutable_mesh.AppendTriangleIndices({5, 3, 0});

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mutable_mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  const Mesh& mesh = (*meshes)[0];

  ASSERT_EQ(mesh.VertexCount(), 6);
  ASSERT_EQ(mesh.TriangleCount(), 4);

  EXPECT_THAT(mesh.VertexPosition(0), PointNear({0, 0}, kTol));
  EXPECT_THAT(mesh.VertexPosition(1), PointNear({4095, 0}, kTol));
  EXPECT_THAT(mesh.VertexPosition(2), PointNear({4095, 4095}, kTol));
  EXPECT_THAT(mesh.VertexPosition(3), PointNear({2358.52, 3913.05}, kTol));
  EXPECT_THAT(mesh.VertexPosition(4), PointNear({255.948, 424.528}, kTol));
  EXPECT_THAT(mesh.VertexPosition(5), PointNear({1668.59, 2436.19}, kTol));

  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(mesh.TriangleIndices(1), ElementsAre(3, 0, 4));
  EXPECT_THAT(mesh.TriangleIndices(2), ElementsAre(5, 4, 0));
  EXPECT_THAT(mesh.TriangleIndices(3), ElementsAre(5, 3, 0));

  EXPECT_THAT(mesh, MeshTrianglesHaveNonNegativeArea());
}

TEST(MutableMeshTest, AsMeshesCorrectsMultipleTrianglesWithOneNudge) {
  constexpr float kTol = 1.f;
  MutableMesh mutable_mesh(MakeSinglePackedPositionFormat());
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({4095, 0});
  mutable_mesh.AppendVertex({4095, 4095});
  mutable_mesh.AppendVertex({997.73, 678.97});
  mutable_mesh.AppendVertex({1424.83, 1273.84});
  mutable_mesh.AppendVertex({1696.56, 1652.68});
  mutable_mesh.AppendVertex({1747.14, 1133.63});
  mutable_mesh.AppendVertex({1767.93, 1146.35});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({3, 4, 5});  // Flipped
  mutable_mesh.AppendTriangleIndices({6, 7, 3});  // Flipped

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mutable_mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  const Mesh& mesh = (*meshes)[0];

  ASSERT_EQ(mesh.VertexCount(), 8);
  ASSERT_EQ(mesh.TriangleCount(), 3);

  EXPECT_THAT(mesh.VertexPosition(0), PointNear({0, 0}, kTol));
  EXPECT_THAT(mesh.VertexPosition(1), PointNear({4095, 0}, kTol));
  EXPECT_THAT(mesh.VertexPosition(2), PointNear({4095, 4095}, kTol));
  EXPECT_THAT(mesh.VertexPosition(3), PointNear({997.73, 678.97}, kTol));
  EXPECT_THAT(mesh.VertexPosition(4), PointNear({1424.83, 1273.84}, kTol));
  EXPECT_THAT(mesh.VertexPosition(5), PointNear({1696.56, 1652.68}, kTol));
  EXPECT_THAT(mesh.VertexPosition(6), PointNear({1747.14, 1133.63}, kTol));
  EXPECT_THAT(mesh.VertexPosition(7), PointNear({1767.93, 1146.35}, kTol));

  EXPECT_THAT(mesh.TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(mesh.TriangleIndices(1), ElementsAre(3, 4, 5));
  EXPECT_THAT(mesh.TriangleIndices(2), ElementsAre(6, 7, 3));

  EXPECT_THAT(mesh, MeshTrianglesHaveNonNegativeArea());
}

TEST(MutableMeshTest,
     AsMeshesCannotCorrectTriangleThatHasFlippedDuplicateTriangle) {
  // This mesh has two triangles, each with zero area, using the same three
  // points but with opposite ordering. After quantization, one has positive
  // area and one has negative area -- but since correcting one flips the other,
  // there is no solution.
  MutableMesh mutable_mesh(MakeSinglePackedPositionFormat());
  mutable_mesh.AppendVertex({1, -1});
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({-1, 1});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({1, 0, 2});

  // `AsMeshes` will succeed, but the result still contain flipped triangles.
  auto meshes = mutable_mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOk());
  EXPECT_THAT(*meshes, Not(Each(MeshTrianglesHaveNonNegativeArea())));
}

TEST(MutableMeshTest, AsMeshesFlippedTrianglesFailureCase) {
  MutableMesh mutable_mesh(MakeSinglePackedPositionFormat());
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({4095, 0});
  mutable_mesh.AppendVertex({4095, 4095});
  mutable_mesh.AppendVertex({225.634, 2038.04});
  mutable_mesh.AppendVertex({233.615, 2038.78});
  mutable_mesh.AppendVertex({3928.94, 2247.34});
  mutable_mesh.AppendVertex({1978, 2231.02});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({6, 3, 4});  // Flipped
  mutable_mesh.AppendTriangleIndices({4, 3, 5});

  // TODO: b/283825926 - We can't correct the flipped triangles in this mesh
  // right now -- the algorithm's current search space does not contain a
  // solution.
  // We might fix this by expanding the search space (e.g. allowing correction
  // by more than one unit, or by allowing correction to move a vertex in the
  // same direction as quantization error), or by retrying with a different
  // scaling factor (which gives us a new search space).

  // `AsMeshes` will succeed, but the result still contain flipped triangles.
  auto meshes = mutable_mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOk());
  EXPECT_THAT(*meshes, Not(Each(MeshTrianglesHaveNonNegativeArea())));
}

TEST(MutableMeshTest,
     AsMeshesFlippedTrianglesFailureCaseWithCustomPackingParams) {
  MutableMesh mutable_mesh(MakeSinglePackedPositionFormat());
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({4095, 0});
  mutable_mesh.AppendVertex({4095, 4095});
  mutable_mesh.AppendVertex({225.634, 2038.04});
  mutable_mesh.AppendVertex({233.615, 2038.78});
  mutable_mesh.AppendVertex({3928.94, 2247.34});
  mutable_mesh.AppendVertex({1978, 2231.02});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  mutable_mesh.AppendTriangleIndices({6, 3, 4});
  mutable_mesh.AppendTriangleIndices({4, 3, 5});

  // `AsMeshes` will succeed, but the result still contain flipped triangles.
  constexpr float kScale = 4095.f / 3974;
  auto meshes = mutable_mesh.AsMeshes({MeshAttributeCodingParams{
      {{.offset = 0, .scale = kScale}, {.offset = 0, .scale = kScale}}}});
  ASSERT_THAT(meshes, IsOk());
  EXPECT_THAT(*meshes, Not(Each(MeshTrianglesHaveNonNegativeArea())));
}

TEST(MutableMeshTest, AsMeshesOmitAttribute) {
  absl::StatusOr<MeshFormat> original_format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat3PackedInTwoFloats,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition}},
                         MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(original_format, IsOk());
  MutableMesh mutable_mesh(*original_format);
  mutable_mesh.AppendVertex({0, 0});
  mutable_mesh.AppendVertex({4, 0});
  mutable_mesh.AppendVertex({0, 3});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes =
      mutable_mesh.AsMeshes({}, {MeshFormat::AttributeId::kColorShiftHcl});
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  const Mesh& mesh = (*meshes)[0];

  absl::StatusOr<MeshFormat> expected_format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition}},
                         MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(expected_format, IsOk());

  EXPECT_EQ(mesh.Format(), *expected_format);
  ASSERT_EQ(mesh.TriangleCount(), 1);
  EXPECT_EQ(mesh.GetTriangle(0), (Triangle{{0, 0}, {4, 0}, {0, 3}}));
}

TEST(MutableMeshTest, AddMeshesPositionOmittedIsError) {
  MutableMesh mesh;
  mesh.AppendVertex({0, 0});
  mesh.AppendVertex({4, 0});
  mesh.AppendVertex({0, 3});
  mesh.AppendTriangleIndices({0, 1, 2});

  EXPECT_THAT(mesh.AsMeshes({}, {MeshFormat::AttributeId::kPosition}),
              StatusIs(absl::StatusCode::kInvalidArgument));
}

TEST(MutableMeshTest, AsMeshesFuzzFailureb295270747) {
  // This is the reduced case from b/295270747, with unused vertices removed.
  MutableMesh mesh(MakeSinglePackedPositionFormat());
  mesh.AppendVertex({-1, 1});
  mesh.AppendVertex({0, -2435.0625});
  mesh.AppendVertex({0.98450989, 0});
  mesh.AppendVertex({0, 0.46548146});
  mesh.AppendTriangleIndices({2, 0, 3});
  mesh.AppendTriangleIndices({2, 0, 1});

  // This was previously CHECK-failing due to an error in bounds calculation.
  auto meshes = mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOk());
  EXPECT_THAT(*meshes, Each(MeshTrianglesHaveNonNegativeArea()));
}

TEST(MutableMeshTest, AsMeshesFuzzFailureb294848324) {
  // This is the reduced case from b/294848324, with unused vertices removed.
  MutableMesh mesh(MakeSinglePackedPositionFormat());
  mesh.AppendVertex({-1, 1});
  mesh.AppendVertex({0.031326283, 0});
  mesh.AppendVertex({-0, 0.31641644});
  mesh.AppendVertex({1, -1});
  mesh.AppendVertex({0, -10957.781});
  mesh.AppendVertex({0, 0.46548146});
  mesh.AppendTriangleIndices({1, 3, 5});
  mesh.AppendTriangleIndices({0, 4, 2});

  // This was previously failing, returning an OK status and a mesh that still
  // had flipped triangles, do an error in the scale of the nudge vectors.
  auto meshes = mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOk());
  EXPECT_THAT(*meshes, Each(MeshTrianglesHaveNonNegativeArea()));
}

TEST(MutableMeshTest, AsMeshesBoundsContainUnpackedVertices) {
  auto make_triangle_mesh = [](Point p0, Point p1, Point p2) {
    MutableMesh m(MakeSinglePackedPositionFormat());
    m.AppendVertex(p0);
    m.AppendVertex(p1);
    m.AppendVertex(p2);
    m.AppendTriangleIndices({0, 1, 2});
    return m;
  };
  const MeshAttributeCodingParams kUnitParams = {
      {{.offset = 0.f, .scale = 1.f}, {.offset = 0.f, .scale = 1.f}}};

  // Custom packing params where std::round expands beyond raw bounds.
  absl::StatusOr<absl::InlinedVector<Mesh, 1>> custom =
      make_triangle_mesh({0.4f, 1.3f}, {10.6f, 1.3f}, {5.f, 9.7f})
          .AsMeshes({kUnitParams});
  ASSERT_THAT(custom, IsOkAndHolds(SizeIs(1)));
  EXPECT_THAT((*custom)[0].Bounds(),
              BoxAccumulatorEq(Box::FromTwoPoints({0.f, 1.f}, {11.f, 10.f})));

  // Default packing params with float32 rounding overshoot.
  absl::StatusOr<absl::InlinedVector<Mesh, 1>> overshoot =
      make_triangle_mesh({-1.f, -1.f}, {0.1f, -1.f}, {-0.5f, -0.4f}).AsMeshes();
  ASSERT_THAT(overshoot, IsOkAndHolds(SizeIs(1)));
  ASSERT_GT((*overshoot)[0].VertexPosition(1).x, 0.1f);
  ASSERT_GT((*overshoot)[0].VertexPosition(2).y, -0.4f);

  // Flipped-triangle correction nudges vertex 2 from (11, 2) to (11, 3).
  absl::StatusOr<absl::InlinedVector<Mesh, 1>> nudged =
      make_triangle_mesh({1.f, 1.f}, {6.f, 1.6f}, {11.f, 2.4f})
          .AsMeshes({kUnitParams});
  ASSERT_THAT(nudged, IsOkAndHolds(SizeIs(1)));
  EXPECT_EQ((*nudged)[0].VertexPosition(2), (Point{11.f, 3.f}));
  EXPECT_THAT((*nudged)[0].Bounds(),
              BoxAccumulatorEq(Box::FromTwoPoints({1.f, 1.f}, {11.f, 3.f})));

  for (const Mesh* mesh : {&(*custom)[0], &(*overshoot)[0], &(*nudged)[0]}) {
    for (uint32_t i = 0; i < mesh->VertexCount(); ++i) {
      EXPECT_TRUE(mesh->Bounds().AsBox()->Contains(mesh->VertexPosition(i)));
    }
  }
}

TEST(MutableMeshTest, AsMeshesDoesNotNudgeToInfinityWithDefaultPackingX12Y20) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{MeshFormat::AttributeType::kFloat2PackedInFourUnsignedBytes_X12_Y20,
        MeshFormat::AttributeId::kPosition}},
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  constexpr float kFltMax = std::numeric_limits<float>::max();
  constexpr float kScaleX = 1.f / 4095.f;
  const float scale_y =
      mesh_internal::ComputeCodingScale(kFltMax, (1u << 20) - 1);
  ASSERT_FALSE(std::isfinite(((1u << 20) - 1) * scale_y));
  const float y_m1 = ((1u << 20) - 2) * scale_y;
  const float y_m2 = ((1u << 20) - 3) * scale_y;

  // Positive-area triangle that flips negative on quantization; nudging vertex
  // 2 upward by `scale_y` overflows to `+inf`.
  MutableMesh mesh(*format);
  mesh.AppendVertex({kScaleX, y_m1 - 0.4f * scale_y});
  mesh.AppendVertex({2.f * kScaleX, y_m2 + 0.4f * scale_y});
  mesh.AppendVertex({0.f, y_m1 + 0.4f * scale_y});
  mesh.AppendTriangleIndices({0, 1, 2});
  // Anchor triangles fixing y-bounds to [0, FLT_MAX] and x-bounds to [0, 1].
  mesh.AppendVertex({0.f, 0.f});
  mesh.AppendVertex({0.5f, 0.f});
  mesh.AppendVertex({1.f, 0.f});
  mesh.AppendTriangleIndices({3, 4, 5});
  mesh.AppendVertex({0.f, kFltMax});
  mesh.AppendVertex({0.5f, kFltMax});
  mesh.AppendVertex({1.f, kFltMax});
  mesh.AppendTriangleIndices({6, 7, 8});

  // The `+inf` nudge candidate must be rejected rather than packed; packing
  // still fails cleanly when unpacking the anchor vertex at `FLT_MAX`.
  EXPECT_THAT(mesh.AsMeshes(), StatusIs(absl::StatusCode::kInvalidArgument));
}

TEST(MutableMeshTest, AsMeshesDoesNotNudgeToInfinityWithDefaultPackingXY12) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{MeshFormat::AttributeType::kFloat2PackedInThreeUnsignedBytes_XY12,
        MeshFormat::AttributeId::kPosition}},
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  constexpr float kFltMax = std::numeric_limits<float>::max();
  constexpr float kOffsetY = 0.1f * kFltMax;
  constexpr float kScaleX = 1.f / 4095.f;
  const float scale_y =
      mesh_internal::ComputeCodingScale(kFltMax - kOffsetY, 4095);
  ASSERT_FALSE(std::isfinite(kOffsetY + 4095.f * scale_y));
  const float y_m1 = kOffsetY + 4094.f * scale_y;
  const float y_m2 = kOffsetY + 4093.f * scale_y;

  MutableMesh mesh(*format);
  mesh.AppendVertex({kScaleX, y_m1 - 0.4f * scale_y});
  mesh.AppendVertex({2.f * kScaleX, y_m2 + 0.4f * scale_y});
  mesh.AppendVertex({0.f, y_m1 + 0.4f * scale_y});
  mesh.AppendTriangleIndices({0, 1, 2});
  mesh.AppendVertex({0.f, kOffsetY});
  mesh.AppendVertex({0.5f, kOffsetY});
  mesh.AppendVertex({1.f, kOffsetY});
  mesh.AppendTriangleIndices({3, 4, 5});
  mesh.AppendVertex({0.f, kFltMax});
  mesh.AppendVertex({0.5f, kFltMax});
  mesh.AppendVertex({1.f, kFltMax});
  mesh.AppendTriangleIndices({6, 7, 8});

  EXPECT_THAT(mesh.AsMeshes(), StatusIs(absl::StatusCode::kInvalidArgument));
}

TEST(MutableMeshTest, AsMeshesDoesNotNudgeToInfinityWithCustomPackingParams) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{MeshFormat::AttributeType::kFloat2PackedInThreeUnsignedBytes_XY12,
        MeshFormat::AttributeId::kPosition}},
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  // All input vertices unpack finitely (y <= 3e38), while nudging vertex 2 from
  // quantized y = 3 to y = 4 overflows to `+inf`.
  const MeshAttributeCodingParams kParams = {
      {{.offset = 0.f, .scale = 1.f}, {.offset = 0.f, .scale = 1e38f}}};
  MutableMesh mesh(*format);
  mesh.AppendVertex({1.f, 2.6e38f});
  mesh.AppendVertex({2.f, 2.4e38f});
  mesh.AppendVertex({0.f, 3.4e38f});
  mesh.AppendTriangleIndices({0, 1, 2});

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes =
      mesh.AsMeshes({kParams});
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  for (uint32_t i = 0; i < (*meshes)[0].VertexCount(); ++i) {
    Point p = (*meshes)[0].VertexPosition(i);
    EXPECT_TRUE(std::isfinite(p.x));
    EXPECT_TRUE(std::isfinite(p.y));
    SmallArray<uint32_t, 4> packed =
        (*meshes)[0].PackedIntegersForFloatVertexAttribute(i, 0);
    EXPECT_LE(packed[0], 4095u);
    EXPECT_LE(packed[1], 4095u);
  }
  EXPECT_THAT(*meshes, Each(MeshTrianglesHaveNonNegativeArea()));
}

TEST(MutableMeshTest,
     AsMeshesDoesNotNudgePastMaxQuantizedValueFromFiniteRounding) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{MeshFormat::AttributeType::kFloat2PackedInThreeUnsignedBytes_XY12,
        MeshFormat::AttributeId::kPosition}},
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  // `offset_y + 4095 * scale_y` stays finite, but rounds up so that its
  // quantized integer value is 4096 (> 4095).
  constexpr float kOffsetY = 1.f;
  constexpr float kScaleY = 0.9f * std::numeric_limits<float>::epsilon();
  const float upper_bound = kOffsetY + 4095.f * kScaleY;
  ASSERT_TRUE(std::isfinite(upper_bound));
  ASSERT_GT(std::round((upper_bound - kOffsetY) / kScaleY), 4095.f);
  const float y_m1 = std::nextafter(upper_bound, 0.f);
  const float y_m2 = std::nextafter(y_m1, 0.f);
  const float y_m3 = std::nextafter(y_m2, 0.f);

  const MeshAttributeCodingParams kParams = {
      {{.offset = 0.f, .scale = 1.f}, {.offset = kOffsetY, .scale = kScaleY}}};
  MutableMesh mesh(*format);
  mesh.AppendVertex({1.6f, y_m2});
  mesh.AppendVertex({3.f, y_m3});
  mesh.AppendVertex({0.4f, y_m1});
  mesh.AppendTriangleIndices({0, 1, 2});

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes =
      mesh.AsMeshes({kParams});
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  for (uint32_t i = 0; i < (*meshes)[0].VertexCount(); ++i) {
    SmallArray<uint32_t, 4> packed =
        (*meshes)[0].PackedIntegersForFloatVertexAttribute(i, 0);
    EXPECT_LE(packed[0], 4095u);
    EXPECT_LE(packed[1], 4095u);
  }
  EXPECT_THAT(*meshes, Each(MeshTrianglesHaveNonNegativeArea()));
}

TEST(MutableMeshTest, AsMeshesRejectsNudgeWithNanSignedArea) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{MeshFormat::AttributeType::kFloat2PackedInThreeUnsignedBytes_XY12,
        MeshFormat::AttributeId::kPosition}},
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  // Quantizes to {(0, 0), (1e20, 1e20), (2e20, 1e20)} (signed area -inf).
  // Nudging vertex 2 to (2e20, 2e20) yields `SignedArea() = inf - inf = NaN`,
  // so correction must reject it and nudge vertex 1 to (1e20, 0) instead
  // (signed area +inf).
  const MeshAttributeCodingParams kParams = {
      {{.offset = 0.f, .scale = 1e20f}, {.offset = 0.f, .scale = 1e20f}}};
  MutableMesh mesh(*format);
  mesh.AppendVertex({0.f, 0.f});
  mesh.AppendVertex({1e20f, 0.6e20f});
  mesh.AppendVertex({2e20f, 1.4e20f});
  mesh.AppendTriangleIndices({0, 1, 2});

  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes =
      mesh.AsMeshes({kParams});
  ASSERT_THAT(meshes, IsOkAndHolds(SizeIs(1)));
  EXPECT_EQ((*meshes)[0].VertexPosition(1), (Point{1e20f, 0.f}));
  EXPECT_EQ((*meshes)[0].VertexPosition(2), (Point{2e20f, 1e20f}));
  EXPECT_FALSE(std::isnan((*meshes)[0].GetTriangle(0).SignedArea()));
  EXPECT_THAT(*meshes, Each(MeshTrianglesHaveNonNegativeArea()));
}

void AsMeshesDoesNotFailForValidMutableMesh(const MutableMesh& mesh) {
  // `AsMeshes` will now always succeed on a valid arbitrary MutableMesh, but
  // the result may contain flipped triangles.
  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes = mesh.AsMeshes();
  ASSERT_THAT(meshes, IsOk());
  for (const Mesh& partition : *meshes) {
    for (uint32_t i = 0; i < partition.VertexCount(); ++i) {
      EXPECT_TRUE(
          partition.Bounds().AsBox()->Contains(partition.VertexPosition(i)));
    }
  }
}
FUZZ_TEST(MutableMeshTest, AsMeshesDoesNotFailForValidMutableMesh)
    .WithDomains(fuzztest::FlatMap(ValidPackableNonEmptyMutableMesh,
                                   ArbitraryMeshFormat()));

TEST(MutableMeshDeathTest, VertexIndexOutOfBounds) {
  // There is no EXPECT_DEBUG_DEATH_IF_SUPPORTED, so we only run these when
  // compiled in debug mode.
#ifndef NDEBUG
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({1, 2});
  mesh.AppendVertex({3, 4});

  EXPECT_DEATH_IF_SUPPORTED(mesh.VertexPosition(3), "");
  EXPECT_DEATH_IF_SUPPORTED(mesh.SetVertexPosition(3, {5, 6}), "");
  EXPECT_DEATH_IF_SUPPORTED(mesh.FloatVertexAttribute(3, 0), "");
  EXPECT_DEATH_IF_SUPPORTED(
      mesh.SetFloatVertexAttribute(3, 0, SmallArray<float, 4>({1})), "");
#else
  GTEST_SKIP() << "This tests behavior that is disabled in opt builds.";
#endif
}

TEST(MutableMeshDeathTest, AttributeIndexOutOfBounds) {
  // There is no EXPECT_DEBUG_DEATH_IF_SUPPORTED, so we only run these when
  // compiled in debug mode.
#ifndef NDEBUG
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({1, 2});
  mesh.AppendVertex({3, 4});

  EXPECT_DEATH_IF_SUPPORTED(mesh.FloatVertexAttribute(1, 3), "");
  EXPECT_DEATH_IF_SUPPORTED(
      mesh.SetFloatVertexAttribute(1, 3, SmallArray<float, 4>({1})), "");
#else
  GTEST_SKIP() << "This tests behavior that is disabled in opt builds.";
#endif
}

TEST(MutableMeshDeathTest, WrongNumberOfComponentsForAttribute) {
  // There is no EXPECT_DEBUG_DEATH_IF_SUPPORTED, so we only run these when
  // compiled in debug mode.
#ifndef NDEBUG
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({1, 2});
  mesh.AppendVertex({3, 4});

  EXPECT_DEATH_IF_SUPPORTED(
      mesh.SetFloatVertexAttribute(1, 1, SmallArray<float, 4>({1, 2, 3})), "");
#else
  GTEST_SKIP() << "This tests behavior that is disabled in opt builds.";
#endif
}

TEST(MutableMeshDeathTest, TriangleIndexOutOfBounds) {
  // There is no EXPECT_DEBUG_DEATH_IF_SUPPORTED, so we only run these when
  // compiled in debug mode.
#ifndef NDEBUG
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({1, 2});
  mesh.AppendVertex({3, 4});
  mesh.AppendVertex({5, 6});
  mesh.AppendVertex({0, 4});
  mesh.AppendTriangleIndices({0, 1, 3});
  mesh.AppendTriangleIndices({0, 2, 3});

  EXPECT_DEATH_IF_SUPPORTED(mesh.TriangleIndices(2), "");
  EXPECT_DEATH_IF_SUPPORTED(mesh.SetTriangleIndices(2, {1, 2, 3}), "");
  EXPECT_DEATH_IF_SUPPORTED(mesh.InsertTriangleIndices(3, {1, 2, 3}), "");
  EXPECT_DEATH_IF_SUPPORTED(mesh.GetTriangle(2), "");
#else
  GTEST_SKIP() << "This tests behavior that is disabled in opt builds.";
#endif
}

TEST(MutableMeshDeathTest, TriangleVertexIndexNotRepresentable) {
  // There is no EXPECT_DEBUG_DEATH_IF_SUPPORTED, so we only run these when
  // compiled in debug mode.
#ifndef NDEBUG
  std::array<uint32_t, 3> bad_indices{1, 65536, 2};
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendTriangleIndices({0, 1, 2});

  EXPECT_DEATH_IF_SUPPORTED(mesh.AppendTriangleIndices(bad_indices), "");
  EXPECT_DEATH_IF_SUPPORTED(mesh.SetTriangleIndices(0, bad_indices), "");
  EXPECT_DEATH_IF_SUPPORTED(mesh.InsertTriangleIndices(1, bad_indices), "");
#else
  GTEST_SKIP() << "This tests behavior that is disabled in opt builds.";
#endif
}

TEST(MutableMeshDeathTest, TriangleVertexIndexOutOfBounds) {
  // There is no EXPECT_DEBUG_DEATH_IF_SUPPORTED, so we only run these when
  // compiled in debug mode.
#ifndef NDEBUG
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kCustom0}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  MutableMesh mesh(*format);

  mesh.AppendVertex({1, 2});
  mesh.AppendVertex({3, 4});
  mesh.AppendTriangleIndices({0, 1, 2});

  EXPECT_DEATH_IF_SUPPORTED(mesh.GetTriangle(0), "");
#else
  GTEST_SKIP() << "This tests behavior that is disabled in opt builds.";
#endif
}

}  // namespace
}  // namespace ink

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

#include "ink/geometry/mesh.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/hash/hash.h"
#include "absl/hash/hash_testing.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/types/span.h"
#include "ink/geometry/box.h"
#include "ink/geometry/internal/mesh_packing.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/mesh_packing_types.h"
#include "ink/geometry/mesh_test_helpers.h"
#include "ink/geometry/point.h"
#include "ink/geometry/type_matchers.h"

namespace ink {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::StatusIs;
using ::testing::ElementsAre;
using ::testing::ElementsAreArray;
using ::testing::Eq;
using ::testing::FloatEq;
using ::testing::FloatNear;
using ::testing::HasSubstr;
using ::testing::Pointwise;

using AttrType = MeshFormat::AttributeType;
using AttrId = MeshFormat::AttributeId;

constexpr int kMax6Bits = mesh_internal::MaxValueForBits(6);
constexpr int kMax8Bits = mesh_internal::MaxValueForBits(8);
constexpr int kMax12Bits = mesh_internal::MaxValueForBits(12);
constexpr int kMax16Bits = mesh_internal::MaxValueForBits(16);

TEST(MeshTest, DefaultCtor) {
  Mesh m;
  EXPECT_EQ(m.VertexCount(), 0);
  EXPECT_THAT(m.Format(), MeshFormatEq(MeshFormat()));
  EXPECT_EQ(m.VertexPositionAttributeIndex(), 0);
  // The default `MeshFormat` has a packed vertex stride of 8 bytes.
  EXPECT_EQ(m.VertexStride(), 8);
  EXPECT_EQ(m.IndexStride(), 2);
  EXPECT_THAT(m.VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq(
                  {{{{.offset = 0, .scale = 1}, {.offset = 0, .scale = 1}}}}));
  EXPECT_TRUE(m.RawVertexData().empty());
  EXPECT_TRUE(m.RawIndexData().empty());
  EXPECT_TRUE(m.Bounds().IsEmpty());
  EXPECT_THAT(m.AttributeBounds(0), Eq(std::nullopt));
}

TEST(MeshTest, CreateWithDefaultFormat) {
  absl::StatusOr<Mesh> m = Mesh::Create(MeshFormat(),
                                        {// Position
                                         {5, 10, 20},
                                         {50, -30, 12}},
                                        // Triangles
                                        {0, 1, 2});
  ASSERT_THAT(m, IsOk());

  EXPECT_EQ(m->VertexCount(), 3);
  EXPECT_EQ(m->TriangleCount(), 1);
  EXPECT_THAT(m->Format(), MeshFormatEq(MeshFormat()));
  EXPECT_EQ(m->VertexPositionAttributeIndex(), 0);
  // The default `MeshFormat` has a packed vertex stride of 8 bytes.
  EXPECT_EQ(m->VertexStride(), 8);
  EXPECT_EQ(m->IndexStride(), 2);
  EXPECT_THAT(m->VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq(
                  {{{{.offset = 0, .scale = 1}, {.offset = 0, .scale = 1}}}}));
  EXPECT_EQ(m->VertexPosition(0), (Point{5, 50}));
  EXPECT_EQ(m->VertexPosition(1), (Point{10, -30}));
  EXPECT_EQ(m->VertexPosition(2), (Point{20, 12}));
  EXPECT_THAT(m->Bounds(),
              BoxAccumulatorEq(Box::FromTwoPoints({5, -30}, {20, 50})));
  EXPECT_THAT(m->AttributeBounds(0),
              Optional(MeshAttributeBoundsEq(
                  {.minimum = {5, -30}, .maximum = {20, 50}})));
  EXPECT_THAT(m->TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(m->GetTriangle(0), TriangleEq({{5, 50}, {10, -30}, {20, 12}}));
}

TEST(MeshTest, CreateWithCustomFormat) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat3PackedInTwoFloats,
                           MeshFormat::AttributeId::kCustom0},
                          {MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition}},
                         MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  absl::StatusOr<Mesh> m = Mesh::Create(*format,
                                        {// Custom attribute
                                         {-200, 100, 500},
                                         {4, 5, 6},
                                         {.1, 25, -5},
                                         // Color
                                         {0, .5, 1},
                                         {.9, .5, .1},
                                         {.5, 1, .5},
                                         {1, 1, 1},
                                         // Position
                                         {17, -12, 5},
                                         {123, 456, 789}},
                                        // Triangles
                                        {0, 1, 2});
  ASSERT_THAT(m, IsOk());

  EXPECT_EQ(m->VertexCount(), 3);
  EXPECT_EQ(m->TriangleCount(), 1);
  EXPECT_THAT(m->Format(), MeshFormatEq(*format));
  EXPECT_EQ(m->VertexPositionAttributeIndex(), 2);
  EXPECT_EQ(m->VertexStride(), 16);
  EXPECT_EQ(m->IndexStride(), 2);

  EXPECT_THAT(m->VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq(
                  {{{{.offset = -200, .scale = 700. / kMax16Bits},
                     {.offset = 4, .scale = 2. / kMax16Bits},
                     {.offset = -5, .scale = 30. / kMax16Bits}}}}));
  EXPECT_THAT(
      m->VertexAttributeUnpackingParams(1),
      MeshAttributeCodingParamsEq({{{{.offset = 0, .scale = 1. / kMax6Bits},
                                     {.offset = 0.1, .scale = 0.8 / kMax6Bits},
                                     {.offset = 0.5, .scale = 0.5 / kMax6Bits},
                                     {.offset = 1, .scale = 1}}}}));
  EXPECT_THAT(m->VertexAttributeUnpackingParams(2),
              MeshAttributeCodingParamsEq(
                  {{{{.offset = -12, .scale = 29. / kMax12Bits},
                     {.offset = 123, .scale = 666. / kMax12Bits}}}}));

  EXPECT_THAT(m->TriangleIndices(0), ElementsAre(0, 1, 2));

  // The maximum error values for each component of the custom attribute are
  // approximately 5.34e-3, 1.53e-3, and 2.29e-4.
  EXPECT_THAT(m->FloatVertexAttribute(0, 0).Values(),
              Pointwise(FloatNear(6e-3), std::vector<float>{-200, 4, .1}));
  EXPECT_THAT(m->FloatVertexAttribute(1, 0).Values(),
              Pointwise(FloatNear(6e-3), std::vector<float>{100, 5, 25}));
  EXPECT_THAT(m->FloatVertexAttribute(2, 0).Values(),
              Pointwise(FloatNear(6e-3), std::vector<float>{500, 6, -5}));
  EXPECT_THAT(m->AttributeBounds(0),
              Optional(MeshAttributeBoundsNear(
                  {.minimum = {-200, 4, -5}, .maximum = {500, 6, 25}}, 6e-3)));

  // The maximum error values for each color component are 7.94e-3, 6.35e-3,
  // 3.97e-3, and 0.
  EXPECT_THAT(m->FloatVertexAttribute(0, 1).Values(),
              Pointwise(FloatNear(.008), std::vector<float>{0, .9, .5, 1}));
  EXPECT_THAT(m->FloatVertexAttribute(1, 1).Values(),
              Pointwise(FloatNear(.008), std::vector<float>{.5, .5, 1, 1}));
  EXPECT_THAT(m->FloatVertexAttribute(2, 1).Values(),
              Pointwise(FloatNear(.008), std::vector<float>{1, .1, .5, 1}));
  EXPECT_THAT(
      m->AttributeBounds(1),
      Optional(MeshAttributeBoundsNear(
          {.minimum = {0, .1, .5, 1}, .maximum = {1, 0.9, 1, 1}}, 0.008)));

  // The maximum error values for each position component are approximately
  // 3.54e-3 and 8.13e-2.
  EXPECT_THAT(m->VertexPosition(0), PointNear({17, 123}, 0.0036, 0.082));
  EXPECT_THAT(m->VertexPosition(1), PointNear({-12, 456}, 0.0036, 0.082));
  EXPECT_THAT(m->VertexPosition(2), PointNear({5, 789}, 0.0036, 0.082));
  EXPECT_THAT(
      m->Bounds(),
      BoxAccumulatorNear(Box::FromTwoPoints({-12, 123}, {17, 789}), 0.082));
  EXPECT_THAT(m->AttributeBounds(2),
              Optional(MeshAttributeBoundsNear(
                  {.minimum = {-12, 123}, .maximum = {17, 789}}, 0.082)));
  EXPECT_THAT(m->GetTriangle(0),
              TriangleNear({{17, 123}, {-12, 456}, {5, 789}}, 0.082));
}

TEST(MeshTest, CreateEmptyMeshWithDefaultFormat) {
  absl::StatusOr<Mesh> m = Mesh::Create(MeshFormat(), {{}, {}}, {});
  ASSERT_THAT(m, IsOk());

  EXPECT_EQ(m->VertexCount(), 0);
  EXPECT_EQ(m->TriangleCount(), 0);
  EXPECT_THAT(m->Format(), MeshFormatEq(MeshFormat()));
  EXPECT_EQ(m->VertexPositionAttributeIndex(), 0);
  EXPECT_THAT(m->VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq(
                  {{{{.offset = 0, .scale = 1}, {.offset = 0, .scale = 1}}}}));
  EXPECT_TRUE(m->Bounds().IsEmpty());
  EXPECT_THAT(m->AttributeBounds(0), Eq(std::nullopt));
}

TEST(MeshTest, CreateEmptyMeshWithCustomFormat) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat3PackedInTwoFloats,
                           MeshFormat::AttributeId::kCustom0},
                          {MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                           MeshFormat::AttributeId::kColorShiftHcl},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition}},
                         MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  absl::StatusOr<Mesh> m =
      Mesh::Create(*format, {{}, {}, {}, {}, {}, {}, {}, {}, {}}, {});
  ASSERT_THAT(m, IsOk());

  EXPECT_EQ(m->VertexCount(), 0);
  EXPECT_EQ(m->TriangleCount(), 0);
  EXPECT_THAT(m->Format(), MeshFormatEq(*format));
  EXPECT_EQ(m->VertexPositionAttributeIndex(), 2);
  EXPECT_THAT(m->VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq({{{{.offset = 0, .scale = 1},
                                             {.offset = 0, .scale = 1},
                                             {.offset = 0, .scale = 1}}}}));
  EXPECT_THAT(m->VertexAttributeUnpackingParams(1),
              MeshAttributeCodingParamsEq({{{{.offset = 0, .scale = 1},
                                             {.offset = 0, .scale = 1},
                                             {.offset = 0, .scale = 1},
                                             {.offset = 0, .scale = 1}}}}));
  EXPECT_THAT(m->VertexAttributeUnpackingParams(2),
              MeshAttributeCodingParamsEq(
                  {{{{.offset = 0, .scale = 1}, {.offset = 0, .scale = 1}}}}));
  EXPECT_TRUE(m->Bounds().IsEmpty());
  EXPECT_THAT(m->AttributeBounds(0), Eq(std::nullopt));
  EXPECT_THAT(m->AttributeBounds(1), Eq(std::nullopt));
  EXPECT_THAT(m->AttributeBounds(2), Eq(std::nullopt));
}

TEST(MeshTest, CreateWithMultipleTriangles) {
  //   3---2
  //  / \ / \
  // 4---0---1
  //  \ / \ /
  //   5---6
  absl::StatusOr<Mesh> m = Mesh::Create(MeshFormat(),
                                        {// Position
                                         {0, 2, 1, -1, -2, -1, 1},
                                         {0, 0, 2, 2, 0, -2, -2}},
                                        // Triangles
                                        {0, 1, 2,  //
                                         0, 2, 3,  //
                                         0, 3, 4,  //
                                         0, 4, 5,  //
                                         0, 5, 6,  //
                                         0, 6, 1});
  ASSERT_THAT(m, IsOk());

  EXPECT_EQ(m->VertexCount(), 7);
  EXPECT_EQ(m->TriangleCount(), 6);
  EXPECT_THAT(m->Format(), MeshFormatEq(MeshFormat()));
  EXPECT_EQ(m->VertexPositionAttributeIndex(), 0);
  // The default `MeshFormat` has a packed vertex stride of 8 bytes.
  EXPECT_EQ(m->VertexStride(), 8);
  EXPECT_EQ(m->IndexStride(), 2);
  EXPECT_THAT(m->VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq(
                  {{{{.offset = 0, .scale = 1}, {.offset = 0, .scale = 1}}}}));
  EXPECT_EQ(m->VertexPosition(0), (Point{0, 0}));
  EXPECT_EQ(m->VertexPosition(1), (Point{2, 0}));
  EXPECT_EQ(m->VertexPosition(2), (Point{1, 2}));
  EXPECT_EQ(m->VertexPosition(3), (Point{-1, 2}));
  EXPECT_EQ(m->VertexPosition(4), (Point{-2, 0}));
  EXPECT_EQ(m->VertexPosition(5), (Point{-1, -2}));
  EXPECT_EQ(m->VertexPosition(6), (Point{1, -2}));

  EXPECT_THAT(m->TriangleIndices(0), ElementsAre(0, 1, 2));
  EXPECT_THAT(m->TriangleIndices(1), ElementsAre(0, 2, 3));
  EXPECT_THAT(m->TriangleIndices(2), ElementsAre(0, 3, 4));
  EXPECT_THAT(m->TriangleIndices(3), ElementsAre(0, 4, 5));
  EXPECT_THAT(m->TriangleIndices(4), ElementsAre(0, 5, 6));
  EXPECT_THAT(m->TriangleIndices(5), ElementsAre(0, 6, 1));

  EXPECT_THAT(m->GetTriangle(0), TriangleEq({{0, 0}, {2, 0}, {1, 2}}));
  EXPECT_THAT(m->GetTriangle(1), TriangleEq({{0, 0}, {1, 2}, {-1, 2}}));
  EXPECT_THAT(m->GetTriangle(2), TriangleEq({{0, 0}, {-1, 2}, {-2, 0}}));
  EXPECT_THAT(m->GetTriangle(3), TriangleEq({{0, 0}, {-2, 0}, {-1, -2}}));
  EXPECT_THAT(m->GetTriangle(4), TriangleEq({{0, 0}, {-1, -2}, {1, -2}}));
  EXPECT_THAT(m->GetTriangle(5), TriangleEq({{0, 0}, {1, -2}, {2, 0}}));
}

TEST(MeshTest, CreateWithAllPackingParams) {
  absl::StatusOr<Mesh> m = Mesh::Create(
      *MeshFormat::Create(
          {{AttrType::kFloat3PackedInTwoFloats,
            MeshFormat::AttributeId::kCustom0},
           {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
           {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition}},
          MeshFormat::IndexFormat::k32BitUnpacked16BitPacked),
      // Custom attribute
      {{-200, 100, 500},
       {4, 5, 6},
       {.1, 25, -5},
       // Color
       {0, .5, 1},
       {.9, .5, .1},
       {.5, 1, .5},
       {1, 1, 1},
       // Position
       {17, -12, 5},
       {123, 456, 789}},
      // Triangles
      {0, 1, 2},
      {MeshAttributeCodingParams{{{.offset = -1000, .scale = 1},
                                  {.offset = 3, .scale = 0.1},
                                  {.offset = -10, .scale = 0.01}}},
       MeshAttributeCodingParams{{{.offset = 0, .scale = 0.1},
                                  {.offset = 0, .scale = 0.1},
                                  {.offset = 0, .scale = 0.1},
                                  {.offset = 0, .scale = 0.1}}},
       MeshAttributeCodingParams{
           {{.offset = -20, .scale = 0.5}, {.offset = 100, .scale = .2}}}});
  ASSERT_THAT(m, IsOk());

  EXPECT_THAT(m->VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq({{{.offset = -1000, .scale = 1},
                                            {.offset = 3, .scale = 0.1},
                                            {.offset = -10, .scale = 0.01}}}));
  EXPECT_THAT(m->VertexAttributeUnpackingParams(1),
              MeshAttributeCodingParamsEq({{{.offset = 0, .scale = 0.1},
                                            {.offset = 0, .scale = 0.1},
                                            {.offset = 0, .scale = 0.1},
                                            {.offset = 0, .scale = 0.1}}}));
  EXPECT_THAT(m->VertexAttributeUnpackingParams(2),
              MeshAttributeCodingParamsEq({{{.offset = -20, .scale = 0.5},
                                            {.offset = 100, .scale = .2}}}));

  // The chosen packing transform can represent these values nearly exactly
  EXPECT_THAT(m->FloatVertexAttribute(0, 0).Values(),
              Pointwise(FloatNear(1e-6), std::vector<float>{-200, 4, .1}));
  EXPECT_THAT(m->FloatVertexAttribute(1, 0).Values(),
              Pointwise(FloatEq(), std::vector<float>{100, 5, 25}));
  EXPECT_THAT(m->FloatVertexAttribute(2, 0).Values(),
              Pointwise(FloatEq(), std::vector<float>{500, 6, -5}));

  // The chosen packing transform can represent these values exactly.
  EXPECT_THAT(m->FloatVertexAttribute(0, 1).Values(),
              Pointwise(FloatEq(), std::vector<float>{0, .9, .5, 1}));
  EXPECT_THAT(m->FloatVertexAttribute(1, 1).Values(),
              Pointwise(FloatEq(), std::vector<float>{.5, .5, 1, 1}));
  EXPECT_THAT(m->FloatVertexAttribute(2, 1).Values(),
              Pointwise(FloatEq(), std::vector<float>{1, .1, .5, 1}));

  // The chosen packing transform can represent these values exactly.
  EXPECT_THAT(m->VertexPosition(0), PointEq({17, 123}));
  EXPECT_THAT(m->VertexPosition(1), PointEq({-12, 456}));
  EXPECT_THAT(m->VertexPosition(2), PointEq({5, 789}));
}

TEST(MeshTest, CreateWithSomePackingParams) {
  absl::StatusOr<Mesh> m = Mesh::Create(
      *MeshFormat::Create(
          {{AttrType::kFloat3PackedInTwoFloats,
            MeshFormat::AttributeId::kCustom0},
           {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
           {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition}},
          MeshFormat::IndexFormat::k32BitUnpacked16BitPacked),
      // Custom Attribute
      {{-200, 100, 500},
       {4, 5, 6},
       {.1, 25, -5},
       // Color
       {0, .5, 1},
       {.9, .5, .1},
       {.5, 1, .5},
       {1, 1, 1},
       // Position
       {17, -12, 5},
       {123, 456, 789}},
      // Triangles
      {0, 1, 2},
      {std::nullopt,
       MeshAttributeCodingParams{{{.offset = 0, .scale = 0.1},
                                  {.offset = 0, .scale = 0.1},
                                  {.offset = 0, .scale = 0.1},
                                  {.offset = 0, .scale = 0.1}}},
       std::nullopt});
  ASSERT_THAT(m, IsOk());

  EXPECT_THAT(m->VertexAttributeUnpackingParams(0),
              MeshAttributeCodingParamsEq(
                  {{{{.offset = -200, .scale = 700. / kMax16Bits},
                     {.offset = 4, .scale = 2. / kMax16Bits},
                     {.offset = -5, .scale = 30. / kMax16Bits}}}}));
  EXPECT_THAT(m->VertexAttributeUnpackingParams(1),
              MeshAttributeCodingParamsEq({{{.offset = 0, .scale = 0.1},
                                            {.offset = 0, .scale = 0.1},
                                            {.offset = 0, .scale = 0.1},
                                            {.offset = 0, .scale = 0.1}}}));
  EXPECT_THAT(m->VertexAttributeUnpackingParams(2),
              MeshAttributeCodingParamsEq(
                  {{{{.offset = -12, .scale = 29. / kMax12Bits},
                     {.offset = 123, .scale = 666. / kMax12Bits}}}}));

  EXPECT_THAT(m->TriangleIndices(0), ElementsAre(0, 1, 2));

  // This attribute uses the default unpacking transform; the maximum error
  // values for each component of the custom attribute are approximately
  // 5.34e-3, 1.53e-3, and 2.29e-4, so we check values with a tolerance just
  // higher than the greatest of these.
  EXPECT_THAT(m->FloatVertexAttribute(0, 0).Values(),
              Pointwise(FloatNear(6e-3), std::vector<float>{-200, 4, .1}));
  EXPECT_THAT(m->FloatVertexAttribute(1, 0).Values(),
              Pointwise(FloatNear(6e-3), std::vector<float>{100, 5, 25}));
  EXPECT_THAT(m->FloatVertexAttribute(2, 0).Values(),
              Pointwise(FloatNear(6e-3), std::vector<float>{500, 6, -5}));
  EXPECT_THAT(m->AttributeBounds(0),
              Optional(MeshAttributeBoundsNear(
                  {.minimum = {-200, 4, -5}, .maximum = {500, 6, 25}}, 6e-3)));

  // The chosen unpacking transform can represent these with no error.
  EXPECT_THAT(m->FloatVertexAttribute(0, 1).Values(),
              Pointwise(FloatEq(), std::vector<float>{0, .9, .5, 1}));
  EXPECT_THAT(m->FloatVertexAttribute(1, 1).Values(),
              Pointwise(FloatEq(), std::vector<float>{.5, .5, 1, 1}));
  EXPECT_THAT(m->FloatVertexAttribute(2, 1).Values(),
              Pointwise(FloatEq(), std::vector<float>{1, .1, .5, 1}));

  // This attribute uses the default unpacking transform; the maximum error
  // values for each position component are approximately 3.54e-3 and 8.13e-2.
  EXPECT_THAT(m->VertexPosition(0), PointNear({17, 123}, 0.0036, 0.082));
  EXPECT_THAT(m->VertexPosition(1), PointNear({-12, 456}, 0.0036, 0.082));
  EXPECT_THAT(m->VertexPosition(2), PointNear({5, 789}, 0.0036, 0.082));
}

TEST(MeshTest, CreateStoresPostQuantizationBounds) {
  // Custom packing params: std::round expands bounds beyond raw inputs.
  absl::StatusOr<Mesh> custom = Mesh::Create(
      MakeSinglePackedPositionFormat(), {{0.4f, 5.f, 10.6f}, {1.3f, 5.f, 9.7f}},
      {0, 1, 2},
      {MeshAttributeCodingParams{
          {{.offset = 0.f, .scale = 1.f}, {.offset = 0.f, .scale = 1.f}}}});
  ASSERT_THAT(custom, IsOk());
  EXPECT_THAT(custom->Bounds(),
              BoxAccumulatorEq(Box::FromTwoPoints({0.f, 1.f}, {11.f, 10.f})));
  for (uint32_t i = 0; i < custom->VertexCount(); ++i) {
    EXPECT_TRUE(custom->Bounds().AsBox()->Contains(custom->VertexPosition(i)));
  }

  // Default packing params with float32 rounding overshoot on max_q * scale +
  // offset.
  absl::StatusOr<Mesh> overshoot =
      Mesh::Create(MakeSinglePackedPositionFormat(),
                   {{-1.f, -0.5f, 0.1f}, {-1.f, -0.7f, -0.4f}}, {0, 1, 2});
  ASSERT_THAT(overshoot, IsOk());
  ASSERT_GT(overshoot->VertexPosition(2).x, 0.1f);
  ASSERT_GT(overshoot->VertexPosition(2).y, -0.4f);
  for (uint32_t i = 0; i < overshoot->VertexCount(); ++i) {
    EXPECT_TRUE(
        overshoot->Bounds().AsBox()->Contains(overshoot->VertexPosition(i)));
  }
}

TEST(MeshTest, CreateErrorsWithNonFiniteUnpackedBounds) {
  // 3.402e38f quantizes to 1, which unpacks to 3.35e38f + 1.0e37f = +inf.
  EXPECT_THAT(
      Mesh::Create(
          MakeSinglePackedPositionFormat(), {{3.35e38f, 3.402e38f}, {0.f, 1.f}},
          {},
          {MeshAttributeCodingParams{{{.offset = 3.35e38f, .scale = 1.0e37f},
                                      {.offset = 0.f, .scale = 1.f}}}}),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("Non-finite")));
}

template <typename T>
std::vector<std::byte> AsByteVector(absl::Span<const T> t_data) {
  std::vector<std::byte> byte_data(sizeof(T) * t_data.size());
  std::memcpy(byte_data.data(), t_data.data(), byte_data.size());
  return byte_data;
}

TEST(MeshTest, RawVertexDataDefaultFormat) {
  absl::StatusOr<Mesh> m = Mesh::Create(MeshFormat(),
                                        {// Position
                                         {5, 10},
                                         {15, 20}},
                                        // Triangles
                                        {});
  ASSERT_THAT(m, IsOk());

  EXPECT_THAT(m->RawVertexData(),
              ElementsAreArray(AsByteVector<float>({5, 15, 10, 20})));
}

TEST(MeshTest, RawVertexDataCustomFormat) {
  absl::StatusOr<Mesh> m = Mesh::Create(
      *MeshFormat::Create({{MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                            MeshFormat::AttributeId::kColorShiftHcl},
                           {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                            MeshFormat::AttributeId::kPosition}},
                          MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
      {// Color
       {0, .5, 1},
       {.9, .5, .1},
       {.5, 1, .5},
       {1, 1, 1},
       // Position
       {17, -12, 5},
       {123, 456, 789}},
      // Triangles
      {});
  ASSERT_THAT(m, IsOk());
  EXPECT_THAT(m->RawVertexData(),
              ElementsAreArray(AsByteVector<float>(
                  {258048, 16773120, 8261568, 2047, 16515072, 9838591})));
}

TEST(MeshTest, RawIndexData) {
  absl::StatusOr<Mesh> m = Mesh::Create(MeshFormat(),
                                        {// Position
                                         {0, 0, 0, 0, 0},
                                         {0, 0, 0, 0, 0}},
                                        // Triangles
                                        {0, 1, 2,  //
                                         0, 2, 3,  //
                                         0, 3, 4,  //
                                         0, 4, 1});
  ASSERT_THAT(m, IsOk());

  EXPECT_THAT(m->RawIndexData(),
              ElementsAreArray(AsByteVector<uint16_t>({0, 1, 2,  //
                                                       0, 2, 3,  //
                                                       0, 3, 4,  //
                                                       0, 4, 1})));
}

TEST(MeshTest, CreateErrorWhenPositionMissingComponent) {
  EXPECT_THAT(Mesh::Create(MeshFormat(),
                           {// Position -- missing a component
                            {5, 10, 20}},
                           // Triangles
                           {}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("Wrong number of vertex attributes")));
}

TEST(MeshTest, CreateErrorWhenPositionHasExtraComponent) {
  EXPECT_THAT(Mesh::Create(MeshFormat(),
                           {// Position -- extra component
                            {5, 10, 20},
                            {50, -30, 12},
                            {1, 2, 3}},
                           // Triangles
                           {}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("Wrong number of vertex attributes")));
}

TEST(MeshTest, CreationErrorTooManyVerticesForIndex) {
  constexpr int kMaxVerticesForIndex = 1 << 16;
  std::vector<float> position_x;
  std::vector<float> position_y;
  position_x.resize(kMaxVerticesForIndex);
  position_y.resize(kMaxVerticesForIndex);
  EXPECT_THAT(Mesh::Create(MeshFormat(), {position_x, position_y}, {}), IsOk());

  position_x.resize(kMaxVerticesForIndex + 1);
  position_y.resize(kMaxVerticesForIndex + 1);
  EXPECT_THAT(
      Mesh::Create(MeshFormat(), {position_x, position_y}, {}),
      StatusIs(
          absl::StatusCode::kInvalidArgument,
          HasSubstr("more vertices than can be represented by the index")));
}

TEST(MeshTest, CreationErrorAttributesHaveDifferentSizes) {
  EXPECT_THAT(Mesh::Create(MeshFormat(),
                           {// Position
                            {1, 2, 3, 4},
                            {5, 6, 7, 8, 9}},
                           // Triangles
                           {}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("unequal lengths")));
}

TEST(MeshTest, CreatonErrorInfValue) {
  constexpr float kInf = std::numeric_limits<float>::infinity();
  EXPECT_THAT(Mesh::Create(MeshFormat(), {{1, 2, 3}, {1, 2, kInf}}, {}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("Non-finite value")));
}

TEST(MeshTest, CreatonErrorNegInfValue) {
  constexpr float kInf = std::numeric_limits<float>::infinity();
  EXPECT_THAT(Mesh::Create(MeshFormat(), {{1, 2, 3}, {1, 2, -kInf}}, {}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("Non-finite value")));
}

TEST(MeshTest, CreatonErrorNanValue) {
  EXPECT_THAT(
      Mesh::Create(MeshFormat(), {{1, 2, 3}, {1, 2, std::nanf("")}}, {}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("Non-finite value")));
}

TEST(MeshTest, CreationErrorRangeLargerThanFloatMax) {
  EXPECT_THAT(
      Mesh::Create(*MeshFormat::Create(
                       {{MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                         MeshFormat::AttributeId::kPosition}},
                       MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
                   {// Position
                    {1, 3e38, -3e38},
                    {1, 2, 3}},
                   // Triangles
                   {}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("exceeds float precision")));
}

TEST(MeshTest, CreationErrorTriangleIndicesTwoNotDivisibleByThree) {
  EXPECT_THAT(Mesh::Create(MeshFormat(),
                           {// Position
                            {1, 2, 3, 4},
                            {5, 6, 7, 9}},
                           // Triangles
                           {0, 1}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("divisible by 3")));
}

TEST(MeshTest, CreationErrorTriangleIndicesFourNotDivisibleByThree) {
  EXPECT_THAT(Mesh::Create(MeshFormat(),
                           {// Position
                            {1, 2, 3, 4},
                            {5, 6, 7, 9}},
                           // Triangles
                           {0, 1, 2, 3}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("divisible by 3")));
}

TEST(MeshTest, CreationErrorTriangleRefersToNonExistentVertex) {
  EXPECT_THAT(Mesh::Create(MeshFormat(),
                           {// Position
                            {1, 2, 3, 4},
                            {5, 6, 7, 9}},
                           // Triangles;
                           {0, 1, 4}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("non-existent vertex")));
}

TEST(MeshTest, CreationErrorWrongNumberOfPackingParams) {
  EXPECT_THAT(
      Mesh::Create(
          // The default format has one attribute (position) with two components
          MeshFormat(),
          // Position
          {{1, 2, 3}, {4, 5, 6}},
          // Triangles
          {0, 1, 2},
          {MeshAttributeCodingParams{
               {{.offset = -20, .scale = 0.25}, {.offset = 1, .scale = 0.5}}},
           MeshAttributeCodingParams{
               {{.offset = -20, .scale = 0.25}, {.offset = 1, .scale = 0.5}}}}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("Wrong number of coding params")));
}

TEST(MeshTest, CreationErrorPackingParamsForUnpackedType) {
  EXPECT_THAT(
      Mesh::Create(
          *MeshFormat::Create(
              {{AttrType::kFloat1Unpacked, MeshFormat::AttributeId::kCustom0},
               {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition}},
              MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
          {// Custom attribute
           {-200, 100, 500},
           // Position
           {17, -12, 5},
           {123, 456, 789}},
          // Triangles
          {0, 1, 2},
          {MeshAttributeCodingParams{{{.offset = 1234, .scale = .1234}}},
           MeshAttributeCodingParams{{{.offset = -20, .scale = 0.25},
                                      {.offset = 100, .scale = 0.5}}}}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("but the attribute type is unpacked")));
}

TEST(MeshTest, CreationErrorInvalidPackingParams) {
  EXPECT_THAT(
      Mesh::Create(
          MakeSinglePackedPositionFormat(),
          // Position
          {{1, 2, 3}, {4, 5, 6}},
          // Triangles
          {0, 1, 2},
          {MeshAttributeCodingParams{{{.offset = -20, .scale = 0.25}}}}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("not valid for that type")));

  EXPECT_THAT(
      Mesh::Create(
          MakeSinglePackedPositionFormat(),
          // Position
          {{1, 2, 3}, {4, 5, 6}},
          // Triangles
          {0, 1, 2},
          {MeshAttributeCodingParams{{{.offset = -20, .scale = std::nanf("")},
                                      {.offset = 1, .scale = 0.5}}}}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("not valid for that type")));
}

TEST(MeshTest, CreationErrorPackingParamsCanNotRepresentAllValues) {
  EXPECT_THAT(
      Mesh::Create(
          MakeSinglePackedPositionFormat(),
          // Position
          {{1, 2, 3}, {4, 5, 6}},
          // Triangles
          {0, 1, 2},
          // Can't represent maximum value.
          {MeshAttributeCodingParams{
              {// This can represent value in [0, 1023.75].
               {.offset = 0, .scale = 0.25},
               // This can represent value in [-2047, 0.5], which does not
               // cover the range of values needed for the y-coordinate.
               {.offset = -2047, .scale = 0.5}}}}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("cannot represent all values")));
}

TEST(MeshTest, CloneDefaultConstructedMesh) {
  Mesh original;

  Mesh clone = original;

  EXPECT_EQ(clone.VertexCount(), original.VertexCount());
  EXPECT_THAT(clone.Format(), MeshFormatEq(original.Format()));
  EXPECT_EQ(clone.VertexPositionAttributeIndex(),
            original.VertexPositionAttributeIndex());
  EXPECT_EQ(clone.VertexStride(), original.VertexStride());
  EXPECT_EQ(clone.IndexStride(), original.IndexStride());
  EXPECT_THAT(
      clone.VertexAttributeUnpackingParams(0),
      MeshAttributeCodingParamsEq(original.VertexAttributeUnpackingParams(0)));
  EXPECT_THAT(clone.RawVertexData(),
              ElementsAreArray(original.RawVertexData()));
  EXPECT_THAT(clone.RawIndexData(), ElementsAreArray(original.RawIndexData()));
  EXPECT_THAT(clone.Bounds(), BoxAccumulatorEq(original.Bounds()));
  EXPECT_THAT(clone.AttributeBounds(0), Eq(std::nullopt));
}

TEST(MeshTest, CloneNonDefaultEmptyMesh) {
  absl::StatusOr<Mesh> original = Mesh::Create(
      *MeshFormat::Create({{MeshFormat::AttributeType::kFloat3PackedInTwoFloats,
                            MeshFormat::AttributeId::kCustom0},
                           {MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                            MeshFormat::AttributeId::kColorShiftHcl},
                           {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                            MeshFormat::AttributeId::kPosition}},
                          MeshFormat::IndexFormat::k32BitUnpacked16BitPacked),
      {{}, {}, {}, {}, {}, {}, {}, {}, {}}, {});
  ASSERT_THAT(original, IsOk());

  Mesh clone = *original;

  EXPECT_EQ(clone.VertexCount(), original->VertexCount());
  EXPECT_THAT(clone.Format(), MeshFormatEq(original->Format()));
  EXPECT_EQ(clone.VertexPositionAttributeIndex(),
            original->VertexPositionAttributeIndex());
  EXPECT_EQ(clone.VertexStride(), original->VertexStride());
  EXPECT_EQ(clone.IndexStride(), original->IndexStride());
  EXPECT_THAT(
      clone.VertexAttributeUnpackingParams(0),
      MeshAttributeCodingParamsEq(original->VertexAttributeUnpackingParams(0)));
  EXPECT_THAT(
      clone.VertexAttributeUnpackingParams(1),
      MeshAttributeCodingParamsEq(original->VertexAttributeUnpackingParams(1)));
  EXPECT_THAT(
      clone.VertexAttributeUnpackingParams(2),
      MeshAttributeCodingParamsEq(original->VertexAttributeUnpackingParams(2)));
  EXPECT_THAT(clone.RawVertexData(),
              ElementsAreArray(original->RawVertexData()));
  EXPECT_THAT(clone.RawIndexData(), ElementsAreArray(original->RawIndexData()));
  EXPECT_THAT(clone.Bounds(), BoxAccumulatorEq(original->Bounds()));
  EXPECT_THAT(clone.AttributeBounds(0), Eq(std::nullopt));
  EXPECT_THAT(clone.AttributeBounds(1), Eq(std::nullopt));
  EXPECT_THAT(clone.AttributeBounds(2), Eq(std::nullopt));
}

TEST(MeshTest, CloneNonEmptyMesh) {
  absl::StatusOr<Mesh> original = Mesh::Create(
      *MeshFormat::Create({{MeshFormat::AttributeType::kFloat3PackedInTwoFloats,
                            MeshFormat::AttributeId::kCustom0},
                           {MeshFormat::AttributeType::kFloat4PackedInOneFloat,
                            MeshFormat::AttributeId::kColorShiftHcl},
                           {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                            MeshFormat::AttributeId::kPosition}},
                          MeshFormat::IndexFormat::k32BitUnpacked16BitPacked),
      {// Custom attribute
       {-200, 100, 500},
       {4, 5, 6},
       {.1, 25, -5},
       // Color
       {0, .5, 1},
       {.9, .5, .1},
       {.5, 1, .5},
       {1, 1, 1},
       // Position
       {17, -12, 5},
       {123, 456, 789}},
      // Triangles
      {0, 1, 2});
  ASSERT_THAT(original, IsOk());

  Mesh clone = *original;

  EXPECT_EQ(clone.VertexCount(), original->VertexCount());
  EXPECT_THAT(clone.Format(), MeshFormatEq(original->Format()));
  EXPECT_EQ(clone.VertexPositionAttributeIndex(),
            original->VertexPositionAttributeIndex());
  EXPECT_EQ(clone.VertexStride(), original->VertexStride());
  EXPECT_EQ(clone.IndexStride(), original->IndexStride());
  EXPECT_THAT(
      clone.VertexAttributeUnpackingParams(0),
      MeshAttributeCodingParamsEq(original->VertexAttributeUnpackingParams(0)));
  EXPECT_THAT(
      clone.VertexAttributeUnpackingParams(1),
      MeshAttributeCodingParamsEq(original->VertexAttributeUnpackingParams(1)));
  EXPECT_THAT(
      clone.VertexAttributeUnpackingParams(2),
      MeshAttributeCodingParamsEq(original->VertexAttributeUnpackingParams(2)));
  EXPECT_THAT(clone.RawVertexData(),
              ElementsAreArray(original->RawVertexData()));
  EXPECT_THAT(clone.RawIndexData(), ElementsAreArray(original->RawIndexData()));
  EXPECT_THAT(clone.Bounds(), BoxAccumulatorEq(original->Bounds()));
  EXPECT_THAT(clone.AttributeBounds(0),
              Optional(MeshAttributeBoundsEq(*original->AttributeBounds(0))));
  EXPECT_THAT(clone.AttributeBounds(1),
              Optional(MeshAttributeBoundsEq(*original->AttributeBounds(1))));
  EXPECT_THAT(clone.AttributeBounds(2),
              Optional(MeshAttributeBoundsEq(*original->AttributeBounds(2))));
  EXPECT_THAT(clone.VertexPosition(0), PointEq(original->VertexPosition(0)));
  EXPECT_THAT(clone.FloatVertexAttribute(0, 0).Values(),
              ElementsAreArray(original->FloatVertexAttribute(0, 0).Values()));
  EXPECT_THAT(clone.FloatVertexAttribute(0, 1).Values(),
              ElementsAreArray(original->FloatVertexAttribute(0, 1).Values()));
  EXPECT_THAT(clone.FloatVertexAttribute(0, 2).Values(),
              ElementsAreArray(original->FloatVertexAttribute(0, 2).Values()));
  EXPECT_THAT(clone.VertexPosition(1), PointEq(original->VertexPosition(1)));
  EXPECT_THAT(clone.FloatVertexAttribute(1, 0).Values(),
              ElementsAreArray(original->FloatVertexAttribute(1, 0).Values()));
  EXPECT_THAT(clone.FloatVertexAttribute(1, 1).Values(),
              ElementsAreArray(original->FloatVertexAttribute(1, 1).Values()));
  EXPECT_THAT(clone.FloatVertexAttribute(1, 2).Values(),
              ElementsAreArray(original->FloatVertexAttribute(1, 2).Values()));
  EXPECT_THAT(clone.VertexPosition(2), PointEq(original->VertexPosition(2)));
  EXPECT_THAT(clone.FloatVertexAttribute(2, 0).Values(),
              ElementsAreArray(original->FloatVertexAttribute(2, 0).Values()));
  EXPECT_THAT(clone.FloatVertexAttribute(2, 1).Values(),
              ElementsAreArray(original->FloatVertexAttribute(2, 1).Values()));
  EXPECT_THAT(clone.FloatVertexAttribute(2, 2).Values(),
              ElementsAreArray(original->FloatVertexAttribute(2, 2).Values()));
  EXPECT_THAT(clone.TriangleIndices(0),
              ElementsAreArray(original->TriangleIndices(0)));
}

TEST(MeshDeathTest, VertexIndexOutOfBounds) {
  // There is no EXPECT_DEBUG_DEATH_IF_SUPPORTED, so we only run these when
  // compiled in debug mode.
#ifndef NDEBUG
  absl::StatusOr<Mesh> m = Mesh::Create(MeshFormat(),
                                        {// Position
                                         {1, 2},
                                         {3, 4}},
                                        // Triangles
                                        {});
  ASSERT_THAT(m, IsOk());

  EXPECT_DEATH_IF_SUPPORTED(m->FloatVertexAttribute(3, 0), "");
  EXPECT_DEATH_IF_SUPPORTED(m->VertexPosition(3), "");
#else
  GTEST_SKIP() << "This tests behavior that is disabled in opt builds.";
#endif
}

TEST(MeshDeathTest, AttributeIndexOutOfBounds) {
  // There is no EXPECT_DEBUG_DEATH_IF_SUPPORTED, so we only run these when
  // compiled in debug mode.
#ifndef NDEBUG
  absl::StatusOr<Mesh> m = Mesh::Create(MeshFormat(),
                                        {// Position
                                         {1, 2},
                                         {3, 4}},
                                        // Triangles
                                        {});
  ASSERT_THAT(m, IsOk());

  EXPECT_DEATH_IF_SUPPORTED(m->FloatVertexAttribute(0, 1), "");
  EXPECT_DEATH_IF_SUPPORTED(m->VertexAttributeUnpackingParams(1), "");
  EXPECT_DEATH_IF_SUPPORTED(m->AttributeBounds(1), "");
#else
  GTEST_SKIP() << "This tests behavior that is disabled in opt builds.";
#endif
}

TEST(MeshDeathTest, TriangleIndexOutOfBounds) {
  // There is no EXPECT_DEBUG_DEATH_IF_SUPPORTED, so we only run these when
  // compiled in debug mode.
#ifndef NDEBUG
  absl::StatusOr<Mesh> m = Mesh::Create(MeshFormat(),
                                        {// Position
                                         {1, 2, 3, 4},
                                         {5, 6, 7, 8}},
                                        // Triangles
                                        {0, 1, 2,  //
                                         0, 2, 3});
  ASSERT_THAT(m, IsOk());

  EXPECT_DEATH_IF_SUPPORTED(m->TriangleIndices(3), "");
  EXPECT_DEATH_IF_SUPPORTED(m->GetTriangle(3), "");
#else
  GTEST_SKIP() << "This tests behavior that is disabled in opt builds.";
#endif
}

TEST(MeshTest, CreateFromQuantizedData) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
       {AttrType::kFloat1PackedInOneUnsignedByte, AttrId::kCustom0}},
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  std::vector<MeshAttributeCodingParams> coding_params = {
      {{{.offset = 10, .scale = 10.f / kMax12Bits},
        {.offset = 20, .scale = 10.f / kMax12Bits}}},
      {{{.offset = -1, .scale = 2.f / kMax6Bits},
        {.offset = -1, .scale = 2.f / kMax6Bits},
        {.offset = -1, .scale = 2.f / kMax6Bits},
        {.offset = -1, .scale = 2.f / kMax6Bits}}},
      {{{.offset = 0, .scale = 100.f / kMax8Bits}}}};
  const std::vector<uint32_t> x = {0, 2048, 4095};
  const std::vector<uint32_t> y = {0, 4095, 2048};
  const std::vector<uint32_t> h0 = {0, 32, 16};
  const std::vector<uint32_t> h1 = {16, 0, 32};
  const std::vector<uint32_t> h2 = {32, 0, 63};
  const std::vector<uint32_t> h3 = {32, 32, 32};
  const std::vector<uint32_t> c0 = {0, 64, 128};

  const std::vector<uint32_t> triangles = {0, 1, 2};

  absl::StatusOr<Mesh> m = Mesh::CreateFromQuantizedData(
      *format, {x, y, h0, h1, h2, h3, c0}, triangles, coding_params);
  ASSERT_THAT(m, IsOk());

  EXPECT_THAT(m->Format(), MeshFormatEq(*format));

  EXPECT_EQ(m->VertexCount(), 3);
  EXPECT_THAT(m->VertexPosition(0), PointNear({10.f, 20.f}, 1e-2));
  EXPECT_THAT(m->VertexPosition(1), PointNear({15.f, 30.f}, 1e-2));
  EXPECT_THAT(m->VertexPosition(2), PointNear({20.f, 25.f}, 1e-2));

  EXPECT_EQ(m->TriangleCount(), 1);
  EXPECT_THAT(m->TriangleIndices(0), ElementsAre(0, 1, 2));

  EXPECT_THAT(m->FloatVertexAttribute(0, 1).Values(),
              Pointwise(FloatNear(2e-2), {-1.f, -.5f, 0.f, 0.f}));
  EXPECT_THAT(m->FloatVertexAttribute(1, 1).Values(),
              Pointwise(FloatNear(2e-2), {0.f, -1.f, -1.f, 0.f}));
  EXPECT_THAT(m->FloatVertexAttribute(2, 1).Values(),
              Pointwise(FloatNear(2e-2), {-.5f, 0.f, 1.f, 0.f}));

  EXPECT_THAT(m->FloatVertexAttribute(0, 2).Values(),
              Pointwise(FloatNear(2e-1), {0.f}));
  EXPECT_THAT(m->FloatVertexAttribute(1, 2).Values(),
              Pointwise(FloatNear(2e-1), {25.f}));
  EXPECT_THAT(m->FloatVertexAttribute(2, 2).Values(),
              Pointwise(FloatNear(2e-1), {50.f}));

  EXPECT_THAT(m->AttributeBounds(0),
              Optional(MeshAttributeBoundsNear(
                  {.minimum = {10.f, 20.f}, .maximum = {20.f, 30.f}}, 1e-2)));
  EXPECT_THAT(
      m->AttributeBounds(1),
      Optional(MeshAttributeBoundsNear(
          {.minimum = {-1.f, -1.f, -1.f, 0.f}, .maximum = {0.f, 0.f, 1.f, 0.f}},
          2e-2)));
  EXPECT_THAT(m->AttributeBounds(2),
              Optional(MeshAttributeBoundsNear(
                  {.minimum = {0.f}, .maximum = {50.f}}, 2e-1)));
}

TEST(MeshTest, CreateFromQuantizedDataErrorsWithUnpackedFormat) {
  absl::StatusOr<MeshFormat> format =
      MeshFormat::Create({{AttrType::kFloat2Unpacked, AttrId::kPosition}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  EXPECT_THAT(
      Mesh::CreateFromQuantizedData(
          *format, {{1}, {1}}, {},
          {MeshAttributeCodingParams{
              {{{.offset = 0, .scale = 1}, {.offset = 0, .scale = 1}}}}}),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("packed")));
}

TEST(MeshTest, CreateFromQuantizedDataErrorsWithAttributeOutOfBounds) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  std::vector<MeshAttributeCodingParams> coding_params = {
      {{{.offset = 0, .scale = 1}, {.offset = 0, .scale = 1}}}};

  EXPECT_THAT(Mesh::CreateFromQuantizedData(*format,
                                            {// kPosition
                                             {5000},
                                             {1}},
                                            {}, coding_params),
              StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("range")));
}

TEST(MeshTest, CreateFromQuantizedDataErrorsWithInvalidCodingParams) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  constexpr float kInf = std::numeric_limits<float>::infinity();
  constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
  const std::vector<MeshAttributeCodingParams> invalid_params_list = {
      // Wrong number of components (1 instead of 2).
      {{{.offset = 0, .scale = 1}}},
      // Zero scale.
      {{{.offset = 0, .scale = 0}, {.offset = 0, .scale = 1}}},
      // Negative scale.
      {{{.offset = 0, .scale = -1}, {.offset = 0, .scale = 1}}},
      // Non-finite scale.
      {{{.offset = 0, .scale = kInf}, {.offset = 0, .scale = 1}}},
      {{{.offset = 0, .scale = kNan}, {.offset = 0, .scale = 1}}},
      // Non-finite offset.
      {{{.offset = kInf, .scale = 1}, {.offset = 0, .scale = 1}}},
      {{{.offset = -kInf, .scale = 1}, {.offset = 0, .scale = 1}}},
      {{{.offset = kNan, .scale = 1}, {.offset = 0, .scale = 1}}},
  };
  for (const MeshAttributeCodingParams& params : invalid_params_list) {
    SCOPED_TRACE(::testing::PrintToString(params));
    EXPECT_THAT(
        Mesh::CreateFromQuantizedData(*format, {{0}, {0}}, {}, {params}),
        StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("not valid")));
  }
}

TEST(MeshTest, CreateFromQuantizedDataErrorsWithNonFiniteUnpackedBounds) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  std::vector<MeshAttributeCodingParams> coding_params = {
      {{{.offset = std::numeric_limits<float>::max(), .scale = 1e36f},
        {.offset = 0, .scale = 1}}}};
  EXPECT_THAT(
      Mesh::CreateFromQuantizedData(*format, {{4095}, {0}}, {}, coding_params),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("Non-finite")));
}

TEST(MeshTest, EqualityAndHashing) {
  absl::StatusOr<Mesh> m1 = Mesh::Create(MeshFormat(),
                                         {// Position
                                          {5, 10, 20},
                                          {50, -30, 12}},
                                         // Triangles
                                         {0, 1, 2});
  ASSERT_THAT(m1, IsOk());

  // Copy constructor should share data.
  Mesh m2 = *m1;
  EXPECT_EQ(*m1, m2);
  EXPECT_EQ(absl::HashOf(*m1), absl::HashOf(m2));

  // New instance with same content should NOT be equal because pointers differ
  // (shallow equality).
  absl::StatusOr<Mesh> m3 = Mesh::Create(MeshFormat(),
                                         {// Position
                                          {5, 10, 20},
                                          {50, -30, 12}},
                                         // Triangles
                                         {0, 1, 2});
  ASSERT_THAT(m3, IsOk());
  EXPECT_NE(*m1, *m3);

  absl::StatusOr<Mesh> m4 = Mesh::Create(MeshFormat(), {{}, {}}, {});
  ASSERT_THAT(m4, IsOk());

  EXPECT_TRUE(
      absl::VerifyTypeImplementsAbslHashCorrectly({*m1, m2, *m3, *m4, Mesh()}));
}

TEST(MeshTest, SetCachedRenderingData) {
  Mesh mesh;
  EXPECT_FALSE(mesh.HasCachedRenderingData<int>());
  mesh.SetCachedRenderingData(1);
  EXPECT_TRUE(mesh.HasCachedRenderingData<int>());
  EXPECT_FALSE(mesh.HasCachedRenderingData<float>());
  EXPECT_EQ(mesh.GetCachedRenderingData<int>(), 1);
  mesh.SetCachedRenderingData(0.5f);
  EXPECT_FALSE(mesh.HasCachedRenderingData<int>());
  EXPECT_TRUE(mesh.HasCachedRenderingData<float>());
}

}  // namespace
}  // namespace ink

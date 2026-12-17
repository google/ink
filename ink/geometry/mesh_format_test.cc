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

#include "ink/geometry/mesh_format.h"

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/hash/hash_testing.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/types/span.h"
#include "ink/geometry/fuzz_domains.h"

namespace ink {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::StatusIs;
using ::testing::ElementsAre;
using ::testing::FieldsAre;
using ::testing::HasSubstr;

using AttrType = ::ink::MeshFormat::AttributeType;
using AttrId = ::ink::MeshFormat::AttributeId;

TEST(MeshFormatTest, StringifyAttributeType) {
  EXPECT_EQ(absl::StrCat(AttrType::kFloat1Unpacked), "kFloat1Unpacked");
  EXPECT_EQ(absl::StrCat(AttrType::kFloat2Unpacked), "kFloat2Unpacked");
  EXPECT_EQ(absl::StrCat(AttrType::kFloat2PackedInOneFloat),
            "kFloat2PackedInOneFloat");
  EXPECT_EQ(absl::StrCat(AttrType::kFloat3Unpacked), "kFloat3Unpacked");
  EXPECT_EQ(absl::StrCat(AttrType::kFloat3PackedInOneFloat),
            "kFloat3PackedInOneFloat");
  EXPECT_EQ(absl::StrCat(AttrType::kFloat3PackedInTwoFloats),
            "kFloat3PackedInTwoFloats");
  EXPECT_EQ(absl::StrCat(AttrType::kFloat4Unpacked), "kFloat4Unpacked");
  EXPECT_EQ(absl::StrCat(AttrType::kFloat4PackedInOneFloat),
            "kFloat4PackedInOneFloat");
  EXPECT_EQ(absl::StrCat(AttrType::kFloat4PackedInTwoFloats),
            "kFloat4PackedInTwoFloats");
  EXPECT_EQ(absl::StrCat(AttrType::kFloat4PackedInThreeFloats),
            "kFloat4PackedInThreeFloats");
  EXPECT_EQ(absl::StrCat(static_cast<AttrType>(123)), "Invalid(123)");
}

TEST(MeshFormatTest, StringifyAttributeId) {
  EXPECT_EQ(absl::StrCat(AttrId::kPosition), "kPosition");
  EXPECT_EQ(absl::StrCat(AttrId::kColorShiftHcl), "kColorShiftHcl");
  EXPECT_EQ(absl::StrCat(AttrId::kOpacityShift), "kOpacityShift");
  EXPECT_EQ(absl::StrCat(AttrId::kTexture), "kTexture");
  EXPECT_EQ(absl::StrCat(AttrId::kSideDerivative), "kSideDerivative");
  EXPECT_EQ(absl::StrCat(AttrId::kSideLabel), "kSideLabel");
  EXPECT_EQ(absl::StrCat(AttrId::kForwardDerivative), "kForwardDerivative");
  EXPECT_EQ(absl::StrCat(AttrId::kForwardLabel), "kForwardLabel");
  EXPECT_EQ(absl::StrCat(AttrId::kSurfaceUv), "kSurfaceUv");
  EXPECT_EQ(absl::StrCat(AttrId::kPaintAnimationOffset),
            "kPaintAnimationOffset");
  EXPECT_EQ(absl::StrCat(AttrId::kCustom0), "kCustom0");
  EXPECT_EQ(absl::StrCat(AttrId::kCustom1), "kCustom1");
  EXPECT_EQ(absl::StrCat(AttrId::kCustom2), "kCustom2");
  EXPECT_EQ(absl::StrCat(AttrId::kCustom3), "kCustom3");
  EXPECT_EQ(absl::StrCat(AttrId::kCustom4), "kCustom4");
  EXPECT_EQ(absl::StrCat(AttrId::kCustom5), "kCustom5");
  EXPECT_EQ(absl::StrCat(AttrId::kCustom6), "kCustom6");
  EXPECT_EQ(absl::StrCat(AttrId::kCustom7), "kCustom7");
  EXPECT_EQ(absl::StrCat(AttrId::kCustom8), "kCustom8");
  EXPECT_EQ(absl::StrCat(AttrId::kCustom9), "kCustom9");
  EXPECT_EQ(absl::StrCat(static_cast<AttrId>(255)), "Invalid(255)");
}

TEST(MeshFormatTest, StringifyIndexFormat) {
  EXPECT_EQ(absl::StrCat(MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
            "k16BitUnpacked16BitPacked");
  EXPECT_EQ(absl::StrCat(MeshFormat::IndexFormat::k32BitUnpacked16BitPacked),
            "k32BitUnpacked16BitPacked");
  EXPECT_EQ(absl::StrCat(static_cast<MeshFormat::IndexFormat>(91)),
            "Invalid(91)");
}

TEST(MeshFormatTest, StringifyMeshFormat) {
  EXPECT_EQ(
      absl::StrCat(MeshFormat()),
      "MeshFormat({{kFloat2Unpacked, kPosition}}, position_attribute_index=0, "
      "index_format=k32BitUnpacked16BitPacked)");
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
       {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  EXPECT_EQ(
      absl::StrCat(*format),
      "MeshFormat({{kFloat4PackedInOneFloat, kColorShiftHcl}, "
      "{kFloat2PackedInOneFloat, kPosition}, "
      "{kFloat3PackedInTwoFloats, kCustom0}}, "
      "position_attribute_index=1, index_format=k16BitUnpacked16BitPacked)");
}

TEST(MeshFormatTest, DefaultCtor) {
  MeshFormat format;
  EXPECT_THAT(format.Attributes(),
              ElementsAre(FieldsAre(AttrType::kFloat2Unpacked,
                                    AttrId::kPosition, 0, 0, 8, 8)));
  EXPECT_EQ(format.PositionAttributeIndex(), 0);
  EXPECT_EQ(format.UnpackedVertexStride(), 8);
  EXPECT_EQ(format.PackedVertexStride(), 8);
  EXPECT_EQ(format.GetIndexFormat(),
            MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  EXPECT_EQ(format.UnpackedIndexStride(), 4);
}

TEST(MeshFormatTest, ConstructWithOneAttribute) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  EXPECT_THAT(format->Attributes(),
              ElementsAre(FieldsAre(AttrType::kFloat2PackedInOneFloat,
                                    AttrId::kPosition, 0, 0, 8, 4)));
  EXPECT_EQ(format->PositionAttributeIndex(), 0);
  EXPECT_EQ(format->UnpackedVertexStride(), 8);
  EXPECT_EQ(format->PackedVertexStride(), 4);
  EXPECT_EQ(format->GetIndexFormat(),
            MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  EXPECT_EQ(format->UnpackedIndexStride(), 2);
}

TEST(MeshFormatTest, ConstructWithMultipleAttributes) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
       {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0}},
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());

  EXPECT_THAT(format->Attributes(),
              ElementsAre(FieldsAre(AttrType::kFloat4PackedInOneFloat,
                                    AttrId::kColorShiftHcl, 0, 0, 16, 4),
                          FieldsAre(AttrType::kFloat2PackedInOneFloat,
                                    AttrId::kPosition, 16, 4, 8, 4),
                          FieldsAre(AttrType::kFloat3PackedInTwoFloats,
                                    AttrId::kCustom0, 24, 8, 12, 8)));
  EXPECT_EQ(format->PositionAttributeIndex(), 1);
  EXPECT_EQ(format->UnpackedVertexStride(), 36);
  EXPECT_EQ(format->PackedVertexStride(), 16);
  EXPECT_EQ(format->GetIndexFormat(),
            MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  EXPECT_EQ(format->UnpackedIndexStride(), 4);
}

TEST(MeshFormatTest, ConstructionErrorEmptyAttributes) {
  EXPECT_THAT(MeshFormat::Create(
                  {}, MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
              StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("Empty")));
}

TEST(MeshFormatTest, ConstructionErrorTooManyAttributes) {
  std::vector<std::pair<AttrType, AttrId>> attrs(
      MeshFormat::MaxAttributes() + 1,
      std::make_pair(AttrType::kFloat2Unpacked, AttrId::kPosition));
  EXPECT_THAT(
      MeshFormat::Create(absl::MakeSpan(attrs),
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("Maximum")));
}

TEST(MeshFormatTest, ConstructionErrorNoPosition) {
  EXPECT_THAT(
      MeshFormat::Create({{AttrType::kFloat3Unpacked, AttrId::kColorShiftHcl}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("Missing a kPosition")));
}

TEST(MeshFormatTest, ConstructionErrorMultiplePositions) {
  EXPECT_THAT(
      MeshFormat::Create({{AttrType::kFloat2Unpacked, AttrId::kPosition},
                          {AttrType::kFloat2Unpacked, AttrId::kPosition}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("more than one kPosition")));
}

TEST(MeshFormatTest, ConstructionErrorMultipleSideLabels) {
  EXPECT_THAT(
      MeshFormat::Create({{AttrType::kFloat1Unpacked, AttrId::kSideLabel},
                          {AttrType::kFloat2Unpacked, AttrId::kPosition},
                          {AttrType::kFloat1Unpacked, AttrId::kSideLabel}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("more than one kSideLabel")));
}

TEST(MeshFormatTest, ConstructionErrorPositionDoesNotHaveTwoComponents) {
  EXPECT_THAT(
      MeshFormat::Create({{AttrType::kFloat1Unpacked, AttrId::kPosition}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("components")));
}

TEST(MeshFormatTest, ConstructionErrorColorShiftHclComponents) {
  EXPECT_THAT(
      MeshFormat::Create({{AttrType::kFloat2Unpacked, AttrId::kPosition},
                          {AttrType::kFloat2Unpacked, AttrId::kColorShiftHcl}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("components")));
}

TEST(MeshFormatTest, ConstructionErrorBadAttributeType) {
  EXPECT_THAT(
      MeshFormat::Create({{static_cast<AttrType>(200), AttrId::kPosition}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("unrecognized AttributeType")));
}

TEST(MeshFormatTest, ConstructionErrorBadAttributeId) {
  EXPECT_THAT(MeshFormat::Create(
                  {{AttrType::kFloat2Unpacked, static_cast<AttrId>(100)}},
                  MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("unrecognized AttributeId")));
}

TEST(MeshFormatTest, WithoutAttributesEmpty) {
  absl::StatusOr<MeshFormat> original = MeshFormat::Create(
      {{AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
       {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(original, IsOk());
  EXPECT_EQ(original->WithoutAttributes({}), original);
}

TEST(MeshFormatTest, WithoutAttributesRemoveOne) {
  absl::StatusOr<MeshFormat> original = MeshFormat::Create(
      {{AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
       {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(original, IsOk());
  absl::StatusOr<MeshFormat> expected = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(expected, IsOk());
  absl::StatusOr<MeshFormat> actual =
      original->WithoutAttributes({AttrId::kColorShiftHcl});
  EXPECT_EQ(actual, expected);
}

TEST(MeshFormatTest, WithoutAttributesRemoveMultipleAndDuplicates) {
  absl::StatusOr<MeshFormat> original = MeshFormat::Create(
      {{AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
       {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom2},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom1}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(original, IsOk());
  absl::StatusOr<MeshFormat> expected = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom1}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(expected, IsOk());
  absl::StatusOr<MeshFormat> actual =
      original->WithoutAttributes({AttrId::kCustom0, AttrId::kCustom2,
                                   AttrId::kColorShiftHcl, AttrId::kCustom0});
  EXPECT_EQ(actual, expected);
}

TEST(MeshFormatTest, WithoutAttributesRemoveMultiple) {
  absl::StatusOr<MeshFormat> original = MeshFormat::Create(
      {{AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
       {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom1}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(original, IsOk());
  absl::StatusOr<MeshFormat> expected = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom1}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(expected, IsOk());
  absl::StatusOr<MeshFormat> actual =
      original->WithoutAttributes({AttrId::kCustom0, AttrId::kColorShiftHcl});
  EXPECT_EQ(actual, expected);
}

TEST(MeshFormatTest, WithoutAttributesPosition) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  // You can't ever remove the position attribute.
  EXPECT_THAT(
      format->WithoutAttributes({AttrId::kPosition}),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("cannot remove")));
}

TEST(MeshFormatTest, WithoutAttributesMissing) {
  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  // You can't remove an attribute that isn't in the original format.
  EXPECT_THAT(
      format->WithoutAttributes({AttrId::kOpacityShift}),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("cannot remove")));
}

TEST(MeshFormatTest, TotalComponentCount) {
  EXPECT_EQ(MeshFormat().TotalComponentCount(), 2);

  absl::StatusOr<MeshFormat> format = MeshFormat::Create(
      {{AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
       {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
       {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0}},
      MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(format, IsOk());
  EXPECT_EQ(format->TotalComponentCount(), 4 + 2 + 3);
}

TEST(MeshFormatTest, ComponentCount) {
  EXPECT_EQ(MeshFormat::ComponentCount(AttrType::kFloat1Unpacked), 1);
  EXPECT_EQ(MeshFormat::ComponentCount(AttrType::kFloat2Unpacked), 2);
  EXPECT_EQ(MeshFormat::ComponentCount(AttrType::kFloat2PackedInOneFloat), 2);
  EXPECT_EQ(MeshFormat::ComponentCount(AttrType::kFloat3Unpacked), 3);
  EXPECT_EQ(MeshFormat::ComponentCount(AttrType::kFloat3PackedInOneFloat), 3);
  EXPECT_EQ(MeshFormat::ComponentCount(AttrType::kFloat3PackedInTwoFloats), 3);
  EXPECT_EQ(MeshFormat::ComponentCount(AttrType::kFloat4Unpacked), 4);
  EXPECT_EQ(MeshFormat::ComponentCount(AttrType::kFloat4PackedInOneFloat), 4);
  EXPECT_EQ(MeshFormat::ComponentCount(AttrType::kFloat4PackedInTwoFloats), 4);
  EXPECT_EQ(MeshFormat::ComponentCount(AttrType::kFloat4PackedInThreeFloats),
            4);
}

TEST(MeshFormatTest, PackedBitsPerComponent) {
  EXPECT_EQ(MeshFormat::PackedBitsPerComponent(AttrType::kFloat1Unpacked),
            std::nullopt);
  EXPECT_EQ(MeshFormat::PackedBitsPerComponent(AttrType::kFloat2Unpacked),
            std::nullopt);
  EXPECT_THAT(
      MeshFormat::PackedBitsPerComponent(AttrType::kFloat2PackedInOneFloat)
          .value()
          .Values(),
      ElementsAre(12, 12));
  EXPECT_EQ(MeshFormat::PackedBitsPerComponent(AttrType::kFloat3Unpacked),
            std::nullopt);
  EXPECT_THAT(
      MeshFormat::PackedBitsPerComponent(AttrType::kFloat3PackedInOneFloat)
          .value()
          .Values(),
      ElementsAre(8, 8, 8));
  EXPECT_THAT(
      MeshFormat::PackedBitsPerComponent(AttrType::kFloat3PackedInTwoFloats)
          .value()
          .Values(),
      ElementsAre(16, 16, 16));
  EXPECT_EQ(MeshFormat::PackedBitsPerComponent(AttrType::kFloat4Unpacked),
            std::nullopt);
  EXPECT_THAT(
      MeshFormat::PackedBitsPerComponent(AttrType::kFloat4PackedInOneFloat)
          .value()
          .Values(),
      ElementsAre(6, 6, 6, 6));
  EXPECT_THAT(
      MeshFormat::PackedBitsPerComponent(AttrType::kFloat4PackedInTwoFloats)
          .value()
          .Values(),
      ElementsAre(12, 12, 12, 12));
  EXPECT_THAT(
      MeshFormat::PackedBitsPerComponent(AttrType::kFloat4PackedInThreeFloats)
          .value()
          .Values(),
      ElementsAre(18, 18, 18, 18));
}

TEST(MeshFormatTest, IsUnpackedType) {
  EXPECT_TRUE(MeshFormat::IsUnpackedType(AttrType::kFloat1Unpacked));
  EXPECT_TRUE(MeshFormat::IsUnpackedType(AttrType::kFloat2Unpacked));
  EXPECT_FALSE(MeshFormat::IsUnpackedType(AttrType::kFloat2PackedInOneFloat));
  EXPECT_TRUE(MeshFormat::IsUnpackedType(AttrType::kFloat3Unpacked));
  EXPECT_FALSE(MeshFormat::IsUnpackedType(AttrType::kFloat3PackedInOneFloat));
  EXPECT_FALSE(MeshFormat::IsUnpackedType(AttrType::kFloat3PackedInTwoFloats));
  EXPECT_TRUE(MeshFormat::IsUnpackedType(AttrType::kFloat4Unpacked));
  EXPECT_FALSE(MeshFormat::IsUnpackedType(AttrType::kFloat4PackedInOneFloat));
  EXPECT_FALSE(MeshFormat::IsUnpackedType(AttrType::kFloat4PackedInTwoFloats));
  EXPECT_FALSE(
      MeshFormat::IsUnpackedType(AttrType::kFloat4PackedInThreeFloats));
}

TEST(MeshFormatTest, UnpackedAttributeSize) {
  EXPECT_EQ(MeshFormat::UnpackedAttributeSize(AttrType::kFloat1Unpacked), 4);
  EXPECT_EQ(MeshFormat::UnpackedAttributeSize(AttrType::kFloat2Unpacked), 8);
  EXPECT_EQ(
      MeshFormat::UnpackedAttributeSize(AttrType::kFloat2PackedInOneFloat), 8);
  EXPECT_EQ(MeshFormat::UnpackedAttributeSize(AttrType::kFloat3Unpacked), 12);
  EXPECT_EQ(
      MeshFormat::UnpackedAttributeSize(AttrType::kFloat3PackedInOneFloat), 12);
  EXPECT_EQ(
      MeshFormat::UnpackedAttributeSize(AttrType::kFloat3PackedInTwoFloats),
      12);
  EXPECT_EQ(MeshFormat::UnpackedAttributeSize(AttrType::kFloat4Unpacked), 16);
  EXPECT_EQ(
      MeshFormat::UnpackedAttributeSize(AttrType::kFloat4PackedInOneFloat), 16);
  EXPECT_EQ(
      MeshFormat::UnpackedAttributeSize(AttrType::kFloat4PackedInTwoFloats),
      16);
  EXPECT_EQ(
      MeshFormat::UnpackedAttributeSize(AttrType::kFloat4PackedInThreeFloats),
      16);
}

TEST(MeshFormatTest, PackedAttributeSize) {
  EXPECT_EQ(MeshFormat::PackedAttributeSize(AttrType::kFloat1Unpacked), 4);
  EXPECT_EQ(MeshFormat::PackedAttributeSize(AttrType::kFloat2Unpacked), 8);
  EXPECT_EQ(MeshFormat::PackedAttributeSize(AttrType::kFloat2PackedInOneFloat),
            4);
  EXPECT_EQ(MeshFormat::PackedAttributeSize(AttrType::kFloat3Unpacked), 12);
  EXPECT_EQ(MeshFormat::PackedAttributeSize(AttrType::kFloat3PackedInOneFloat),
            4);
  EXPECT_EQ(MeshFormat::PackedAttributeSize(AttrType::kFloat3PackedInTwoFloats),
            8);
  EXPECT_EQ(MeshFormat::PackedAttributeSize(AttrType::kFloat4Unpacked), 16);
  EXPECT_EQ(MeshFormat::PackedAttributeSize(AttrType::kFloat4PackedInOneFloat),
            4);
  EXPECT_EQ(MeshFormat::PackedAttributeSize(AttrType::kFloat4PackedInTwoFloats),
            8);
  EXPECT_EQ(
      MeshFormat::PackedAttributeSize(AttrType::kFloat4PackedInThreeFloats),
      12);
}

void ArbitraryMeshFormatInvariants(MeshFormat format) {
  EXPECT_GE(format.TotalComponentCount(), 2u);
  EXPECT_LE(format.PackedVertexStride(), format.UnpackedVertexStride());

  absl::Span<const MeshFormat::Attribute> attrs = format.Attributes();
  ASSERT_LT(format.PositionAttributeIndex(), attrs.size());
  EXPECT_EQ(attrs[format.PositionAttributeIndex()].id, AttrId::kPosition);
  EXPECT_EQ(
      MeshFormat::ComponentCount(attrs[format.PositionAttributeIndex()].type),
      2u);

  uint16_t expected_unpacked_offset = 0;
  uint16_t expected_packed_offset = 0;
  uint8_t expected_components = 0;
  std::vector<AttrId> removable_ids;
  for (const MeshFormat::Attribute& attr : attrs) {
    EXPECT_EQ(attr.unpacked_offset, expected_unpacked_offset);
    EXPECT_EQ(attr.packed_offset, expected_packed_offset);
    EXPECT_EQ(attr.unpacked_width,
              MeshFormat::UnpackedAttributeSize(attr.type));
    EXPECT_EQ(attr.packed_width, MeshFormat::PackedAttributeSize(attr.type));
    EXPECT_LE(attr.packed_width, attr.unpacked_width);
    expected_unpacked_offset += attr.unpacked_width;
    expected_packed_offset += attr.packed_width;
    expected_components += MeshFormat::ComponentCount(attr.type);
    if (attr.id != AttrId::kPosition) {
      removable_ids.push_back(attr.id);
    }
  }
  EXPECT_EQ(format.UnpackedVertexStride(), expected_unpacked_offset);
  EXPECT_EQ(format.PackedVertexStride(), expected_packed_offset);
  EXPECT_EQ(format.TotalComponentCount(), expected_components);

  EXPECT_EQ(format, format);
  EXPECT_TRUE(MeshFormat::IsPackedEquivalent(format, format));
  EXPECT_TRUE(MeshFormat::IsUnpackedEquivalent(format, format));

  EXPECT_THAT(format.WithoutAttributes({AttrId::kPosition}),
              StatusIs(absl::StatusCode::kInvalidArgument));

  absl::StatusOr<MeshFormat> stripped = format.WithoutAttributes(removable_ids);
  ASSERT_THAT(stripped, IsOk());
  ASSERT_EQ(stripped->Attributes().size(), 1u);
  EXPECT_EQ(stripped->PositionAttributeIndex(), 0u);
  EXPECT_EQ(stripped->Attributes()[0].id, AttrId::kPosition);
  EXPECT_EQ(stripped->Attributes()[0].type,
            attrs[format.PositionAttributeIndex()].type);
  EXPECT_EQ(stripped->GetIndexFormat(), format.GetIndexFormat());

  if (!removable_ids.empty()) {
    absl::StatusOr<MeshFormat> minus_one =
        format.WithoutAttributes({removable_ids.front()});
    ASSERT_THAT(minus_one, IsOk());
    ASSERT_EQ(minus_one->Attributes().size(), attrs.size() - 1);
    ASSERT_LT(minus_one->PositionAttributeIndex(),
              minus_one->Attributes().size());
    EXPECT_EQ(minus_one->Attributes()[minus_one->PositionAttributeIndex()].id,
              AttrId::kPosition);
  }
}
FUZZ_TEST(MeshFormatTest, ArbitraryMeshFormatInvariants)
    .WithDomains(ArbitraryMeshFormat());

TEST(MeshFormatTest, UnpackedIndexSize) {
  EXPECT_EQ(MeshFormat::UnpackedIndexSize(
                MeshFormat::IndexFormat::k16BitUnpacked16BitPacked),
            2);
  EXPECT_EQ(MeshFormat::UnpackedIndexSize(
                MeshFormat::IndexFormat::k32BitUnpacked16BitPacked),
            4);
}

TEST(MeshFormatTest, MaxAttributes) {
  EXPECT_EQ(MeshFormat::MaxAttributes(), 16);
}

TEST(MeshFormatDeathTest, BadEnumValues) {
  EXPECT_DEATH_IF_SUPPORTED(
      MeshFormat::ComponentCount(static_cast<AttrType>(90)), "Unrecognized");
  EXPECT_DEATH_IF_SUPPORTED(
      MeshFormat::PackedBitsPerComponent(static_cast<AttrType>(150)),
      "Unrecognized");
  EXPECT_DEATH_IF_SUPPORTED(
      MeshFormat::UnpackedAttributeSize(static_cast<AttrType>(50)),
      "Unrecognized");
  EXPECT_DEATH_IF_SUPPORTED(
      MeshFormat::PackedAttributeSize(static_cast<AttrType>(73)),
      "Unrecognized");
  EXPECT_DEATH_IF_SUPPORTED(
      MeshFormat::UnpackedIndexSize(static_cast<MeshFormat::IndexFormat>(12)),
      "Unrecognized");
}

TEST(MeshFormatTest, IsPackedEquivalent) {
  absl::StatusOr<MeshFormat> original = MeshFormat::Create(
      {
          {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
          {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
          {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(original, IsOk());

  absl::StatusOr<MeshFormat> exact = MeshFormat::Create(
      {
          {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
          {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
          {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(exact, IsOk());

  EXPECT_TRUE(MeshFormat::IsPackedEquivalent(*original, *exact));

  absl::StatusOr<MeshFormat> position_type_changed = MeshFormat::Create(
      {
          {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
          {AttrType::kFloat2Unpacked, AttrId::kPosition},
          {AttrType::kFloat3Unpacked, AttrId::kCustom0},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(position_type_changed, IsOk());

  EXPECT_FALSE(
      MeshFormat::IsPackedEquivalent(*original, *position_type_changed));

  absl::StatusOr<MeshFormat> position_index_changed = MeshFormat::Create(
      {
          {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
          {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0},
          {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(position_index_changed, IsOk());

  EXPECT_FALSE(
      MeshFormat::IsPackedEquivalent(*original, *position_index_changed));

  absl::StatusOr<MeshFormat> extra_attribute = MeshFormat::Create(
      {
          {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
          {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
          {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0},
          {AttrType::kFloat4PackedInThreeFloats, AttrId::kCustom1},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(extra_attribute, IsOk());

  EXPECT_FALSE(MeshFormat::IsPackedEquivalent(*original, *extra_attribute));

  absl::StatusOr<MeshFormat> missing_attribute = MeshFormat::Create(
      {
          {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
          {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(missing_attribute, IsOk());

  EXPECT_FALSE(MeshFormat::IsPackedEquivalent(*original, *missing_attribute));
}

TEST(MeshFormatTest, IsUnpackedEquivalent) {
  absl::StatusOr<MeshFormat> original = MeshFormat::Create(
      {
          {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
          {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
          {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(original, IsOk());

  absl::StatusOr<MeshFormat> exact = MeshFormat::Create(
      {
          {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
          {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
          {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(exact, IsOk());
  EXPECT_TRUE(MeshFormat::IsUnpackedEquivalent(*original, *exact));

  absl::StatusOr<MeshFormat> packing_scheme_change = MeshFormat::Create(
      {
          {AttrType::kFloat4PackedInTwoFloats, AttrId::kColorShiftHcl},
          {AttrType::kFloat2Unpacked, AttrId::kPosition},
          {AttrType::kFloat3Unpacked, AttrId::kCustom0},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(packing_scheme_change, IsOk());
  EXPECT_TRUE(
      MeshFormat::IsUnpackedEquivalent(*original, *packing_scheme_change));

  absl::StatusOr<MeshFormat> position_index_changed = MeshFormat::Create(
      {
          {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
          {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0},
          {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(position_index_changed, IsOk());
  EXPECT_FALSE(
      MeshFormat::IsUnpackedEquivalent(*original, *position_index_changed));

  absl::StatusOr<MeshFormat> extra_attribute = MeshFormat::Create(
      {
          {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
          {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
          {AttrType::kFloat3PackedInTwoFloats, AttrId::kCustom0},
          {AttrType::kFloat4PackedInThreeFloats, AttrId::kCustom1},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(extra_attribute, IsOk());
  EXPECT_FALSE(MeshFormat::IsUnpackedEquivalent(*original, *extra_attribute));

  absl::StatusOr<MeshFormat> missing_attribute = MeshFormat::Create(
      {
          {AttrType::kFloat4PackedInOneFloat, AttrId::kColorShiftHcl},
          {AttrType::kFloat2PackedInOneFloat, AttrId::kPosition},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(missing_attribute, IsOk());
  EXPECT_FALSE(MeshFormat::IsUnpackedEquivalent(*original, *missing_attribute));
}

TEST(MeshFormatTest, Equality) {
  absl::StatusOr<MeshFormat> original =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kSideDerivative}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(original, IsOk());

  EXPECT_TRUE(original == original);
  EXPECT_FALSE(original != original);

  absl::StatusOr<MeshFormat> with_different_index_format =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kSideDerivative}},
                         MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(with_different_index_format, IsOk());

  EXPECT_FALSE(original == with_different_index_format);
  EXPECT_TRUE(original != with_different_index_format);

  absl::StatusOr<MeshFormat> with_different_attribute_count =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kSideDerivative},
                          {MeshFormat::AttributeType::kFloat1Unpacked,
                           MeshFormat::AttributeId::kSideLabel}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(with_different_attribute_count, IsOk());

  EXPECT_FALSE(original == with_different_attribute_count);
  EXPECT_TRUE(original != with_different_attribute_count);

  absl::StatusOr<MeshFormat> with_different_attribute_type =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kSideDerivative}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(with_different_attribute_type, IsOk());

  EXPECT_FALSE(original == with_different_attribute_type);
  EXPECT_TRUE(original != with_different_attribute_type);

  absl::StatusOr<MeshFormat> with_different_attribute_id =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kForwardDerivative}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(with_different_attribute_id, IsOk());

  EXPECT_FALSE(original == with_different_attribute_id);
  EXPECT_TRUE(original != with_different_attribute_id);
}

TEST(MeshFormatTest, Hash) {
  absl::StatusOr<MeshFormat> with_always_16_bit_indices =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(with_always_16_bit_indices, IsOk());

  absl::StatusOr<MeshFormat> with_always_unpacked_position =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2Unpacked,
                           MeshFormat::AttributeId::kPosition}},
                         MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(with_always_unpacked_position, IsOk());

  absl::StatusOr<MeshFormat> with_non_position_attributes = MeshFormat::Create(
      {
          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
           MeshFormat::AttributeId::kPosition},
          {MeshFormat::AttributeType::kFloat3Unpacked,
           MeshFormat::AttributeId::kColorShiftHcl},
          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
           MeshFormat::AttributeId::kSideDerivative},
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(with_non_position_attributes, IsOk());

  absl::StatusOr<MeshFormat> with_non_position_attributes_reordered =
      MeshFormat::Create(
          {
              {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
               MeshFormat::AttributeId::kPosition},
              {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
               MeshFormat::AttributeId::kSideDerivative},
              {MeshFormat::AttributeType::kFloat3Unpacked,
               MeshFormat::AttributeId::kColorShiftHcl},
          },
          MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ASSERT_THAT(with_non_position_attributes_reordered, IsOk());

  EXPECT_TRUE(absl::VerifyTypeImplementsAbslHashCorrectly({
      MeshFormat(),
      *with_always_16_bit_indices,
      *with_always_unpacked_position,
      *with_non_position_attributes,
      *with_non_position_attributes_reordered,
  }));
}

}  // namespace
}  // namespace ink

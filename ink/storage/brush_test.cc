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

#include "ink/storage/brush.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_coat.h"
#include "ink/brush/brush_family.h"
#include "ink/brush/brush_paint.h"
#include "ink/brush/brush_tip.h"
#include "ink/brush/color_function.h"
#include "ink/brush/fuzz_domains.h"
#include "ink/brush/type_matchers.h"
#include "ink/brush/version.h"
#include "ink/color/color.h"
#include "ink/storage/color.h"
#include "ink/storage/proto/brush.pb.h"
#include "ink/storage/proto/brush_family.pb.h"
#include "ink/storage/proto/color.pb.h"
#include "ink/storage/proto_matchers.h"
#include "ink/types/duration.h"
#include "google/protobuf/text_format.h"

namespace ink {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::absl_testing::StatusIs;
using ::google::protobuf::Map;
using ::google::protobuf::TextFormat;
using ::testing::HasSubstr;
using ::testing::Pair;
using ::testing::Property;
using ::testing::SizeIs;
using ::testing::UnorderedElementsAre;

constexpr absl::string_view kTestTextureId1 = "test-texture-one";
constexpr absl::string_view kTestTextureId2 = "test-texture-two";
constexpr absl::string_view kTestTextureId1Decoded = "test-texture-one-decoded";
constexpr absl::string_view kTestTextureId2Decoded = "test-texture-two-decoded";

// Actual strings will be encoded PNGs, but for testing purposes we use
// any string that can be confirmed unchanged before and after decoding.
std::string TestPngBytes1x1() { return "{0x12, 0x34, 0x56, 0x78}"; }
std::string TestPngBytes2x2() {
  return "{0x12, 0x34, 0x56, 0x78, 0x12, 0x34, 0x56, 0x78, "
         "0x12, 0x34, 0x56, 0x78, 0x12, 0x34, 0x56, 0x78}";
}

TEST(BrushTest, DecodeBrushProto) {
  proto::Brush brush_proto;
  std::string test_bitmap_1 = TestPngBytes1x1();
  std::string test_bitmap_2 = TestPngBytes2x2();
  brush_proto.set_size_stroke_space(10);
  brush_proto.set_epsilon_stroke_space(1.1);
  brush_proto.mutable_color()->set_r(0);
  brush_proto.mutable_color()->set_g(1);
  brush_proto.mutable_color()->set_b(0);
  brush_proto.mutable_color()->set_a(1);
  brush_proto.mutable_color()->set_color_space(
      proto::ColorSpace::COLOR_SPACE_SRGB);
  proto::BrushFamily* family_proto = brush_proto.mutable_brush_family();
  family_proto->mutable_input_model()->mutable_passthrough_model();
  family_proto->mutable_texture_id_to_bitmap()->insert(
      {std::string(kTestTextureId1), test_bitmap_1});
  family_proto->mutable_texture_id_to_bitmap()->insert(
      {std::string(kTestTextureId2), test_bitmap_2});
  proto::BrushCoat* coat_proto = family_proto->add_coats();
  coat_proto->mutable_tip()->set_corner_rounding(0.5f);
  proto::BrushPaint* paint_proto = coat_proto->add_paint_preferences();
  proto::BrushPaint::TextureLayer* texture_layer_proto_1 =
      paint_proto->add_texture_layers();
  texture_layer_proto_1->set_client_texture_id(std::string(kTestTextureId1));
  texture_layer_proto_1->set_mapping(
      proto::BrushPaint::TextureLayer::MAPPING_STAMPING);
  texture_layer_proto_1->set_origin(
      proto::BrushPaint::TextureLayer::ORIGIN_FIRST_STROKE_INPUT);
  texture_layer_proto_1->set_size_unit(
      proto::BrushPaint::TextureLayer::SIZE_UNIT_BRUSH_SIZE);
  texture_layer_proto_1->set_size_x(10);
  texture_layer_proto_1->set_size_y(15);
  texture_layer_proto_1->set_blend_mode(
      proto::BrushPaint::TextureLayer::BLEND_MODE_DST_OUT);
  proto::BrushPaint::TextureLayer* texture_layer_proto_2 =
      paint_proto->add_texture_layers();
  texture_layer_proto_2->set_client_texture_id(std::string(kTestTextureId2));
  texture_layer_proto_2->set_mapping(
      proto::BrushPaint::TextureLayer::MAPPING_STAMPING);
  texture_layer_proto_2->set_origin(
      proto::BrushPaint::TextureLayer::ORIGIN_FIRST_STROKE_INPUT);
  texture_layer_proto_2->set_size_unit(
      proto::BrushPaint::TextureLayer::SIZE_UNIT_BRUSH_SIZE);
  texture_layer_proto_2->set_size_x(4);
  texture_layer_proto_2->set_size_y(10);
  texture_layer_proto_2->set_blend_mode(
      proto::BrushPaint::TextureLayer::BLEND_MODE_DST_OUT);
  proto::BrushPaint::TextureLayer* texture_layer_proto_3 =
      paint_proto->add_texture_layers();
  texture_layer_proto_3->set_client_texture_id(std::string(kTestTextureId1));
  texture_layer_proto_3->set_mapping(
      proto::BrushPaint::TextureLayer::MAPPING_STAMPING);
  texture_layer_proto_3->set_origin(
      proto::BrushPaint::TextureLayer::ORIGIN_FIRST_STROKE_INPUT);
  texture_layer_proto_3->set_size_unit(
      proto::BrushPaint::TextureLayer::SIZE_UNIT_BRUSH_SIZE);
  texture_layer_proto_3->set_size_x(1);
  texture_layer_proto_3->set_size_y(2);
  texture_layer_proto_3->set_blend_mode(
      proto::BrushPaint::TextureLayer::BLEND_MODE_DST_OUT);

  // Expected brush family.
  absl::StatusOr<BrushFamily> expected_family = BrushFamily::Create(
      BrushTip{.corner_rounding = 0.5f},
      {.texture_layers = {
           BrushPaint::StampingTexture{
               .client_texture_id = std::string(kTestTextureId1Decoded),
               .blend_mode = BrushPaint::BlendMode::kDstOut},
           BrushPaint::StampingTexture{
               .client_texture_id = std::string(kTestTextureId2Decoded),
               .blend_mode = BrushPaint::BlendMode::kDstOut},
           BrushPaint::StampingTexture{
               .client_texture_id = std::string(kTestTextureId1Decoded),
               .blend_mode = BrushPaint::BlendMode::kDstOut}}},
      BrushFamily::PassthroughModel{});
  ASSERT_THAT(expected_family, IsOk());

  absl::StatusOr<Brush> expected_brush =
      Brush::Create(*expected_family, Color::Green(), 10, 1.1);
  ASSERT_THAT(expected_brush, IsOk());

  std::map<std::string, std::string> decoded_bitmaps = {};
  ClientTextureIdProviderAndBitmapReceiver callback =
      [&decoded_bitmaps](absl::string_view id,
                         absl::string_view bitmap) -> std::string {
    std::string new_id = "";
    if (id == kTestTextureId1) {
      new_id = kTestTextureId1Decoded;
    } else if (id == kTestTextureId2) {
      new_id = kTestTextureId2Decoded;
    }
    if (!bitmap.empty()) {
      if (decoded_bitmaps.find(new_id) == decoded_bitmaps.end()) {
        decoded_bitmaps.insert({new_id, std::string(bitmap)});
      }
    }
    return new_id;
  };
  ASSERT_THAT(DecodeBrush(brush_proto, callback),
              IsOkAndHolds(BrushEq(*expected_brush)));
  ASSERT_THAT(decoded_bitmaps, SizeIs(2));

  EXPECT_NE(decoded_bitmaps.find(std::string(kTestTextureId1Decoded)),
            decoded_bitmaps.end());
  std::string decoded_bitmap_1 =
      decoded_bitmaps.at(std::string(kTestTextureId1Decoded));
  EXPECT_EQ(decoded_bitmap_1, test_bitmap_1);

  EXPECT_NE(decoded_bitmaps.find(std::string(kTestTextureId2Decoded)),
            decoded_bitmaps.end());
  std::string decoded_bitmap_2 =
      decoded_bitmaps.at(std::string(kTestTextureId2Decoded));
  EXPECT_EQ(decoded_bitmap_2, test_bitmap_2);
}

TEST(BrushTest, DecodeBrushWithInvalidBrushSize) {
  proto::Brush brush_proto;
  brush_proto.set_size_stroke_space(-8);
  brush_proto.set_epsilon_stroke_space(1.1);
  EncodeColor(Color::Green(), *brush_proto.mutable_color());
  brush_proto.mutable_brush_family()->add_coats()->mutable_tip();

  EXPECT_THAT(DecodeBrush(brush_proto),
              StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("size")));
}

TEST(BrushTest, DecodeBrushWithInvalidBrushEpsilon) {
  proto::Brush brush_proto;
  brush_proto.set_size_stroke_space(20);
  brush_proto.set_epsilon_stroke_space(-1.1);
  EncodeColor(Color::Green(), *brush_proto.mutable_color());
  brush_proto.mutable_brush_family()->add_coats()->mutable_tip();

  EXPECT_THAT(
      DecodeBrush(brush_proto),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("epsilon")));
}

// This test ensures that we set correct proto field defaults when adding new
// BrushCoat struct fields, to avoid a repeat of b/337238252.
TEST(BrushTest, EmptyBrushCoatProtoDecodesToDefaultBrushCoat) {
  proto::BrushCoat coat_proto;
  EXPECT_THAT(DecodeBrushCoat(coat_proto),
              IsOkAndHolds(BrushCoatEq(BrushCoat())));
}

// This test ensures that we set correct proto field defaults when adding new
// BrushTip struct fields, to avoid a repeat of b/337238252.
TEST(BrushTest, EmptyBrushTipProtoDecodesToDefaultBrushTip) {
  proto::BrushTip tip_proto;
  EXPECT_THAT(DecodeBrushTip(tip_proto), IsOkAndHolds(BrushTipEq(BrushTip())));
}

TEST(BrushTest, DecodeInvalidBrushTip) {
  // The proto is fine, but the struct fails validation.
  proto::BrushTip tip_proto;
  tip_proto.set_particle_gap_duration_seconds(-1.f);
  EXPECT_THAT(DecodeBrushTip(tip_proto),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("particle_gap_duration")));
}

void DecodeBrushDoesNotCrashOnArbitraryInput(const proto::Brush& brush_proto) {
  DecodeBrush(brush_proto).IgnoreError();
}
FUZZ_TEST(BrushTest, DecodeBrushDoesNotCrashOnArbitraryInput);

void DecodeBrushFamilyDoesNotCrashOnArbitraryInput(
    const proto::BrushFamily& family_proto) {
  DecodeBrushFamily(family_proto).IgnoreError();
}
FUZZ_TEST(BrushTest, DecodeBrushFamilyDoesNotCrashOnArbitraryInput);

void DecodeBrushTipDoesNotCrashOnArbitraryInput(
    const proto::BrushTip& tip_proto) {
  DecodeBrushTip(tip_proto).IgnoreError();
}
FUZZ_TEST(BrushTest, DecodeBrushTipDoesNotCrashOnArbitraryInput);

TEST(BrushTest, EncodeBrushWithoutTextureMap) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{
          .corner_rounding = 0.25f,
          .particle_gap_distance_scale = 1,
          .particle_gap_duration = Duration32::Seconds(2),
      },
      {.texture_layers = {BrushPaint::StampingTexture{
           .client_texture_id = std::string(kTestTextureId1),
           .blend_mode = BrushPaint::BlendMode::kSrcIn}},
       .self_overlap = BrushPaint::SelfOverlap::kDiscard},
      BrushFamily::PassthroughModel{});
  ASSERT_THAT(family, IsOk());
  absl::StatusOr<Brush> brush = Brush::Create(*family, Color::Green(), 10, 1.1);
  ASSERT_THAT(brush, IsOk());
  proto::Brush brush_proto_out;
  int callback_count = 0;
  TextureBitmapProvider callback = [&callback_count](absl::string_view id) {
    callback_count++;
    return std::nullopt;
  };
  EncodeBrush(*brush, brush_proto_out, callback);

  proto::Brush brush_proto;
  brush_proto.set_size_stroke_space(10);
  brush_proto.set_epsilon_stroke_space(1.1);
  brush_proto.mutable_color()->set_r(0);
  brush_proto.mutable_color()->set_g(1);
  brush_proto.mutable_color()->set_b(0);
  brush_proto.mutable_color()->set_a(1);
  brush_proto.mutable_color()->set_color_space(
      proto::ColorSpace::COLOR_SPACE_SRGB);
  brush_proto.mutable_brush_family()
      ->mutable_input_model()
      ->mutable_passthrough_model();
  brush_proto.mutable_brush_family()->set_min_version(0);
  proto::BrushCoat* coat_proto =
      brush_proto.mutable_brush_family()->add_coats();
  coat_proto->mutable_tip()->set_scale_x(1.f);
  coat_proto->mutable_tip()->set_scale_y(1.f);
  coat_proto->mutable_tip()->set_corner_rounding(0.25f);
  coat_proto->mutable_tip()->set_slant_radians(0.f);
  coat_proto->mutable_tip()->set_pinch(0.f);
  coat_proto->mutable_tip()->set_rotation_radians(0.f);
  coat_proto->mutable_tip()->set_particle_gap_distance_scale(1);
  coat_proto->mutable_tip()->set_particle_gap_duration_seconds(2);
  proto::BrushPaint* paint_proto = coat_proto->add_paint_preferences();
  proto::BrushPaint::TextureLayer* layer_proto =
      paint_proto->add_texture_layers();
  layer_proto->set_client_texture_id("test-texture-one");
  layer_proto->set_mapping(proto::BrushPaint::TextureLayer::MAPPING_STAMPING);
  layer_proto->set_blend_mode(
      proto::BrushPaint::TextureLayer::BLEND_MODE_SRC_IN);
  paint_proto->set_self_overlap(proto::BrushPaint::SELF_OVERLAP_DISCARD);

  EXPECT_THAT(brush_proto_out, EquivToProto(brush_proto));
  EXPECT_EQ(callback_count, 1);
}

TEST(BrushTest, EncodeBrushWithTextureMap) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{
          .corner_rounding = 0.25f,
          .particle_gap_distance_scale = 1,
          .particle_gap_duration = Duration32::Seconds(2),
      },
      {.texture_layers = {BrushPaint::TilingTexture{
           .client_texture_id = std::string(kTestTextureId1),
           .size_unit = BrushPaint::TextureSizeUnit::kBrushSize,
           .wrap_y = BrushPaint::TextureWrap::kMirror,
           .size = {10, 15},
           .blend_mode = BrushPaint::BlendMode::kSrcIn}},
       .self_overlap = BrushPaint::SelfOverlap::kAccumulate},
      BrushFamily::PassthroughModel{});
  ASSERT_THAT(family, IsOk());
  absl::StatusOr<Brush> brush = Brush::Create(*family, Color::Green(), 10, 1.1);
  ASSERT_THAT(brush, IsOk());
  proto::Brush brush_proto_out;
  int callback_count = 0;
  TextureBitmapProvider callback =
      [&callback_count](absl::string_view id) -> std::optional<std::string> {
    callback_count++;
    if (kTestTextureId1 == id) {
      return TestPngBytes1x1();
    } else if (kTestTextureId2 == id) {
      return TestPngBytes2x2();
    }
    return std::nullopt;
  };
  EncodeBrush(*brush, brush_proto_out, callback);

  proto::Brush brush_proto;
  brush_proto.set_size_stroke_space(10);
  brush_proto.set_epsilon_stroke_space(1.1);
  brush_proto.mutable_color()->set_r(0);
  brush_proto.mutable_color()->set_g(1);
  brush_proto.mutable_color()->set_b(0);
  brush_proto.mutable_color()->set_a(1);
  brush_proto.mutable_color()->set_color_space(
      proto::ColorSpace::COLOR_SPACE_SRGB);
  brush_proto.mutable_brush_family()
      ->mutable_input_model()
      ->mutable_passthrough_model();
  brush_proto.mutable_brush_family()->set_min_version(0);
  brush_proto.mutable_brush_family()->mutable_texture_id_to_bitmap()->insert(
      {std::string(kTestTextureId1), TestPngBytes1x1()});
  proto::BrushCoat* coat_proto =
      brush_proto.mutable_brush_family()->add_coats();
  proto::BrushTip* tip_proto = coat_proto->mutable_tip();
  tip_proto->set_scale_x(1.f);
  tip_proto->set_scale_y(1.f);
  tip_proto->set_corner_rounding(0.25f);
  tip_proto->set_slant_radians(0.f);
  tip_proto->set_pinch(0.f);
  tip_proto->set_rotation_radians(0.f);
  tip_proto->set_particle_gap_distance_scale(1);
  tip_proto->set_particle_gap_duration_seconds(2);
  proto::BrushPaint* paint_proto = coat_proto->add_paint_preferences();
  proto::BrushPaint::TextureLayer* texture_layer_proto =
      paint_proto->add_texture_layers();
  texture_layer_proto->set_client_texture_id(kTestTextureId1);
  texture_layer_proto->set_mapping(
      proto::BrushPaint::TextureLayer::MAPPING_TILING);
  texture_layer_proto->set_origin(
      proto::BrushPaint::TextureLayer::ORIGIN_STROKE_SPACE_ORIGIN);
  texture_layer_proto->set_size_x(10);
  texture_layer_proto->set_size_y(15);
  texture_layer_proto->set_size_unit(
      proto::BrushPaint::TextureLayer::SIZE_UNIT_BRUSH_SIZE);
  texture_layer_proto->set_wrap_x(proto::BrushPaint::TextureLayer::WRAP_REPEAT);
  texture_layer_proto->set_wrap_y(proto::BrushPaint::TextureLayer::WRAP_MIRROR);
  texture_layer_proto->set_offset_x(0.f);
  texture_layer_proto->set_offset_y(0.f);
  texture_layer_proto->set_rotation_in_radians(0.f);
  texture_layer_proto->set_blend_mode(
      proto::BrushPaint::TextureLayer::BLEND_MODE_SRC_IN);
  paint_proto->set_self_overlap(proto::BrushPaint::SELF_OVERLAP_ACCUMULATE);

  EXPECT_THAT(brush_proto_out, EqualsProto(brush_proto));
  EXPECT_EQ(callback_count, 1);
}

TEST(BrushTest, EncodeBrushFamilyTextureMap) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{.corner_rounding = 0.25f},
      {.texture_layers = {BrushPaint::StampingTexture{
                              .client_texture_id = std::string(kTestTextureId1),
                              .blend_mode = BrushPaint::BlendMode::kSrcIn},
                          BrushPaint::StampingTexture{
                              .client_texture_id = std::string(kTestTextureId2),
                              .blend_mode = BrushPaint::BlendMode::kSrcIn},
                          BrushPaint::StampingTexture{
                              .client_texture_id = "unknown",
                              .blend_mode = BrushPaint::BlendMode::kSrcIn}},
       .self_overlap = BrushPaint::SelfOverlap::kDiscard});
  ASSERT_THAT(family, IsOk());
  Map<std::string, std::string> texture_id_to_bitmap_proto_out;
  int distinct_texture_ids_count = 0;
  TextureBitmapProvider callback =
      [&distinct_texture_ids_count](
          absl::string_view id) -> std::optional<std::string> {
    distinct_texture_ids_count++;
    if (kTestTextureId1 == id) {
      return TestPngBytes1x1();
    } else if (kTestTextureId2 == id) {
      return TestPngBytes2x2();
    }
    return std::nullopt;
  };
  EncodeBrushFamilyTextureMap(*family, texture_id_to_bitmap_proto_out,
                              callback);
  EXPECT_EQ(texture_id_to_bitmap_proto_out.size(), 2);

  auto expected_bitmap_proto_1 = TestPngBytes1x1();
  EXPECT_EQ(texture_id_to_bitmap_proto_out.at(kTestTextureId1),
            expected_bitmap_proto_1);

  auto expected_bitmap_proto_2 = TestPngBytes2x2();
  EXPECT_EQ(texture_id_to_bitmap_proto_out.at(kTestTextureId2),
            expected_bitmap_proto_2);
  EXPECT_EQ(distinct_texture_ids_count, 3);
}

TEST(BrushTest, EncodeBrushFamilyTextureMapWithNonEmptyProto) {
  absl::StatusOr<BrushFamily> family = BrushFamily();
  ASSERT_THAT(family, IsOk());
  Map<std::string, std::string> texture_id_to_bitmap_proto_out;
  texture_id_to_bitmap_proto_out.insert({"existing_id", TestPngBytes1x1()});

  int callback_count = 0;
  TextureBitmapProvider callback =
      [&callback_count](absl::string_view id) -> std::optional<std::string> {
    callback_count++;
    return std::nullopt;
  };

  EncodeBrushFamilyTextureMap(*family, texture_id_to_bitmap_proto_out,
                              callback);
  EXPECT_EQ(texture_id_to_bitmap_proto_out.size(), 0);
  EXPECT_EQ(callback_count, 0);
}

TEST(BrushTest, EncodeBrushFamilyTextureMapWithEncodedTextureIds) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{},
      {.texture_layers = {
           BrushPaint::StampingTexture{.client_texture_id = "client-id-1"},
           BrushPaint::StampingTexture{.client_texture_id = "client-id-2"},
           BrushPaint::StampingTexture{.client_texture_id = "no-bitmap"}}});
  ASSERT_THAT(family, IsOk());

  Map<std::string, std::string> texture_id_to_bitmap_out;
  EncodeBrushFamilyTextureMap(
      *family, texture_id_to_bitmap_out,
      [](absl::string_view client_id) -> std::optional<std::string> {
        if (client_id == "client-id-1") return TestPngBytes1x1();
        if (client_id == "client-id-2") return TestPngBytes2x2();
        return std::nullopt;
      },
      [](absl::string_view client_id) -> std::string {
        if (client_id == "client-id-1") return "encoded-id-1";
        if (client_id == "client-id-2") return "encoded-id-2";
        return std::string(client_id);
      });

  EXPECT_THAT(texture_id_to_bitmap_out,
              UnorderedElementsAre(Pair("encoded-id-1", TestPngBytes1x1()),
                                   Pair("encoded-id-2", TestPngBytes2x2())));
}

TEST(BrushTest, EncodeBrushFamilyWithEncodedTextureIds) {
  // "client-id-2" has no bitmap, verifying its layer still uses the encoded ID.
  std::vector<BrushCoat> coats = {
      {.paint_preferences = {{.texture_layers = {BrushPaint::TilingTexture{
                                  .client_texture_id = "client-id-1"}}},
                             {.texture_layers = {BrushPaint::StampingTexture{
                                  .client_texture_id = "client-id-2"}}}}}};
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(coats);
  ASSERT_THAT(family, IsOk());

  proto::BrushFamily family_proto;
  EncodeBrushFamily(
      *family, family_proto,
      [](absl::string_view client_id) -> std::optional<std::string> {
        if (client_id == "client-id-1") return TestPngBytes1x1();
        return std::nullopt;
      },
      [](absl::string_view client_id) -> std::string {
        if (client_id == "client-id-1") return "encoded-id-1";
        if (client_id == "client-id-2") return "encoded-id-2";
        return std::string(client_id);
      });

  ASSERT_EQ(family_proto.coats_size(), 1);
  const proto::BrushCoat& coat_proto = family_proto.coats(0);
  ASSERT_EQ(coat_proto.paint_preferences_size(), 2);
  ASSERT_EQ(coat_proto.paint_preferences(0).texture_layers_size(), 1);
  EXPECT_EQ(
      coat_proto.paint_preferences(0).texture_layers(0).client_texture_id(),
      "encoded-id-1");
  ASSERT_EQ(coat_proto.paint_preferences(1).texture_layers_size(), 1);
  EXPECT_EQ(
      coat_proto.paint_preferences(1).texture_layers(0).client_texture_id(),
      "encoded-id-2");
  EXPECT_THAT(family_proto.texture_id_to_bitmap(),
              UnorderedElementsAre(Pair("encoded-id-1", TestPngBytes1x1())));
}

TEST(BrushTest, EncodeBrushFamilyWithEncodedTextureIdsInNewLayerFormat) {
  // `HueOffset` requires `Version::k2()`, which encodes texture layers using
  // the nested `tiling_texture` and `stamping_texture` messages.
  std::vector<BrushCoat> coats = {
      {.paint_preferences = {{.texture_layers = {BrushPaint::TilingTexture{
                                  .client_texture_id = "client-id-1"}},
                              .color_functions = {ColorFunction{
                                  .parameters = ColorFunction::HueOffset{}}}},
                             {.texture_layers = {BrushPaint::StampingTexture{
                                  .client_texture_id = "client-id-2"}}}}}};
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(coats);
  ASSERT_THAT(family, IsOk());

  proto::BrushFamily family_proto;
  EncodeBrushFamily(
      *family, family_proto,
      [](absl::string_view client_id) -> std::optional<std::string> {
        if (client_id == "client-id-1") return TestPngBytes1x1();
        if (client_id == "client-id-2") return TestPngBytes2x2();
        return std::nullopt;
      },
      [](absl::string_view client_id) -> std::string {
        if (client_id == "client-id-1") return "encoded-id-1";
        if (client_id == "client-id-2") return "encoded-id-2";
        return std::string(client_id);
      });

  EXPECT_EQ(family_proto.min_version(), Version::k2().value());
  ASSERT_EQ(family_proto.coats_size(), 1);
  const proto::BrushCoat& coat_proto = family_proto.coats(0);
  ASSERT_EQ(coat_proto.paint_preferences_size(), 2);
  ASSERT_EQ(coat_proto.paint_preferences(0).texture_layers_size(), 1);
  EXPECT_EQ(coat_proto.paint_preferences(0)
                .texture_layers(0)
                .tiling_texture()
                .client_texture_id(),
            "encoded-id-1");
  ASSERT_EQ(coat_proto.paint_preferences(1).texture_layers_size(), 1);
  const proto::BrushPaint::StampingTexture& stamping_proto =
      coat_proto.paint_preferences(1).texture_layers(0).stamping_texture();
  EXPECT_EQ(stamping_proto.client_texture_id(), "encoded-id-2");
  EXPECT_FALSE(stamping_proto.has_animation_frames());
  EXPECT_FALSE(stamping_proto.has_animation_rows());
  EXPECT_FALSE(stamping_proto.has_animation_columns());
  EXPECT_FALSE(stamping_proto.has_animation_duration_ms());
  EXPECT_FALSE(stamping_proto.has_animation_repeat_mode());
  EXPECT_THAT(family_proto.texture_id_to_bitmap(),
              UnorderedElementsAre(Pair("encoded-id-1", TestPngBytes1x1()),
                                   Pair("encoded-id-2", TestPngBytes2x2())));
}

TEST(BrushTest, EncodeMultipleBrushFamiliesWithEncodedTextureIds) {
  absl::StatusOr<BrushFamily> v0_family = BrushFamily::Create(
      BrushTip{}, {.texture_layers = {BrushPaint::TilingTexture{
                       .client_texture_id = "client-id-1"}}});
  ASSERT_THAT(v0_family, IsOk());
  absl::StatusOr<BrushFamily> v2_family = BrushFamily::Create(
      BrushTip{}, {.texture_layers = {BrushPaint::StampingTexture{
                       .client_texture_id = "client-id-2"}},
                   .color_functions = {ColorFunction{
                       .parameters = ColorFunction::HueOffset{}}}});
  ASSERT_THAT(v2_family, IsOk());

  proto::BrushFamily family_proto;
  EncodeMultipleBrushFamilies(
      {*v0_family, *v2_family}, family_proto,
      [](absl::string_view client_id) -> std::optional<std::string> {
        if (client_id == "client-id-1") return TestPngBytes1x1();
        if (client_id == "client-id-2") return TestPngBytes2x2();
        return std::nullopt;
      },
      [](absl::string_view client_id) -> std::string {
        if (client_id == "client-id-1") return "encoded-id-1";
        if (client_id == "client-id-2") return "encoded-id-2";
        return std::string(client_id);
      });

  EXPECT_EQ(family_proto.min_version(), Version::k0().value());
  ASSERT_EQ(family_proto.coats_size(), 1);
  ASSERT_EQ(family_proto.coats(0).paint_preferences_size(), 1);
  ASSERT_EQ(family_proto.coats(0).paint_preferences(0).texture_layers_size(),
            1);
  EXPECT_EQ(family_proto.coats(0)
                .paint_preferences(0)
                .texture_layers(0)
                .client_texture_id(),
            "encoded-id-1");
  EXPECT_THAT(family_proto.texture_id_to_bitmap(),
              UnorderedElementsAre(Pair("encoded-id-1", TestPngBytes1x1())));

  ASSERT_EQ(family_proto.newer_brush_families_size(), 1);
  const proto::BrushFamily& newer_proto = family_proto.newer_brush_families(0);
  EXPECT_EQ(newer_proto.min_version(), Version::k2().value());
  ASSERT_EQ(newer_proto.coats_size(), 1);
  ASSERT_EQ(newer_proto.coats(0).paint_preferences_size(), 1);
  ASSERT_EQ(newer_proto.coats(0).paint_preferences(0).texture_layers_size(), 1);
  EXPECT_EQ(newer_proto.coats(0)
                .paint_preferences(0)
                .texture_layers(0)
                .stamping_texture()
                .client_texture_id(),
            "encoded-id-2");
  EXPECT_THAT(newer_proto.texture_id_to_bitmap(),
              UnorderedElementsAre(Pair("encoded-id-2", TestPngBytes2x2())));
}

TEST(BrushTest, EncodeBrushWithEncodedTextureIds) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{}, {.texture_layers = {BrushPaint::TilingTexture{
                       .client_texture_id = "client-id-1"}}});
  ASSERT_THAT(family, IsOk());
  absl::StatusOr<Brush> brush = Brush::Create(*family, Color::Green(), 10, 1.1);
  ASSERT_THAT(brush, IsOk());

  proto::Brush brush_proto;
  EncodeBrush(
      *brush, brush_proto,
      [](absl::string_view client_id) -> std::optional<std::string> {
        if (client_id == "client-id-1") return TestPngBytes1x1();
        return std::nullopt;
      },
      [](absl::string_view client_id) -> std::string {
        if (client_id == "client-id-1") return "encoded-id-1";
        return std::string(client_id);
      });

  const proto::BrushFamily& family_proto = brush_proto.brush_family();
  ASSERT_EQ(family_proto.coats_size(), 1);
  ASSERT_EQ(family_proto.coats(0).paint_preferences_size(), 1);
  ASSERT_EQ(family_proto.coats(0).paint_preferences(0).texture_layers_size(),
            1);
  EXPECT_EQ(family_proto.coats(0)
                .paint_preferences(0)
                .texture_layers(0)
                .client_texture_id(),
            "encoded-id-1");
  EXPECT_THAT(family_proto.texture_id_to_bitmap(),
              UnorderedElementsAre(Pair("encoded-id-1", TestPngBytes1x1())));
}

TEST(BrushTest, EncodeBrushFamilyWithFallbacksIgnoresEncodedTextureIds) {
  proto::BrushFamily original_proto;
  ASSERT_TRUE(TextFormat::ParseFromString(
      R"pb(
        min_version: 0
        coats {
          paint_preferences {
            texture_layers {
              client_texture_id: "original-id"
              mapping: MAPPING_STAMPING
              blend_mode: BLEND_MODE_SRC_OVER
            }
          }
        }
        texture_id_to_bitmap { key: "original-id" value: "png-bytes" }
        newer_brush_families { min_version: 1 }
      )pb",
      &original_proto));
  absl::StatusOr<BrushFamily> family = DecodeBrushFamily(
      original_proto,
      [](absl::string_view encoded_id, absl::string_view bitmap) {
        return "renamed-id";
      },
      Version::k0());
  ASSERT_THAT(family, IsOkAndHolds(Property(&BrushFamily::HasFallbacks, true)));

  int bitmap_call_count = 0;
  int encoded_id_call_count = 0;
  proto::BrushFamily encoded_proto;
  EncodeBrushFamily(
      *family, encoded_proto,
      [&bitmap_call_count](absl::string_view id) -> std::optional<std::string> {
        bitmap_call_count++;
        return "other-png-bytes";
      },
      [&encoded_id_call_count](absl::string_view id) -> std::string {
        encoded_id_call_count++;
        return "other-encoded-id";
      });

  EXPECT_THAT(encoded_proto, EqualsProto(original_proto));
  EXPECT_EQ(bitmap_call_count, 0);
  EXPECT_EQ(encoded_id_call_count, 0);
}

TEST(BrushTest, EncodeBrushFamilyIntoNonEmptyProto) {
  // Create a brush family with no ID.
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{.corner_rounding = 0.25f},
      {.texture_layers = {BrushPaint::StampingTexture{
           .client_texture_id = std::string(kTestTextureId1)}}});
  ASSERT_THAT(family, IsOk());
  // Initialize the proto with a non-empty ID, and a different brush tip.
  proto::BrushFamily family_proto_out;
  family_proto_out.add_coats()->mutable_tip()->set_corner_rounding(1.0f);
  family_proto_out.set_client_brush_family_id("marker");

  EncodeBrushFamily(*family, family_proto_out);

  // After encoding, the old tip proto should be replaced, and the old ID
  // should get cleared.
  ASSERT_EQ(family_proto_out.coats_size(), 1u);
  EXPECT_EQ(family_proto_out.coats(0).tip().corner_rounding(), 0.25f);
  EXPECT_FALSE(family_proto_out.has_client_brush_family_id());
}

TEST(BrushTest, DecodeBrushFamilyWithNoInputModel) {
  proto::BrushFamily family_proto;
  family_proto.add_coats()->mutable_tip();
  absl::StatusOr<BrushFamily> family = DecodeBrushFamily(family_proto);
  ASSERT_THAT(family, IsOk());
  EXPECT_THAT(family->GetInputModel(),
              BrushFamilyInputModelEq(BrushFamily::DefaultInputModel()));
}

TEST(BrushTest, DecodeBrushFamilyReturnsErrorStatusFromCallback) {
  absl::Status error_status = absl::InternalError("test error");
  ClientTextureIdProviderAndBitmapReceiver callback =
      [&error_status](absl::string_view,
                      absl::string_view) -> absl::StatusOr<std::string> {
    return error_status;
  };
  proto::BrushFamily family_proto;
  family_proto.add_coats()
      ->add_paint_preferences()
      ->add_texture_layers()
      ->set_client_texture_id(kTestTextureId1);
  absl::StatusOr<BrushFamily> family =
      DecodeBrushFamily(family_proto, callback);
  ASSERT_THAT(family, StatusIs(absl::StatusCode::kInternal, "test error"));
}

void EncodeDecodeBrushRoundTrip(const Brush& brush_in) {
  int encode_callback_count = 0;
  int decode_callback_count = 0;
  TextureBitmapProvider encode_callback =
      [&encode_callback_count](
          absl::string_view id) -> std::optional<std::string> {
    encode_callback_count++;
    return std::nullopt;
  };
  ClientTextureIdProviderAndBitmapReceiver decode_callback =
      [&decode_callback_count](
          absl::string_view id,
          absl::string_view bitmap) -> absl::StatusOr<std::string> {
    decode_callback_count++;
    return std::string(id);
  };
  proto::Brush brush_proto_in;
  EncodeBrush(brush_in, brush_proto_in, encode_callback);

  // Fuzz tests will generate brushes with development versions, so
  // max_version must be kDevelopment.
  absl::StatusOr<Brush> brush_out =
      DecodeBrush(brush_proto_in, decode_callback, Version::kDevelopment());
  ASSERT_THAT(brush_out, IsOkAndHolds(BrushEq(brush_in)));
  EXPECT_EQ(encode_callback_count, decode_callback_count);

  encode_callback_count = 0;  // Reset the callback count.
  proto::Brush brush_proto_out;
  EncodeBrush(*brush_out, brush_proto_out, encode_callback);
  EXPECT_THAT(brush_proto_out, EqualsProto(brush_proto_in));
  EXPECT_EQ(encode_callback_count, decode_callback_count);
}
FUZZ_TEST(BrushTest, EncodeDecodeBrushRoundTrip)
    .WithDomains(SerializableBrush());

void EncodeDecodeBrushFamilyRoundTrip(const BrushFamily& family_in) {
  proto::BrushFamily family_proto_in;
  EncodeBrushFamily(family_in, family_proto_in);

  // Fuzz tests will generate brushes with development versions, so
  // max_version must be kDevelopment.
  absl::StatusOr<BrushFamily> family_out =
      DecodeBrushFamily(family_proto_in, Version::kDevelopment());
  ASSERT_THAT(family_out, IsOkAndHolds(BrushFamilyEq(family_in)));

  proto::BrushFamily family_proto_out;
  EncodeBrushFamily(*family_out, family_proto_out);
  EXPECT_THAT(family_proto_out, EqualsProto(family_proto_in));
}
FUZZ_TEST(BrushTest, EncodeDecodeBrushFamilyRoundTrip)
    .WithDomains(SerializableBrushFamily());

// Unlike the Brush and BrushFamily classes, BrushCoat is an open struct that
// does not enforce validity. Proto encode/decode round-tripping is only
// guaranteed for valid BrushCoat structs.
void EncodeDecodeValidBrushCoatRoundTrip(const BrushCoat& coat_in) {
  proto::BrushCoat coat_proto_in;
  EncodeBrushCoat(coat_in, coat_proto_in);

  absl::StatusOr<BrushCoat> coat_out = DecodeBrushCoat(coat_proto_in);
  ASSERT_THAT(coat_out, IsOkAndHolds(BrushCoatEq(coat_in)));

  proto::BrushCoat coat_proto_out;
  EncodeBrushCoat(*coat_out, coat_proto_out);
  EXPECT_THAT(coat_proto_out, EqualsProto(coat_proto_in));
}
FUZZ_TEST(BrushTest, EncodeDecodeValidBrushCoatRoundTrip)
    .WithDomains(SerializableBrushCoat());

// Unlike the Brush and BrushFamily classes, BrushTip is an open struct that
// does not enforce validity. Proto encode/decode round-tripping is only
// guaranteed for valid BrushTip structs.
void EncodeDecodeValidBrushTipRoundTrip(const BrushTip& tip_in) {
  proto::BrushTip tip_proto_in;
  EncodeBrushTip(tip_in, tip_proto_in);

  absl::StatusOr<BrushTip> tip_out = DecodeBrushTip(tip_proto_in);
  ASSERT_THAT(tip_out, IsOkAndHolds(BrushTipEq(tip_in)));

  proto::BrushTip tip_proto_out;
  EncodeBrushTip(*tip_out, tip_proto_out);
  EXPECT_THAT(tip_proto_out, EqualsProto(tip_proto_in));
}
FUZZ_TEST(BrushTest, EncodeDecodeValidBrushTipRoundTrip)
    .WithDomains(SerializableBrushTip());

}  // namespace
}  // namespace ink

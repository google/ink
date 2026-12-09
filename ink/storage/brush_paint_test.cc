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

#include "ink/brush/brush_paint.h"

#include <string>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "ink/brush/color_function.h"
#include "ink/brush/fuzz_domains.h"
#include "ink/brush/type_matchers.h"
#include "ink/storage/brush.h"
#include "ink/storage/proto/brush_family.pb.h"
#include "ink/storage/proto_matchers.h"

namespace ink {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::absl_testing::StatusIs;
using ::testing::ElementsAre;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::SizeIs;

constexpr absl::string_view kTestTextureId1 = "test-texture-one";

// This test ensures that we set correct proto field defaults when adding new
// BrushPaint struct fields, to avoid a repeat of b/337238252.
TEST(BrushPaintTest, EmptyBrushPaintProtoDecodesToDefaultBrushPaint) {
  proto::BrushPaint paint_proto;
  EXPECT_THAT(DecodeBrushPaint(paint_proto),
              IsOkAndHolds(BrushPaintEq(BrushPaint())));
}

// This test ensures that we set correct proto field defaults when adding new
// `BrushPaint::TextureLayer` struct fields, to avoid a repeat of b/337238252.
TEST(BrushPaintTest, MostlyEmptyTextureLayerProtoDecodesWithDefaultValues) {
  proto::BrushPaint paint_proto;
  // The proto should decode successfully, and all the omitted proto fields
  // should be set to their default values in the `BrushPaint::TextureLayer`
  // struct.
  paint_proto.add_texture_layers();
  absl::StatusOr<BrushPaint> brush_paint = DecodeBrushPaint(paint_proto);
  ASSERT_THAT(brush_paint, IsOk());
  EXPECT_THAT(
      brush_paint->texture_layers,
      ElementsAre(BrushPaintTextureLayerEq(BrushPaint::TextureLayer{})));
}

TEST(BrushPaintTest, DecodeBrushPaintWithInconsistentStampingAnimationFrames) {
  proto::BrushPaint paint_proto;
  proto::BrushPaint::StampingTexture* stamping1 =
      paint_proto.add_texture_layers()->mutable_stamping_texture();
  stamping1->set_animation_frames(1);
  stamping1->set_animation_rows(2);
  proto::BrushPaint::StampingTexture* stamping2 =
      paint_proto.add_texture_layers()->mutable_stamping_texture();
  stamping2->set_animation_frames(2);
  stamping2->set_animation_rows(2);
  EXPECT_THAT(DecodeBrushPaint(paint_proto),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("animation_frames` must be the same")));
}

TEST(BrushPaintTest, DecodeBrushPaintWithInconsistentStampingAnimationRows) {
  proto::BrushPaint paint_proto;
  proto::BrushPaint::StampingTexture* stamping1 =
      paint_proto.add_texture_layers()->mutable_stamping_texture();
  stamping1->set_animation_rows(1);
  proto::BrushPaint::StampingTexture* stamping2 =
      paint_proto.add_texture_layers()->mutable_stamping_texture();
  stamping2->set_animation_rows(2);
  EXPECT_THAT(DecodeBrushPaint(paint_proto),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("animation_rows` must be the same")));
}

TEST(BrushPaintTest, DecodeBrushPaintWithInconsistentStampingAnimationColumns) {
  proto::BrushPaint paint_proto;
  proto::BrushPaint::StampingTexture* stamping1 =
      paint_proto.add_texture_layers()->mutable_stamping_texture();
  stamping1->set_animation_columns(1);
  proto::BrushPaint::StampingTexture* stamping2 =
      paint_proto.add_texture_layers()->mutable_stamping_texture();
  stamping2->set_animation_columns(2);
  EXPECT_THAT(DecodeBrushPaint(paint_proto),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("animation_columns` must be the same")));
}

TEST(BrushPaintTest,
     DecodeBrushPaintWithInconsistentStampingAnimationDuration) {
  proto::BrushPaint paint_proto;
  proto::BrushPaint::StampingTexture* stamping1 =
      paint_proto.add_texture_layers()->mutable_stamping_texture();
  stamping1->set_animation_duration_ms(1);
  proto::BrushPaint::StampingTexture* stamping2 =
      paint_proto.add_texture_layers()->mutable_stamping_texture();
  stamping2->set_animation_duration_ms(2);
  EXPECT_THAT(DecodeBrushPaint(paint_proto),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("animation_duration` must be the same")));
}

TEST(BrushPaintTest,
     DecodeBrushPaintWithInconsistentStampingAnimationRepeatMode) {
  proto::BrushPaint paint_proto;
  proto::BrushPaint::StampingTexture* stamping1 =
      paint_proto.add_texture_layers()->mutable_stamping_texture();
  stamping1->set_animation_repeat_mode(
      proto::BrushPaint::TextureLayer::ANIMATION_REPEAT_RESTART);
  proto::BrushPaint::StampingTexture* stamping2 =
      paint_proto.add_texture_layers()->mutable_stamping_texture();
  stamping2->set_animation_repeat_mode(
      proto::BrushPaint::TextureLayer::ANIMATION_REPEAT_REVERSE);
  EXPECT_THAT(DecodeBrushPaint(paint_proto),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("animation_repeat_mode` must be the same")));
}

TEST(BrushPaintTest, DecodeBrushPaintWithInvalidColorFunction) {
  proto::BrushPaint paint_proto;
  paint_proto.add_color_functions()->set_opacity_multiplier(-0.5f);
  EXPECT_THAT(
      DecodeBrushPaint(paint_proto),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("multiplier")));
}

TEST(BrushPaintTest, DecodeBrushPaintReturnsErrorStatusFromCallback) {
  absl::Status error_status = absl::InternalError("test error");
  ClientTextureIdProvider callback =
      [&error_status](
          absl::string_view encoded_id) -> absl::StatusOr<std::string> {
    return error_status;
  };
  proto::BrushPaint paint_proto;
  paint_proto.add_texture_layers()->set_client_texture_id(kTestTextureId1);
  absl::StatusOr<BrushPaint> paint = DecodeBrushPaint(paint_proto, callback);
  ASSERT_THAT(paint, StatusIs(absl::StatusCode::kInternal, "test error"));
}

TEST(BrushPaintTest, EncodeBrushPaintIntoNonEmptyProto) {
  proto::BrushPaint paint_proto;
  paint_proto.add_texture_layers()->set_client_texture_id("stale-texture");
  paint_proto.add_color_functions()->set_opacity_multiplier(0.5f);
  paint_proto.set_self_overlap(proto::BrushPaint::SELF_OVERLAP_DISCARD);

  BrushPaint paint = {
      .color_functions = {
          ColorFunction{ColorFunction::OpacityMultiplier{0.25f}}},
      .self_overlap = BrushPaint::SelfOverlap::kAccumulate,
  };
  EncodeBrushPaint(paint, paint_proto);

  EXPECT_THAT(paint_proto.texture_layers(), IsEmpty());
  ASSERT_THAT(paint_proto.color_functions(), SizeIs(1));
  EXPECT_EQ(paint_proto.color_functions(0).opacity_multiplier(), 0.25f);
  EXPECT_EQ(paint_proto.self_overlap(),
            proto::BrushPaint::SELF_OVERLAP_ACCUMULATE);
}

TEST(BrushPaintTest, EncodeBrushPaintWithInvalidTextureOrigin) {
  BrushPaint paint;
  paint.texture_layers.push_back(BrushPaint::TilingTexture{
      .client_texture_id = std::string(kTestTextureId1),
      .origin = static_cast<BrushPaint::TextureOrigin>(99),
      .size = {10, 15}});
  proto::BrushPaint paint_proto;
  EncodeBrushPaint(paint, paint_proto);
  ASSERT_THAT(paint_proto.texture_layers(), SizeIs(1));
  EXPECT_TRUE(paint_proto.texture_layers(0).has_tiling_texture());
  proto::BrushPaint::TilingTexture texture_proto =
      paint_proto.texture_layers(0).tiling_texture();
  EXPECT_EQ(texture_proto.size_x(), 10);
  EXPECT_EQ(texture_proto.size_y(), 15);
  EXPECT_EQ(texture_proto.origin(),
            proto::BrushPaint::TextureLayer::ORIGIN_UNSPECIFIED);
}

// Unlike the Brush and BrushFamily classes, BrushPaint is an open struct that
// does not enforce validity. Proto encode/decode round-tripping is only
// guaranteed for valid BrushPaint structs.
void EncodeDecodeValidBrushPaintRoundTrip(const BrushPaint& paint_in) {
  proto::BrushPaint paint_proto_in;
  EncodeBrushPaint(paint_in, paint_proto_in);

  absl::StatusOr<BrushPaint> paint_out = DecodeBrushPaint(paint_proto_in);
  ASSERT_THAT(paint_out, IsOkAndHolds(BrushPaintEq(paint_in)));

  proto::BrushPaint paint_proto_out;
  EncodeBrushPaint(*paint_out, paint_proto_out);
  EXPECT_THAT(paint_proto_out, EqualsProto(paint_proto_in));
}
FUZZ_TEST(BrushPaintTest, EncodeDecodeValidBrushPaintRoundTrip)
    .WithDomains(SerializableBrushPaint());

}  // namespace
}  // namespace ink

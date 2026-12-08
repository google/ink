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

#include "ink/brush/brush_paint.h"

#include <limits>
#include <string>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/hash/hash_testing.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/time/time.h"
#include "ink/brush/color_function.h"
#include "ink/brush/fuzz_domains.h"
#include "ink/color/color.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/vec.h"

namespace ink {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::StatusIs;
using ::testing::AllOf;
using ::testing::HasSubstr;

static_assert(std::numeric_limits<float>::has_quiet_NaN);
constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
constexpr float kInfinity = std::numeric_limits<float>::infinity();
constexpr absl::string_view kTestTextureId = "test-texture";

TEST(BrushPaintTest, DefaultValues) {
  BrushPaint paint;
  EXPECT_EQ(paint.texture_layers.size(), 0);
  EXPECT_EQ(paint.color_functions.size(), 0);
  EXPECT_EQ(paint.self_overlap, BrushPaint::SelfOverlap::kAny);
}

TEST(BrushPaintTest, TilingTextureSupportsAbslHash) {
  std::string id1 = "foo";
  std::string id2 = "bar";
  EXPECT_TRUE(absl::VerifyTypeImplementsAbslHashCorrectly({
      BrushPaint::TilingTexture{.client_texture_id = id1},
      BrushPaint::TilingTexture{.client_texture_id = id2},
      BrushPaint::TilingTexture{
          .client_texture_id = id1,
          .origin = BrushPaint::TextureOrigin::kFirstStrokeInput},
      BrushPaint::TilingTexture{
          .client_texture_id = id1,
          .size_unit = BrushPaint::TextureSizeUnit::kBrushSize},
      BrushPaint::TilingTexture{.client_texture_id = id1,
                                .wrap_x = BrushPaint::TextureWrap::kMirror},
      BrushPaint::TilingTexture{.client_texture_id = id1,
                                .wrap_y = BrushPaint::TextureWrap::kClamp},
      BrushPaint::TilingTexture{.client_texture_id = id1, .size = {2, 2}},
      BrushPaint::TilingTexture{.client_texture_id = id1, .offset = {1, 1}},
      BrushPaint::TilingTexture{.client_texture_id = id1,
                                .rotation = kHalfTurn},
      BrushPaint::TilingTexture{.client_texture_id = id1,
                                .blend_mode = BrushPaint::BlendMode::kXor},
  }));
}

TEST(BrushPaintTest, StampingTextureSupportsAbslHash) {
  std::string id1 = "foo";
  std::string id2 = "bar";
  EXPECT_TRUE(absl::VerifyTypeImplementsAbslHashCorrectly({
      BrushPaint::StampingTexture{.client_texture_id = id1},
      BrushPaint::StampingTexture{.client_texture_id = id2},
      BrushPaint::StampingTexture{.client_texture_id = id1,
                                  .animation_frames = 2,
                                  .animation_rows = 2,
                                  .animation_columns = 2},
      BrushPaint::StampingTexture{.client_texture_id = id1,
                                  .animation_rows = 2},
      BrushPaint::StampingTexture{.client_texture_id = id1,
                                  .animation_columns = 2},
      BrushPaint::StampingTexture{.client_texture_id = id1,
                                  .animation_duration = absl::Seconds(2)},
      BrushPaint::StampingTexture{
          .client_texture_id = id1,
          .animation_repeat_mode = BrushPaint::AnimationRepeatMode::kReverse},
      BrushPaint::StampingTexture{.client_texture_id = id1,
                                  .blend_mode = BrushPaint::BlendMode::kXor},
  }));
}

TEST(BrushPaintTest, BrushPaintSupportsAbslHash) {
  std::string id1 = "foo";
  std::string id2 = "bar";
  EXPECT_TRUE(absl::VerifyTypeImplementsAbslHashCorrectly({
      BrushPaint{},
      BrushPaint{.texture_layers = {
                     BrushPaint::TilingTexture{.client_texture_id = id1}}},
      BrushPaint{.texture_layers = {
                     BrushPaint::TilingTexture{.client_texture_id = id2}}},
      BrushPaint{.texture_layers = {
                     BrushPaint::TilingTexture{.client_texture_id = id1},
                     BrushPaint::TilingTexture{.client_texture_id = id2}}},
      BrushPaint{.texture_layers = {
                     BrushPaint::StampingTexture{.client_texture_id = id1}}},
      BrushPaint{.color_functions = {{ColorFunction::OpacityMultiplier{0.5}}}},
      BrushPaint{
          .color_functions = {{ColorFunction::ReplaceColor{Color::Red()}}}},
      BrushPaint{
          .texture_layers = {
              BrushPaint::TilingTexture{.client_texture_id = id1}},
          .color_functions = {{ColorFunction::ReplaceColor{Color::Red()}}}},
      BrushPaint{.self_overlap = BrushPaint::SelfOverlap::kAccumulate},
  }));
}

TEST(BrushPaintTest, TilingTextureEqualAndNotEqual) {
  std::string id1 = "foo";
  std::string id2 = "bar";
  BrushPaint::TilingTexture layer = {
      .client_texture_id = id1,
      .origin = BrushPaint::TextureOrigin::kStrokeSpaceOrigin,
      .size_unit = BrushPaint::TextureSizeUnit::kStrokeCoordinates,
      .wrap_x = BrushPaint::TextureWrap::kRepeat,
      .wrap_y = BrushPaint::TextureWrap::kMirror,
      .size = {1, 1},
      .offset = {0, 0},
      .rotation = Angle(),
      .blend_mode = BrushPaint::BlendMode::kModulate,
  };

  BrushPaint::TilingTexture other = layer;
  EXPECT_EQ(layer, other);

  other = layer;
  other.client_texture_id = id2;
  EXPECT_NE(layer, other);

  other = layer;
  other.origin = BrushPaint::TextureOrigin::kFirstStrokeInput;
  EXPECT_NE(layer, other);

  other = layer;
  other.size_unit = BrushPaint::TextureSizeUnit::kBrushSize;
  EXPECT_NE(layer, other);

  other = layer;
  other.wrap_x = BrushPaint::TextureWrap::kMirror;
  EXPECT_NE(layer, other);

  other = layer;
  other.wrap_y = BrushPaint::TextureWrap::kClamp;
  EXPECT_NE(layer, other);

  other = layer;
  other.size = {4, 5};
  EXPECT_NE(layer, other);

  other = layer;
  other.offset = {1, -1};
  EXPECT_NE(layer, other);

  other = layer;
  other.rotation = kHalfTurn;
  EXPECT_NE(layer, other);

  other = layer;
  other.blend_mode = BrushPaint::BlendMode::kXor;
  EXPECT_NE(layer, other);
}

TEST(BrushPaintTest, BrushPaintEqualAndNotEqual) {
  std::string id1 = "foo";
  std::string id2 = "bar";
  BrushPaint paint = {{BrushPaint::TilingTexture{.client_texture_id = id1}}};

  BrushPaint other = paint;
  EXPECT_EQ(paint, other);

  other = paint;
  other.texture_layers[0] = BrushPaint::TilingTexture{.client_texture_id = id2};
  EXPECT_NE(paint, other);

  other = paint;
  other.texture_layers.clear();
  EXPECT_NE(paint, other);

  other = paint;
  other.texture_layers.push_back(
      BrushPaint::TilingTexture{.client_texture_id = id2});
  EXPECT_NE(paint, other);

  other = paint;
  other.self_overlap = BrushPaint::SelfOverlap::kAccumulate;
  EXPECT_NE(paint, other);
}

TEST(BrushPaintTest, StringifyTextureOrigin) {
  EXPECT_EQ(absl::StrCat(BrushPaint::TextureOrigin::kStrokeSpaceOrigin),
            "kStrokeSpaceOrigin");
  EXPECT_EQ(absl::StrCat(BrushPaint::TextureOrigin::kFirstStrokeInput),
            "kFirstStrokeInput");
  EXPECT_EQ(absl::StrCat(BrushPaint::TextureOrigin::kLastStrokeInput),
            "kLastStrokeInput");
  EXPECT_EQ(absl::StrCat(static_cast<BrushPaint::TextureOrigin>(99)),
            "TextureOrigin(99)");
}

TEST(BrushPaintTest, StringifyTextureSizeUnit) {
  EXPECT_EQ(absl::StrCat(BrushPaint::TextureSizeUnit::kBrushSize),
            "kBrushSize");
  EXPECT_EQ(absl::StrCat(BrushPaint::TextureSizeUnit::kStrokeCoordinates),
            "kStrokeCoordinates");
  EXPECT_EQ(absl::StrCat(static_cast<BrushPaint::TextureSizeUnit>(99)),
            "TextureSizeUnit(99)");
}

TEST(BrushPaintTest, StringifyTextureWrap) {
  EXPECT_EQ(absl::StrCat(BrushPaint::TextureWrap::kRepeat), "kRepeat");
  EXPECT_EQ(absl::StrCat(BrushPaint::TextureWrap::kMirror), "kMirror");
  EXPECT_EQ(absl::StrCat(BrushPaint::TextureWrap::kClamp), "kClamp");
  EXPECT_EQ(absl::StrCat(static_cast<BrushPaint::TextureWrap>(99)),
            "TextureWrap(99)");
}

TEST(BrushPaintTest, StringifyBlendMode) {
  EXPECT_EQ(absl::StrCat(BrushPaint::BlendMode::kModulate), "kModulate");
  EXPECT_EQ(absl::StrCat(BrushPaint::BlendMode::kDstIn), "kDstIn");
  EXPECT_EQ(absl::StrCat(BrushPaint::BlendMode::kDstOut), "kDstOut");
  EXPECT_EQ(absl::StrCat(BrushPaint::BlendMode::kSrcAtop), "kSrcAtop");
  EXPECT_EQ(absl::StrCat(BrushPaint::BlendMode::kSrcIn), "kSrcIn");
  EXPECT_EQ(absl::StrCat(BrushPaint::BlendMode::kSrcOver), "kSrcOver");
  EXPECT_EQ(absl::StrCat(BrushPaint::BlendMode::kDstOver), "kDstOver");
  EXPECT_EQ(absl::StrCat(BrushPaint::BlendMode::kSrc), "kSrc");
  EXPECT_EQ(absl::StrCat(BrushPaint::BlendMode::kDst), "kDst");
  EXPECT_EQ(absl::StrCat(BrushPaint::BlendMode::kSrcOut), "kSrcOut");
  EXPECT_EQ(absl::StrCat(BrushPaint::BlendMode::kDstAtop), "kDstAtop");
  EXPECT_EQ(absl::StrCat(BrushPaint::BlendMode::kXor), "kXor");
  EXPECT_EQ(absl::StrCat(static_cast<BrushPaint::BlendMode>(99)),
            "BlendMode(99)");
}

TEST(BrushPaintTest, StringifyAnimationRepeatMode) {
  EXPECT_EQ(absl::StrCat(BrushPaint::AnimationRepeatMode::kRestart),
            "kRestart");
  EXPECT_EQ(absl::StrCat(BrushPaint::AnimationRepeatMode::kReverse),
            "kReverse");
  EXPECT_EQ(absl::StrCat(static_cast<BrushPaint::AnimationRepeatMode>(99)),
            "AnimationRepeatMode(99)");
}

TEST(BrushPaintTest, StringifyTilingTexture) {
  EXPECT_EQ(absl::StrCat(BrushPaint::TilingTexture{}),
            "TilingTexture{client_texture_id=, origin=kStrokeSpaceOrigin, "
            "size_unit=kStrokeCoordinates, wrap_x=kRepeat, wrap_y=kRepeat, "
            "size=<1, 1>, offset=<0, 0>, rotation=0π, blend_mode=kModulate}");
  EXPECT_EQ(absl::StrCat(BrushPaint::TilingTexture{
                .client_texture_id = std::string(kTestTextureId)}),
            "TilingTexture{client_texture_id=test-texture, "
            "origin=kStrokeSpaceOrigin, size_unit=kStrokeCoordinates, "
            "wrap_x=kRepeat, wrap_y=kRepeat, size=<1, 1>, offset=<0, 0>, "
            "rotation=0π, blend_mode=kModulate}");
  EXPECT_EQ(
      absl::StrCat(BrushPaint::TilingTexture{
          .client_texture_id = std::string(kTestTextureId),
          .origin = BrushPaint::TextureOrigin::kFirstStrokeInput,
          .size_unit = BrushPaint::TextureSizeUnit::kBrushSize,
          .wrap_x = BrushPaint::TextureWrap::kMirror,
          .wrap_y = BrushPaint::TextureWrap::kClamp,
          .size = {3, 5},
          .offset = {2, 0.2},
          .rotation = kQuarterTurn,
          .blend_mode = BrushPaint::BlendMode::kDstIn}),
      "TilingTexture{client_texture_id=test-texture, origin=kFirstStrokeInput, "
      "size_unit=kBrushSize, wrap_x=kMirror, wrap_y=kClamp, size=<3, 5>, "
      "offset=<2, 0.2>, rotation=0.5π, blend_mode=kDstIn}");
  EXPECT_EQ(absl::StrCat(BrushPaint::TilingTexture{
                .client_texture_id = std::string(kTestTextureId),
                .origin = BrushPaint::TextureOrigin::kLastStrokeInput,
                .size_unit = BrushPaint::TextureSizeUnit::kBrushSize,
                .wrap_x = BrushPaint::TextureWrap::kClamp,
                .wrap_y = BrushPaint::TextureWrap::kMirror,
                .size = {3, 5},
                .offset = {2, 0.2},
                .rotation = kQuarterTurn,
                .blend_mode = BrushPaint::BlendMode::kSrcAtop}),
            "TilingTexture{client_texture_id=test-texture, "
            "origin=kLastStrokeInput, size_unit=kBrushSize, "
            "wrap_x=kClamp, wrap_y=kMirror, size=<3, 5>, offset=<2, 0.2>, "
            "rotation=0.5π, blend_mode=kSrcAtop}");
}

TEST(BrushPaintTest, StringifyStampingTexture) {
  EXPECT_EQ(absl::StrCat(BrushPaint::StampingTexture{}),
            "StampingTexture{client_texture_id=, animation_frames=1, "
            "animation_rows=1, animation_columns=1, animation_duration=1s, "
            "animation_repeat_mode=kRestart, blend_mode=kModulate}");
  EXPECT_EQ(absl::StrCat(BrushPaint::StampingTexture{
                .client_texture_id = std::string(kTestTextureId)}),
            "StampingTexture{client_texture_id=test-texture, "
            "animation_frames=1, animation_rows=1, animation_columns=1, "
            "animation_duration=1s, animation_repeat_mode=kRestart, "
            "blend_mode=kModulate}");
  EXPECT_EQ(
      absl::StrCat(BrushPaint::StampingTexture{
          .client_texture_id = std::string(kTestTextureId),
          .animation_frames = 2,
          .animation_rows = 3,
          .animation_columns = 4,
          .animation_duration = absl::Seconds(5),
          .animation_repeat_mode = BrushPaint::AnimationRepeatMode::kReverse,
          .blend_mode = BrushPaint::BlendMode::kDstIn}),
      "StampingTexture{client_texture_id=test-texture, "
      "animation_frames=2, animation_rows=3, animation_columns=4, "
      "animation_duration=5s, animation_repeat_mode=kReverse, "
      "blend_mode=kDstIn}");
  EXPECT_EQ(
      absl::StrCat(BrushPaint::StampingTexture{
          .client_texture_id = std::string(kTestTextureId),
          .animation_frames = 2,
          .animation_rows = 3,
          .animation_columns = 4,
          .animation_duration = absl::Seconds(5),
          .animation_repeat_mode = BrushPaint::AnimationRepeatMode::kReverse,
          .blend_mode = BrushPaint::BlendMode::kSrcAtop}),
      "StampingTexture{client_texture_id=test-texture, "
      "animation_frames=2, animation_rows=3, animation_columns=4, "
      "animation_duration=5s, animation_repeat_mode=kReverse, "
      "blend_mode=kSrcAtop}");
}

TEST(BrushPaintTest, StringifyBrushPaint) {
  EXPECT_EQ(absl::StrCat(BrushPaint{}), "BrushPaint{self_overlap=kAny}");
  EXPECT_EQ(absl::StrCat(BrushPaint{
                .texture_layers = {BrushPaint::TilingTexture{
                    .client_texture_id = std::string(kTestTextureId)}}}),
            "BrushPaint{texture_layers={TilingTexture{client_texture_id=test-"
            "texture, origin=kStrokeSpaceOrigin, size_unit=kStrokeCoordinates, "
            "wrap_x=kRepeat, wrap_y=kRepeat, size=<1, 1>, offset=<0, 0>, "
            "rotation=0π, blend_mode=kModulate}}, self_overlap=kAny}");
  EXPECT_EQ(
      absl::StrCat(
          BrushPaint{.texture_layers = {BrushPaint::StampingTexture{
                         .client_texture_id = std::string(kTestTextureId)}}}),
      "BrushPaint{texture_layers={StampingTexture{client_texture_id=test-"
      "texture, animation_frames=1, animation_rows=1, animation_columns=1, "
      "animation_duration=1s, animation_repeat_mode=kRestart, "
      "blend_mode=kModulate}}, self_overlap=kAny}");
  EXPECT_EQ(
      absl::StrCat(BrushPaint{
          .texture_layers = {
              BrushPaint::TilingTexture{
                  .client_texture_id = std::string(kTestTextureId),
                  .size_unit = BrushPaint::TextureSizeUnit::kBrushSize,
                  .size = {3, 5},
                  .offset = {2, 0.2},
                  .rotation = kQuarterTurn,
                  .blend_mode = BrushPaint::BlendMode::kSrcIn},
              BrushPaint::TilingTexture{
                  .client_texture_id = std::string(kTestTextureId),
                  .size_unit = BrushPaint::TextureSizeUnit::kStrokeCoordinates,
                  .size = {1, 4},
                  .blend_mode = BrushPaint::BlendMode::kDstIn}}}),
      "BrushPaint{texture_layers={"
      "TilingTexture{client_texture_id=test-texture, "
      "origin=kStrokeSpaceOrigin, size_unit=kBrushSize, "
      "wrap_x=kRepeat, wrap_y=kRepeat, size=<3, 5>, offset=<2, 0.2>, "
      "rotation=0.5π, blend_mode=kSrcIn}, "
      "TilingTexture{client_texture_id=test-texture, "
      "origin=kStrokeSpaceOrigin, size_unit=kStrokeCoordinates, "
      "wrap_x=kRepeat, wrap_y=kRepeat, size=<1, 4>, offset=<0, 0>, "
      "rotation=0π, blend_mode=kDstIn}}, self_overlap=kAny}");
  EXPECT_EQ(absl::StrCat(
                BrushPaint{.self_overlap = BrushPaint::SelfOverlap::kDiscard}),
            "BrushPaint{self_overlap=kDiscard}");
  EXPECT_EQ(absl::StrCat(BrushPaint{
                .color_functions = {{ColorFunction::OpacityMultiplier{0.5}}}}),
            "BrushPaint{color_functions={OpacityMultiplier{0.5}}, "
            "self_overlap=kAny}");
  EXPECT_EQ(absl::StrCat(BrushPaint{
                .texture_layers = {BrushPaint::TilingTexture{
                    .client_texture_id = std::string(kTestTextureId)}},
                .color_functions = {{ColorFunction::OpacityMultiplier{0.5}}}}),
            "BrushPaint{texture_layers={TilingTexture{client_texture_id=test-"
            "texture, origin=kStrokeSpaceOrigin, size_unit=kStrokeCoordinates, "
            "wrap_x=kRepeat, wrap_y=kRepeat, size=<1, 1>, offset=<0, 0>, "
            "rotation=0π, blend_mode=kModulate}}, "
            "color_functions={OpacityMultiplier{0.5}}, self_overlap=kAny}");
}

TEST(BrushPaintTest, InvalidTextureLayerRotation) {
  EXPECT_THAT(brush_internal::ValidateBrushPaint(BrushPaint{
                  .texture_layers = {BrushPaint::TilingTexture{
                      .client_texture_id = std::string(kTestTextureId),
                      .rotation = Angle::Radians(kInfinity)}}}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("rotation` must be finite")));
  EXPECT_THAT(brush_internal::ValidateBrushPaint(BrushPaint{
                  .texture_layers = {BrushPaint::TilingTexture{
                      .client_texture_id = std::string(kTestTextureId),
                      .rotation = Angle::Radians(kNan)}}}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("rotation` must be finite")));
}

TEST(BrushPaintTest, InvalidTextureLayerBlendMode) {
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(BrushPaint::TilingTexture{
          .client_texture_id = std::string(kTestTextureId),
          .blend_mode = static_cast<BrushPaint::BlendMode>(123)}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("blend_mode` holds non-enumerator value")));
  EXPECT_THAT(brush_internal::ValidateBrushPaintTextureLayer(
                  BrushPaint::StampingTexture{
                      .client_texture_id = std::string(kTestTextureId),
                      .blend_mode = static_cast<BrushPaint::BlendMode>(123)}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("blend_mode` holds non-enumerator value")));
}

TEST(BrushPaintTest, InvalidTextureLayerTextureWrap) {
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(BrushPaint::TilingTexture{
          .client_texture_id = std::string(kTestTextureId),
          .wrap_x = static_cast<BrushPaint::TextureWrap>(123)}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("wrap_x` holds non-enumerator value")));
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(BrushPaint::TilingTexture{
          .client_texture_id = std::string(kTestTextureId),
          .wrap_y = static_cast<BrushPaint::TextureWrap>(123)}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("wrap_y` holds non-enumerator value")));
}

TEST(BrushPaintTest, InvalidTextureLayerAnimationFrames) {
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_frames = -1}),
      StatusIs(
          absl::StatusCode::kInvalidArgument,
          HasSubstr("animation_frames` must be in the interval [1, 2^24]")));
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_frames = 0}),
      StatusIs(
          absl::StatusCode::kInvalidArgument,
          HasSubstr("animation_frames` must be in the interval [1, 2^24]")));
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_frames = (1 << 24) + 1}),
      StatusIs(
          absl::StatusCode::kInvalidArgument,
          HasSubstr("animation_frames` must be in the interval [1, 2^24]")));
}

TEST(BrushPaintTest, InvalidTextureLayerAnimationGridDimensions) {
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_rows = -1}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("animation_rows` must be in the interval [1, 2^12]")));
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_rows = 0}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("animation_rows` must be in the interval [1, 2^12]")));
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_rows = (1 << 12) + 1}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("animation_rows` must be in the interval [1, 2^12]")));
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_columns = -1}),
      StatusIs(
          absl::StatusCode::kInvalidArgument,
          HasSubstr("animation_columns` must be in the interval [1, 2^12]")));
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_columns = 0}),
      StatusIs(
          absl::StatusCode::kInvalidArgument,
          HasSubstr("animation_columns` must be in the interval [1, 2^12]")));
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_columns = (1 << 12) + 1}),
      StatusIs(
          absl::StatusCode::kInvalidArgument,
          HasSubstr("animation_columns` must be in the interval [1, 2^12]")));
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_frames = 7,
              .animation_rows = 2,
              .animation_columns = 3}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr(
                   "animation_frames` must be less than or equal to "
                   "the product of `animation_rows` and `animation_columns`")));
}

TEST(BrushPaintTest, InvalidTextureLayerAnimationDuration) {
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_duration = absl::Seconds(-1)}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("animation_duration` must be a whole number of "
                         "milliseconds in the interval [0, 2^24]")));
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_duration = absl::InfiniteDuration()}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("animation_duration` must be a whole number of "
                         "milliseconds in the interval [0, 2^24]")));
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_duration = absl::Milliseconds(1.5)}),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("animation_duration` must be a whole number of "
                         "milliseconds in the interval [0, 2^24]")));
}

TEST(BrushPaintTest, InvalidTextureLayerAnimationRepeatMode) {
  EXPECT_THAT(
      brush_internal::ValidateBrushPaintTextureLayer(
          BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId),
              .animation_repeat_mode =
                  static_cast<BrushPaint::AnimationRepeatMode>(99)}),
      StatusIs(
          absl::StatusCode::kInvalidArgument,
          HasSubstr("animation_repeat_mode` holds non-enumerator value 99")));
}

TEST(BrushPaintTest, InvalidColorFunction) {
  EXPECT_THAT(brush_internal::ValidateBrushPaint(BrushPaint{
                  .color_functions = {{ColorFunction::OpacityMultiplier{-1}}}}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("OpacityMultiplier")));
}

TEST(BrushPaintTest, MismatchedTextureMappings) {
  EXPECT_THAT(brush_internal::ValidateBrushPaint(BrushPaint{
                  {BrushPaint::TilingTexture{.client_texture_id =
                                                 std::string(kTestTextureId)},
                   BrushPaint::StampingTexture{
                       .client_texture_id = std::string(kTestTextureId)}}}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       AllOf(HasSubstr("must use the same mapping mode"),
                             HasSubstr("BrushCoat"))));
  EXPECT_THAT(brush_internal::ValidateBrushPaint(BrushPaint{
                  {BrushPaint::StampingTexture{.client_texture_id =
                                                   std::string(kTestTextureId)},
                   BrushPaint::TilingTexture{
                       .client_texture_id = std::string(kTestTextureId)}}}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       AllOf(HasSubstr("must use the same mapping mode"),
                             HasSubstr("BrushCoat"))));
}

TEST(BrushPaintTest, MismatchedAnimationFrames) {
  EXPECT_THAT(brush_internal::ValidateBrushPaint(BrushPaint{
                  {BrushPaint::StampingTexture{
                       .client_texture_id = std::string(kTestTextureId),
                       .animation_frames = 12,
                       .animation_rows = 3,
                       .animation_columns = 4},
                   BrushPaint::StampingTexture{
                       .client_texture_id = std::string(kTestTextureId),
                       .animation_frames = 8,
                       .animation_rows = 3,
                       .animation_columns = 4}}}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("animation_frames` must be the same")));
}

TEST(BrushPaintTest, MismatchedAnimationRows) {
  EXPECT_THAT(brush_internal::ValidateBrushPaint(BrushPaint{
                  {BrushPaint::StampingTexture{
                       .client_texture_id = std::string(kTestTextureId),
                       .animation_rows = 12},
                   BrushPaint::StampingTexture{
                       .client_texture_id = std::string(kTestTextureId),
                       .animation_rows = 8}}}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("animation_rows` must be the same")));
}

TEST(BrushPaintTest, MismatchedAnimationColumns) {
  EXPECT_THAT(brush_internal::ValidateBrushPaint(BrushPaint{
                  {BrushPaint::StampingTexture{
                       .client_texture_id = std::string(kTestTextureId),
                       .animation_columns = 12},
                   BrushPaint::StampingTexture{
                       .client_texture_id = std::string(kTestTextureId),
                       .animation_columns = 8}}}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("animation_columns` must be the same")));
}

TEST(BrushPaintTest, MismatchedAnimationDuration) {
  EXPECT_THAT(brush_internal::ValidateBrushPaint(BrushPaint{
                  {BrushPaint::StampingTexture{
                       .client_texture_id = std::string(kTestTextureId),
                       .animation_duration = absl::Seconds(12)},
                   BrushPaint::StampingTexture{
                       .client_texture_id = std::string(kTestTextureId),
                       .animation_duration = absl::Seconds(8)}}}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("animation_duration` must be the same")));
}

TEST(BrushPaintTest, MismatchedAnimationRepeatMode) {
  EXPECT_THAT(brush_internal::ValidateBrushPaint(BrushPaint{
                  {BrushPaint::StampingTexture{
                       .client_texture_id = std::string(kTestTextureId),
                       .animation_repeat_mode =
                           BrushPaint::AnimationRepeatMode::kRestart},
                   BrushPaint::StampingTexture{
                       .client_texture_id = std::string(kTestTextureId),
                       .animation_repeat_mode =
                           BrushPaint::AnimationRepeatMode::kReverse}}}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("animation_repeat_mode` must be the same")));
}

TEST(BrushPaintTest, TooManyTextureLayers) {
  EXPECT_THAT(
      brush_internal::ValidateBrushPaint(
          BrushPaint{std::vector<BrushPaint::TextureLayer>(
              BrushPaint::MaxTextureLayers() + 1,
              BrushPaint::TilingTexture{.client_texture_id =
                                            std::string(kTestTextureId)})}),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("at most")));
}

TEST(BrushPaintTest, InvalidSelfOverlap) {
  EXPECT_THAT(brush_internal::ValidateBrushPaint(BrushPaint{
                  .self_overlap = static_cast<BrushPaint::SelfOverlap>(123)}),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("`BrushPaint::self_overlap` "
                                 "holds non-enumerator value")));
}

TEST(BrushPaintTest, IsCompatibleWithMeshFormat) {
  absl::StatusOr<MeshFormat> position_only =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(position_only, IsOk());

  absl::StatusOr<MeshFormat> with_surface_uv =
      MeshFormat::Create({{MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kPosition},
                          {MeshFormat::AttributeType::kFloat2PackedInOneFloat,
                           MeshFormat::AttributeId::kSurfaceUv}},
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked);
  ASSERT_THAT(with_surface_uv, IsOk());

  const BrushPaint empty_paint;
  EXPECT_TRUE(
      brush_internal::IsCompatibleWithMeshFormat(empty_paint, *position_only));
  EXPECT_TRUE(brush_internal::IsCompatibleWithMeshFormat(empty_paint,
                                                         *with_surface_uv));

  const BrushPaint tiling_only = {
      .texture_layers = {BrushPaint::TilingTexture{
          .client_texture_id = std::string(kTestTextureId)}}};
  EXPECT_TRUE(
      brush_internal::IsCompatibleWithMeshFormat(tiling_only, *position_only));
  EXPECT_TRUE(brush_internal::IsCompatibleWithMeshFormat(tiling_only,
                                                         *with_surface_uv));

  const BrushPaint stamping_only = {
      .texture_layers = {BrushPaint::StampingTexture{
          .client_texture_id = std::string(kTestTextureId)}}};
  EXPECT_FALSE(brush_internal::IsCompatibleWithMeshFormat(stamping_only,
                                                          *position_only));
  EXPECT_TRUE(brush_internal::IsCompatibleWithMeshFormat(stamping_only,
                                                         *with_surface_uv));

  const BrushPaint tiling_and_stamping = {
      .texture_layers = {
          BrushPaint::TilingTexture{.client_texture_id =
                                        std::string(kTestTextureId)},
          BrushPaint::StampingTexture{.client_texture_id =
                                          std::string(kTestTextureId)}}};
  EXPECT_FALSE(brush_internal::IsCompatibleWithMeshFormat(tiling_and_stamping,
                                                          *position_only));
  EXPECT_TRUE(brush_internal::IsCompatibleWithMeshFormat(tiling_and_stamping,
                                                         *with_surface_uv));
}

void CanValidateAnyValidBrushPaint(const BrushPaint& paint) {
  EXPECT_THAT(brush_internal::ValidateBrushPaint(paint), IsOk());
}
FUZZ_TEST(BrushPaintTest, CanValidateAnyValidBrushPaint)
    .WithDomains(ValidBrushPaint());

}  // namespace
}  // namespace ink

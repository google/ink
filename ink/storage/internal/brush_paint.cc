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

#include "ink/storage/internal/brush_paint.h"

#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "absl/functional/function_ref.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/time/time.h"
#include "ink/brush/brush_paint.h"
#include "ink/brush/color_function.h"
#include "ink/brush/version.h"
#include "ink/geometry/angle.h"
#include "ink/storage/internal/color_function.h"
#include "ink/storage/proto/brush_family.pb.h"

namespace ink::storage_internal {
namespace {

constexpr Version kNewTextureLayerEncodingMinVersion = Version::k2();

proto::BrushPaint::TextureLayer::Origin EncodeBrushPaintTextureOrigin(
    BrushPaint::TextureOrigin origin) {
  switch (origin) {
    case BrushPaint::TextureOrigin::kStrokeSpaceOrigin:
      return proto::BrushPaint::TextureLayer::ORIGIN_STROKE_SPACE_ORIGIN;
    case BrushPaint::TextureOrigin::kFirstStrokeInput:
      return proto::BrushPaint::TextureLayer::ORIGIN_FIRST_STROKE_INPUT;
    case BrushPaint::TextureOrigin::kLastStrokeInput:
      return proto::BrushPaint::TextureLayer::ORIGIN_LAST_STROKE_INPUT;
  }
  return proto::BrushPaint::TextureLayer::ORIGIN_UNSPECIFIED;
}

absl::StatusOr<BrushPaint::TextureOrigin> DecodeBrushPaintTextureOrigin(
    proto::BrushPaint::TextureLayer::Origin origin_proto) {
  switch (origin_proto) {
    case proto::BrushPaint::TextureLayer::ORIGIN_STROKE_SPACE_ORIGIN:
      return BrushPaint::TextureOrigin::kStrokeSpaceOrigin;
    case proto::BrushPaint::TextureLayer::ORIGIN_FIRST_STROKE_INPUT:
      return BrushPaint::TextureOrigin::kFirstStrokeInput;
    case proto::BrushPaint::TextureLayer::ORIGIN_LAST_STROKE_INPUT:
      return BrushPaint::TextureOrigin::kLastStrokeInput;
    default:
      return absl::InvalidArgumentError(absl::StrCat(
          "invalid ink.proto.BrushPaint.TextureLayer.origin value: ",
          origin_proto));
  }
}

proto::BrushPaint::TextureLayer::SizeUnit EncodeBrushPaintSizeUnit(
    BrushPaint::TextureSizeUnit size_unit) {
  switch (size_unit) {
    case BrushPaint::TextureSizeUnit::kBrushSize:
      return proto::BrushPaint::TextureLayer::SIZE_UNIT_BRUSH_SIZE;
    case BrushPaint::TextureSizeUnit::kStrokeCoordinates:
      return proto::BrushPaint::TextureLayer::SIZE_UNIT_STROKE_COORDINATES;
  }
  return proto::BrushPaint::TextureLayer::SIZE_UNIT_UNSPECIFIED;
}

absl::StatusOr<BrushPaint::TextureSizeUnit> DecodeBrushPaintSizeUnit(
    proto::BrushPaint::TextureLayer::SizeUnit size_unit_proto) {
  switch (size_unit_proto) {
    case proto::BrushPaint::TextureLayer::SIZE_UNIT_BRUSH_SIZE:
      return BrushPaint::TextureSizeUnit::kBrushSize;
    case proto::BrushPaint::TextureLayer::SIZE_UNIT_STROKE_COORDINATES:
      return BrushPaint::TextureSizeUnit::kStrokeCoordinates;
    case proto::BrushPaint::TextureLayer::SIZE_UNIT_UNSPECIFIED:
    default:
      return absl::InvalidArgumentError(absl::StrCat(
          "invalid ink.proto.BrushPaint.TextureLayer.size_unit value: ",
          size_unit_proto));
  }
}

proto::BrushPaint::TextureLayer::Wrap EncodeBrushPaintWrap(
    BrushPaint::TextureWrap wrap) {
  switch (wrap) {
    case BrushPaint::TextureWrap::kRepeat:
      return proto::BrushPaint::TextureLayer::WRAP_REPEAT;
    case BrushPaint::TextureWrap::kMirror:
      return proto::BrushPaint::TextureLayer::WRAP_MIRROR;
    case BrushPaint::TextureWrap::kClamp:
      return proto::BrushPaint::TextureLayer::WRAP_CLAMP;
  }
  return proto::BrushPaint::TextureLayer::WRAP_UNSPECIFIED;
}

absl::StatusOr<BrushPaint::TextureWrap> DecodeBrushPaintWrap(
    proto::BrushPaint::TextureLayer::Wrap wrap_proto) {
  switch (wrap_proto) {
    case proto::BrushPaint::TextureLayer::WRAP_REPEAT:
      return BrushPaint::TextureWrap::kRepeat;
    case proto::BrushPaint::TextureLayer::WRAP_MIRROR:
      return BrushPaint::TextureWrap::kMirror;
    case proto::BrushPaint::TextureLayer::WRAP_CLAMP:
      return BrushPaint::TextureWrap::kClamp;
    case proto::BrushPaint::TextureLayer::WRAP_UNSPECIFIED:
    default:
      return absl::InvalidArgumentError(
          absl::StrCat("invalid ink.proto.BrushPaint.TextureLayer.wrap value: ",
                       wrap_proto));
  }
}

proto::BrushPaint::TextureLayer::BlendMode EncodeBrushPaintBlendMode(
    BrushPaint::BlendMode blend_mode) {
  switch (blend_mode) {
    case BrushPaint::BlendMode::kModulate:
      return proto::BrushPaint::TextureLayer::BLEND_MODE_MODULATE;
    case BrushPaint::BlendMode::kDstIn:
      return proto::BrushPaint::TextureLayer::BLEND_MODE_DST_IN;
    case BrushPaint::BlendMode::kDstOut:
      return proto::BrushPaint::TextureLayer::BLEND_MODE_DST_OUT;
    case BrushPaint::BlendMode::kSrcAtop:
      return proto::BrushPaint::TextureLayer::BLEND_MODE_SRC_ATOP;
    case BrushPaint::BlendMode::kSrcIn:
      return proto::BrushPaint::TextureLayer::BLEND_MODE_SRC_IN;
    case BrushPaint::BlendMode::kSrcOver:
      return proto::BrushPaint::TextureLayer::BLEND_MODE_SRC_OVER;
    case BrushPaint::BlendMode::kDstOver:
      return proto::BrushPaint::TextureLayer::BLEND_MODE_DST_OVER;
    case BrushPaint::BlendMode::kSrc:
      return proto::BrushPaint::TextureLayer::BLEND_MODE_SRC;
    case BrushPaint::BlendMode::kDst:
      return proto::BrushPaint::TextureLayer::BLEND_MODE_DST;
    case BrushPaint::BlendMode::kSrcOut:
      return proto::BrushPaint::TextureLayer::BLEND_MODE_SRC_OUT;
    case BrushPaint::BlendMode::kDstAtop:
      return proto::BrushPaint::TextureLayer::BLEND_MODE_DST_ATOP;
    case BrushPaint::BlendMode::kXor:
      return proto::BrushPaint::TextureLayer::BLEND_MODE_XOR;
  }
  return proto::BrushPaint::TextureLayer::BLEND_MODE_UNSPECIFIED;
}

absl::StatusOr<BrushPaint::BlendMode> DecodeBrushPaintBlendMode(
    proto::BrushPaint::TextureLayer::BlendMode blend_mode_proto) {
  switch (blend_mode_proto) {
    case proto::BrushPaint::TextureLayer::BLEND_MODE_MODULATE:
      return BrushPaint::BlendMode::kModulate;
    case proto::BrushPaint::TextureLayer::BLEND_MODE_DST_IN:
      return BrushPaint::BlendMode::kDstIn;
    case proto::BrushPaint::TextureLayer::BLEND_MODE_DST_OUT:
      return BrushPaint::BlendMode::kDstOut;
    case proto::BrushPaint::TextureLayer::BLEND_MODE_SRC_ATOP:
      return BrushPaint::BlendMode::kSrcAtop;
    case proto::BrushPaint::TextureLayer::BLEND_MODE_SRC_IN:
      return BrushPaint::BlendMode::kSrcIn;
    case proto::BrushPaint::TextureLayer::BLEND_MODE_SRC_OVER:
      return BrushPaint::BlendMode::kSrcOver;
    case proto::BrushPaint::TextureLayer::BLEND_MODE_DST_OVER:
      return BrushPaint::BlendMode::kDstOver;
    case proto::BrushPaint::TextureLayer::BLEND_MODE_SRC:
      return BrushPaint::BlendMode::kSrc;
    case proto::BrushPaint::TextureLayer::BLEND_MODE_DST:
      return BrushPaint::BlendMode::kDst;
    case proto::BrushPaint::TextureLayer::BLEND_MODE_SRC_OUT:
      return BrushPaint::BlendMode::kSrcOut;
    case proto::BrushPaint::TextureLayer::BLEND_MODE_DST_ATOP:
      return BrushPaint::BlendMode::kDstAtop;
    case proto::BrushPaint::TextureLayer::BLEND_MODE_XOR:
      return BrushPaint::BlendMode::kXor;
    case proto::BrushPaint::TextureLayer::BLEND_MODE_UNSPECIFIED:
    default:
      return absl::InvalidArgumentError(absl::StrCat(
          "invalid ink.proto.BrushPaint.TextureLayer.blend_mode value: ",
          blend_mode_proto));
  }
}

proto::BrushPaint::TextureLayer::AnimationRepeatMode
EncodeBrushPaintAnimationRepeatMode(
    BrushPaint::AnimationRepeatMode animation_repeat_mode) {
  switch (animation_repeat_mode) {
    case BrushPaint::AnimationRepeatMode::kRestart:
      return proto::BrushPaint::TextureLayer::ANIMATION_REPEAT_RESTART;
    case BrushPaint::AnimationRepeatMode::kReverse:
      return proto::BrushPaint::TextureLayer::ANIMATION_REPEAT_REVERSE;
  }
  return proto::BrushPaint::TextureLayer::ANIMATION_REPEAT_UNSPECIFIED;
}

absl::StatusOr<BrushPaint::AnimationRepeatMode>
DecodeBrushPaintAnimationRepeatMode(
    proto::BrushPaint::TextureLayer::AnimationRepeatMode
        animation_repeat_mode_proto) {
  switch (animation_repeat_mode_proto) {
    case proto::BrushPaint::TextureLayer::ANIMATION_REPEAT_RESTART:
      return BrushPaint::AnimationRepeatMode::kRestart;
    case proto::BrushPaint::TextureLayer::ANIMATION_REPEAT_REVERSE:
      return BrushPaint::AnimationRepeatMode::kReverse;
    case proto::BrushPaint::TextureLayer::ANIMATION_REPEAT_UNSPECIFIED:
    default:
      return absl::InvalidArgumentError(absl::StrCat(
          "invalid ink.proto.BrushPaint.AnimationRepeatMode value: ",
          animation_repeat_mode_proto));
  }
}

void EncodeBrushPaintTexture(Version version,
                             const BrushPaint::TilingTexture& layer,
                             absl::string_view encoded_texture_id,
                             proto::BrushPaint::TextureLayer& layer_proto_out) {
  layer_proto_out.Clear();
  if (version < kNewTextureLayerEncodingMinVersion) {
    layer_proto_out.set_mapping(
        proto::BrushPaint::TextureLayer::MAPPING_TILING);
    layer_proto_out.set_client_texture_id(encoded_texture_id);
    layer_proto_out.set_size_unit(EncodeBrushPaintSizeUnit(layer.size_unit));
    layer_proto_out.set_wrap_x(EncodeBrushPaintWrap(layer.wrap_x));
    layer_proto_out.set_wrap_y(EncodeBrushPaintWrap(layer.wrap_y));
    layer_proto_out.set_size_x(layer.size.x);
    layer_proto_out.set_size_y(layer.size.y);
    layer_proto_out.set_origin(EncodeBrushPaintTextureOrigin(layer.origin));
    layer_proto_out.set_offset_x(layer.offset.x);
    layer_proto_out.set_offset_y(layer.offset.y);
    layer_proto_out.set_rotation_in_radians(layer.rotation.ValueInRadians());
  } else {
    proto::BrushPaint::TilingTexture* tiling_proto =
        layer_proto_out.mutable_tiling_texture();
    tiling_proto->set_client_texture_id(encoded_texture_id);
    tiling_proto->set_size_unit(EncodeBrushPaintSizeUnit(layer.size_unit));
    tiling_proto->set_wrap_x(EncodeBrushPaintWrap(layer.wrap_x));
    tiling_proto->set_wrap_y(EncodeBrushPaintWrap(layer.wrap_y));
    tiling_proto->set_size_x(layer.size.x);
    tiling_proto->set_size_y(layer.size.y);
    tiling_proto->set_origin(EncodeBrushPaintTextureOrigin(layer.origin));
    tiling_proto->set_offset_x(layer.offset.x);
    tiling_proto->set_offset_y(layer.offset.y);
    tiling_proto->set_rotation_in_radians(layer.rotation.ValueInRadians());
  }
  layer_proto_out.set_blend_mode(EncodeBrushPaintBlendMode(layer.blend_mode));
}

void EncodeBrushPaintTexture(Version version,
                             const BrushPaint::StampingTexture& layer,
                             absl::string_view encoded_texture_id,
                             proto::BrushPaint::TextureLayer& layer_proto_out) {
  layer_proto_out.Clear();
  if (version < kNewTextureLayerEncodingMinVersion) {
    layer_proto_out.set_mapping(
        proto::BrushPaint::TextureLayer::MAPPING_STAMPING);
    layer_proto_out.set_client_texture_id(encoded_texture_id);
    // No need to encode the texture layer's animation parameters; if any were
    // set to non-default values, then we wouldn't be using the legacy encoding,
    // because the required brush version would be greater than or equal to
    // kNewTextureLayerEncodingMinVersion.
  } else {
    proto::BrushPaint::StampingTexture* stamping_proto =
        layer_proto_out.mutable_stamping_texture();
    stamping_proto->set_client_texture_id(encoded_texture_id);
    // LINT.IfChange(animation_defaults)
    if (layer.animation_frames != 1) {
      stamping_proto->set_animation_frames(layer.animation_frames);
    }
    if (layer.animation_rows != 1) {
      stamping_proto->set_animation_rows(layer.animation_rows);
    }
    if (layer.animation_columns != 1) {
      stamping_proto->set_animation_columns(layer.animation_columns);
    }
    if (layer.animation_duration != absl::Milliseconds(1000)) {
      stamping_proto->set_animation_duration_ms(
          absl::ToInt64Milliseconds(layer.animation_duration));
    }
    // LINT.ThenChange(
    //   ../../brush/brush_paint.cc:animation_defaults,
    //   ../proto/brush_family.proto:animation_defaults
    // )
    if (layer.animation_repeat_mode !=
        BrushPaint::AnimationRepeatMode::kRestart) {
      stamping_proto->set_animation_repeat_mode(
          EncodeBrushPaintAnimationRepeatMode(layer.animation_repeat_mode));
    }
  }
  layer_proto_out.set_blend_mode(EncodeBrushPaintBlendMode(layer.blend_mode));
}

void EncodeBrushPaintTextureLayerAtVersion(
    Version version, const BrushPaint::TextureLayer& layer,
    absl::FunctionRef<std::string(absl::string_view)> get_encoded_texture_id,
    proto::BrushPaint::TextureLayer& layer_proto_out) {
  std::visit(
      [version, &get_encoded_texture_id,
       &layer_proto_out](const auto& texture) {
        EncodeBrushPaintTexture(
            version, texture, get_encoded_texture_id(texture.client_texture_id),
            layer_proto_out);
      },
      layer);
}

absl::StatusOr<BrushPaint::TextureLayer> DecodeBrushPaintTilingTextureLegacy(
    const proto::BrushPaint::TextureLayer& layer_proto,
    absl::FunctionRef<absl::StatusOr<std::string>(absl::string_view)>
        get_client_texture_id) {
  ABSL_ASSIGN_OR_RETURN(BrushPaint::TextureOrigin origin,
                        DecodeBrushPaintTextureOrigin(layer_proto.origin()));
  ABSL_ASSIGN_OR_RETURN(BrushPaint::TextureSizeUnit size_unit,
                        DecodeBrushPaintSizeUnit(layer_proto.size_unit()));
  ABSL_ASSIGN_OR_RETURN(BrushPaint::TextureWrap wrap_x,
                        DecodeBrushPaintWrap(layer_proto.wrap_x()));
  ABSL_ASSIGN_OR_RETURN(BrushPaint::TextureWrap wrap_y,
                        DecodeBrushPaintWrap(layer_proto.wrap_y()));
  ABSL_ASSIGN_OR_RETURN(BrushPaint::BlendMode blend_mode,
                        DecodeBrushPaintBlendMode(layer_proto.blend_mode()));

  ABSL_ASSIGN_OR_RETURN(std::string client_texture_id,
                        get_client_texture_id(layer_proto.client_texture_id()));

  BrushPaint::TextureLayer texture_layer = {BrushPaint::TilingTexture{
      .client_texture_id = client_texture_id,
      .origin = origin,
      .size_unit = size_unit,
      .wrap_x = wrap_x,
      .wrap_y = wrap_y,
      .size = {layer_proto.size_x(), layer_proto.size_y()},
      .offset = {layer_proto.offset_x(), layer_proto.offset_y()},
      .rotation = Angle::Radians(layer_proto.rotation_in_radians()),
      .blend_mode = blend_mode,
  }};
  ABSL_RETURN_IF_ERROR(
      brush_internal::ValidateBrushPaintTextureLayer(texture_layer));
  return texture_layer;
}

absl::StatusOr<BrushPaint::TextureLayer> DecodeBrushPaintTilingTexture(
    const proto::BrushPaint::TilingTexture& tiling_proto,
    proto::BrushPaint::TextureLayer::BlendMode blend_mode_proto,
    absl::FunctionRef<absl::StatusOr<std::string>(absl::string_view)>
        get_client_texture_id) {
  ABSL_ASSIGN_OR_RETURN(BrushPaint::TextureOrigin origin,
                        DecodeBrushPaintTextureOrigin(tiling_proto.origin()));
  ABSL_ASSIGN_OR_RETURN(BrushPaint::TextureSizeUnit size_unit,
                        DecodeBrushPaintSizeUnit(tiling_proto.size_unit()));
  ABSL_ASSIGN_OR_RETURN(BrushPaint::TextureWrap wrap_x,
                        DecodeBrushPaintWrap(tiling_proto.wrap_x()));
  ABSL_ASSIGN_OR_RETURN(BrushPaint::TextureWrap wrap_y,
                        DecodeBrushPaintWrap(tiling_proto.wrap_y()));
  ABSL_ASSIGN_OR_RETURN(BrushPaint::BlendMode blend_mode,
                        DecodeBrushPaintBlendMode(blend_mode_proto));

  ABSL_ASSIGN_OR_RETURN(
      std::string client_texture_id,
      get_client_texture_id(tiling_proto.client_texture_id()));

  BrushPaint::TextureLayer texture_layer = {BrushPaint::TilingTexture{
      .client_texture_id = client_texture_id,
      .origin = origin,
      .size_unit = size_unit,
      .wrap_x = wrap_x,
      .wrap_y = wrap_y,
      .size = {tiling_proto.size_x(), tiling_proto.size_y()},
      .offset = {tiling_proto.offset_x(), tiling_proto.offset_y()},
      .rotation = Angle::Radians(tiling_proto.rotation_in_radians()),
      .blend_mode = blend_mode,
  }};
  ABSL_RETURN_IF_ERROR(
      brush_internal::ValidateBrushPaintTextureLayer(texture_layer));
  return texture_layer;
}

absl::StatusOr<BrushPaint::TextureLayer> DecodeBrushPaintStampingTextureLegacy(
    const proto::BrushPaint::TextureLayer& layer_proto,
    absl::FunctionRef<absl::StatusOr<std::string>(absl::string_view)>
        get_client_texture_id) {
  ABSL_ASSIGN_OR_RETURN(BrushPaint::BlendMode blend_mode,
                        DecodeBrushPaintBlendMode(layer_proto.blend_mode()));

  ABSL_ASSIGN_OR_RETURN(std::string client_texture_id,
                        get_client_texture_id(layer_proto.client_texture_id()));

  BrushPaint::TextureLayer texture_layer = {BrushPaint::StampingTexture{
      .client_texture_id = client_texture_id,
      .blend_mode = blend_mode,
  }};
  ABSL_RETURN_IF_ERROR(
      brush_internal::ValidateBrushPaintTextureLayer(texture_layer));
  return texture_layer;
}

absl::StatusOr<BrushPaint::TextureLayer> DecodeBrushPaintStampingTexture(
    const proto::BrushPaint::StampingTexture& stamping_proto,
    proto::BrushPaint::TextureLayer::BlendMode blend_mode_proto,
    absl::FunctionRef<absl::StatusOr<std::string>(absl::string_view)>
        get_client_texture_id) {
  ABSL_ASSIGN_OR_RETURN(BrushPaint::BlendMode blend_mode,
                        DecodeBrushPaintBlendMode(blend_mode_proto));

  ABSL_ASSIGN_OR_RETURN(
      std::string client_texture_id,
      get_client_texture_id(stamping_proto.client_texture_id()));

  ABSL_ASSIGN_OR_RETURN(BrushPaint::AnimationRepeatMode animation_repeat_mode,
                        DecodeBrushPaintAnimationRepeatMode(
                            stamping_proto.animation_repeat_mode()));

  BrushPaint::TextureLayer texture_layer = {BrushPaint::StampingTexture{
      .client_texture_id = client_texture_id,
      .animation_frames = stamping_proto.animation_frames(),
      .animation_rows = stamping_proto.animation_rows(),
      .animation_columns = stamping_proto.animation_columns(),
      .animation_duration =
          absl::Milliseconds(stamping_proto.animation_duration_ms()),
      .animation_repeat_mode = animation_repeat_mode,
      .blend_mode = blend_mode,
  }};
  ABSL_RETURN_IF_ERROR(
      brush_internal::ValidateBrushPaintTextureLayer(texture_layer));
  return texture_layer;
}

absl::StatusOr<BrushPaint::TextureLayer> DecodeBrushPaintTextureLayerLegacy(
    const proto::BrushPaint::TextureLayer& layer_proto,
    absl::FunctionRef<absl::StatusOr<std::string>(absl::string_view)>
        get_client_texture_id) {
  switch (layer_proto.mapping()) {
    case proto::BrushPaint::TextureLayer::MAPPING_STAMPING:
      return DecodeBrushPaintStampingTextureLegacy(layer_proto,
                                                   get_client_texture_id);
    case proto::BrushPaint::TextureLayer::MAPPING_TILING:
      return DecodeBrushPaintTilingTextureLegacy(layer_proto,
                                                 get_client_texture_id);
    default:
      return absl::InvalidArgumentError(absl::StrCat(
          "invalid ink.proto.BrushPaint.TextureLayer.mapping value: ",
          layer_proto.mapping()));
  }
}

absl::StatusOr<BrushPaint::TextureLayer> DecodeBrushPaintTextureLayer(
    const proto::BrushPaint::TextureLayer& layer_proto,
    absl::FunctionRef<absl::StatusOr<std::string>(absl::string_view)>
        get_client_texture_id) {
  switch (layer_proto.layer_case()) {
    case proto::BrushPaint::TextureLayer::kTilingTexture:
      return DecodeBrushPaintTilingTexture(layer_proto.tiling_texture(),
                                           layer_proto.blend_mode(),
                                           get_client_texture_id);
    case proto::BrushPaint::TextureLayer::kStampingTexture:
      return DecodeBrushPaintStampingTexture(layer_proto.stamping_texture(),
                                             layer_proto.blend_mode(),
                                             get_client_texture_id);
    case proto::BrushPaint::TextureLayer::LAYER_NOT_SET:
      return DecodeBrushPaintTextureLayerLegacy(layer_proto,
                                                get_client_texture_id);
  }
  return absl::InvalidArgumentError(
      "ink.proto.BrushPaint.TextureLayer unknown layer case");
}

proto::BrushPaint::SelfOverlap EncodeBrushPaintSelfOverlap(
    BrushPaint::SelfOverlap self_overlap) {
  switch (self_overlap) {
    case BrushPaint::SelfOverlap::kAny:
      return proto::BrushPaint::SELF_OVERLAP_ANY;
    case BrushPaint::SelfOverlap::kAccumulate:
      return proto::BrushPaint::SELF_OVERLAP_ACCUMULATE;
    case BrushPaint::SelfOverlap::kDiscard:
      return proto::BrushPaint::SELF_OVERLAP_DISCARD;
  }
  return proto::BrushPaint::SELF_OVERLAP_UNSPECIFIED;
}

absl::StatusOr<BrushPaint::SelfOverlap> DecodeBrushPaintSelfOverlap(
    proto::BrushPaint::SelfOverlap self_overlap_proto) {
  switch (self_overlap_proto) {
    case proto::BrushPaint::SELF_OVERLAP_ANY:
      return BrushPaint::SelfOverlap::kAny;
    case proto::BrushPaint::SELF_OVERLAP_ACCUMULATE:
      return BrushPaint::SelfOverlap::kAccumulate;
    case proto::BrushPaint::SELF_OVERLAP_DISCARD:
      return BrushPaint::SelfOverlap::kDiscard;
    default:
      return absl::InvalidArgumentError(
          absl::StrCat("invalid ink.proto.BrushPaint.SelfOverlap value, ",
                       self_overlap_proto));
  }
}

}  // namespace

void EncodeBrushPaintAtVersion(
    Version version, const BrushPaint& paint,
    absl::FunctionRef<std::string(absl::string_view)> get_encoded_texture_id,
    proto::BrushPaint& paint_proto_out) {
  paint_proto_out.mutable_texture_layers()->Clear();
  paint_proto_out.mutable_texture_layers()->Reserve(
      paint.texture_layers.size());
  for (const BrushPaint::TextureLayer& layer : paint.texture_layers) {
    EncodeBrushPaintTextureLayerAtVersion(
        version, layer, get_encoded_texture_id,
        *paint_proto_out.add_texture_layers());
  }
  paint_proto_out.mutable_color_functions()->Clear();
  paint_proto_out.mutable_color_functions()->Reserve(
      paint.color_functions.size());
  for (const ColorFunction& color_function : paint.color_functions) {
    EncodeColorFunction(color_function, *paint_proto_out.add_color_functions());
  }
  paint_proto_out.set_self_overlap(
      EncodeBrushPaintSelfOverlap(paint.self_overlap));
}

absl::StatusOr<BrushPaint> DecodeBrushPaint(
    const proto::BrushPaint& paint_proto,
    absl::FunctionRef<absl::StatusOr<std::string>(absl::string_view)>
        get_client_texture_id) {
  std::vector<BrushPaint::TextureLayer> layers;
  layers.reserve(paint_proto.texture_layers_size());
  for (const proto::BrushPaint::TextureLayer& layer_proto :
       paint_proto.texture_layers()) {
    ABSL_ASSIGN_OR_RETURN(
        BrushPaint::TextureLayer layer,
        DecodeBrushPaintTextureLayer(layer_proto, get_client_texture_id));
    layers.push_back(std::move(layer));
  }

  std::vector<ColorFunction> color_functions;
  color_functions.reserve(paint_proto.color_functions_size());
  for (const proto::ColorFunction& color_function_proto :
       paint_proto.color_functions()) {
    ABSL_ASSIGN_OR_RETURN(ColorFunction color_function,
                          DecodeColorFunction(color_function_proto));
    color_functions.push_back(std::move(color_function));
  }

  ABSL_ASSIGN_OR_RETURN(
      BrushPaint::SelfOverlap self_overlap,
      DecodeBrushPaintSelfOverlap(paint_proto.self_overlap()));
  BrushPaint paint{.texture_layers = std::move(layers),
                   .color_functions = std::move(color_functions),
                   .self_overlap = self_overlap};
  ABSL_RETURN_IF_ERROR(brush_internal::ValidateBrushPaintTopLevel(paint));
  return paint;
}

}  // namespace ink::storage_internal

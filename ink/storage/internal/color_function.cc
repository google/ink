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

#include "ink/storage/internal/color_function.h"

#include <variant>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "ink/brush/color_function.h"
#include "ink/geometry/angle.h"
#include "ink/storage/color.h"
#include "ink/storage/proto/brush_family.pb.h"

namespace ink::storage_internal {
namespace {

void EncodeColorFunctionParameters(
    const ColorFunction::OpacityMultiplier& opacity,
    proto::ColorFunction& proto_out) {
  proto_out.set_opacity_multiplier(opacity.multiplier);
}

void EncodeColorFunctionParameters(const ColorFunction::HueOffset& hue,
                                   proto::ColorFunction& proto_out) {
  proto_out.set_hue_offset_radians(hue.offset.ValueInRadians());
}

void EncodeColorFunctionParameters(
    const ColorFunction::ChromaMultiplier& chroma,
    proto::ColorFunction& proto_out) {
  proto_out.set_chroma_multiplier(chroma.multiplier);
}

void EncodeColorFunctionParameters(
    const ColorFunction::LightnessOffset& lightness,
    proto::ColorFunction& proto_out) {
  proto_out.set_lightness_offset(lightness.offset);
}

void EncodeColorFunctionParameters(const ColorFunction::ReplaceColor& replace,
                                   proto::ColorFunction& proto_out) {
  EncodeColor(replace.color, *proto_out.mutable_replace_color());
}

absl::StatusOr<ColorFunction> DecodeColorFunctionUnvalidated(
    const proto::ColorFunction& proto) {
  switch (proto.function_case()) {
    case proto::ColorFunction::kOpacityMultiplier:
      return ColorFunction{ColorFunction::OpacityMultiplier{
          .multiplier = proto.opacity_multiplier()}};
    case proto::ColorFunction::kReplaceColor:
      return ColorFunction{ColorFunction::ReplaceColor{
          .color = DecodeColor(proto.replace_color())}};
    case proto::ColorFunction::kHueOffsetRadians:
      return ColorFunction{ColorFunction::HueOffset{
          .offset = Angle::Radians(proto.hue_offset_radians())}};
    case proto::ColorFunction::kChromaMultiplier:
      return ColorFunction{ColorFunction::ChromaMultiplier{
          .multiplier = proto.chroma_multiplier()}};
    case proto::ColorFunction::kLightnessOffset:
      return ColorFunction{
          ColorFunction::LightnessOffset{.offset = proto.lightness_offset()}};
    case proto::ColorFunction::FUNCTION_NOT_SET:
      break;
  }
  return absl::InvalidArgumentError(
      "ink.proto.ColorFunction must specify a function");
}

}  // namespace

void EncodeColorFunction(const ColorFunction& color_function,
                         proto::ColorFunction& proto_out) {
  std::visit(
      [&proto_out](const auto& params) {
        EncodeColorFunctionParameters(params, proto_out);
      },
      color_function.parameters);
}

absl::StatusOr<ColorFunction> DecodeColorFunction(
    const proto::ColorFunction& proto) {
  ABSL_ASSIGN_OR_RETURN(ColorFunction color_function,
                        DecodeColorFunctionUnvalidated(proto));
  ABSL_RETURN_IF_ERROR(brush_internal::ValidateColorFunction(color_function));
  return color_function;
}

}  // namespace ink::storage_internal

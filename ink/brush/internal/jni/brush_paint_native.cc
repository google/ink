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

#include "ink/brush/internal/jni/brush_paint_native.h"

#include <cstdint>
#include <utility>
#include <variant>
#include <vector>

#include "absl/status/status.h"
#include "absl/time/time.h"
#include "ink/brush/brush_paint.h"
#include "ink/brush/color_function.h"
#include "ink/color/color.h"
#include "ink/color/color_space.h"
#include "ink/color/internal/jni/color_native_helper.h"
#include "ink/color/internal/jni/color_types_native.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/vec.h"
#include "ink/jni/internal/native_object_helper.h"
#include "ink/jni/internal/status_native.h"

namespace {

using ::ink::Angle;
using ::ink::BrushPaint;
using ::ink::Color;
using ::ink::ColorFunction;
using ::ink::ColorSpace;
using ::ink::MeshFormat;
using ::ink::Vec;
using ::ink::brush_internal::CalculateMinimumRequiredVersion;
using ::ink::brush_internal::CalculatePaintAnimationLoopDuration;
using ::ink::brush_internal::IsCompatibleWithMeshFormat;
using ::ink::brush_internal::ValidateBrushPaint;
using ::ink::brush_internal::ValidateBrushPaintTextureLayer;
using ::ink::native::CastToObject;
using ::ink::native::ComputeColorLong;
using ::ink::native::DeleteNativeObject;
using ::ink::native::NewNativeObject;

int64_t ValidateAndHoistColorFunctionOrThrow(
    ColorFunction::Parameters parameters, void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  ColorFunction color_function{.parameters = std::move(parameters)};
  if (absl::Status status =
          ink::brush_internal::ValidateColorFunction(color_function);
      !status.ok()) {
    throw_from_status_callback(throw_from_status_pass_through, &status);
    return 0;
  }
  return NewNativeObject<ColorFunction>(std::move(color_function));
}

}  // namespace

extern "C" {

int64_t BrushPaintNative_create(
    void* throw_from_status_pass_through,
    const int64_t* texture_layer_native_pointers, int num_texture_layers,
    const int64_t* color_function_native_pointers, int num_color_functions,
    int self_overlap_int,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  std::vector<BrushPaint::TextureLayer> texture_layers;
  texture_layers.reserve(num_texture_layers);
  for (int i = 0; i < num_texture_layers; ++i) {
    texture_layers.push_back(CastToObject<BrushPaint::TextureLayer>(
        texture_layer_native_pointers[i]));
  }

  std::vector<ColorFunction> color_functions;
  color_functions.reserve(num_color_functions);
  for (int i = 0; i < num_color_functions; ++i) {
    color_functions.push_back(
        CastToObject<ColorFunction>(color_function_native_pointers[i]));
  }

  BrushPaint brush_paint{
      .texture_layers = std::move(texture_layers),
      .color_functions = std::move(color_functions),
      .self_overlap = static_cast<BrushPaint::SelfOverlap>(self_overlap_int)};
  if (absl::Status status = ValidateBrushPaint(brush_paint); !status.ok()) {
    throw_from_status_callback(throw_from_status_pass_through, &status);
    return 0;
  }
  return NewNativeObject<BrushPaint>(std::move(brush_paint));
}

void BrushPaintNative_free(int64_t native_ptr) {
  DeleteNativeObject<BrushPaint>(native_ptr);
}

int BrushPaintNative_getTextureLayerCount(int64_t native_ptr) {
  return CastToObject<BrushPaint>(native_ptr).texture_layers.size();
}

int BrushPaintNative_getTextureLayerMappingInt(int64_t native_ptr, int index) {
  return CastToObject<BrushPaint>(native_ptr).texture_layers[index].index();
}

int64_t BrushPaintNative_newCopyOfTextureLayer(int64_t native_ptr, int index) {
  return NewNativeObject<BrushPaint::TextureLayer>(
      CastToObject<BrushPaint>(native_ptr).texture_layers[index]);
}

int BrushPaintNative_getColorFunctionCount(int64_t native_ptr) {
  return CastToObject<BrushPaint>(native_ptr).color_functions.size();
}

int BrushPaintNative_getColorFunctionParametersTypeInt(int64_t native_ptr,
                                                       int index) {
  return CastToObject<BrushPaint>(native_ptr)
      .color_functions[index]
      .parameters.index();
}

int64_t BrushPaintNative_newCopyOfColorFunction(int64_t native_ptr, int index) {
  return NewNativeObject<ColorFunction>(
      CastToObject<BrushPaint>(native_ptr).color_functions[index]);
}

int BrushPaintNative_getSelfOverlapInt(int64_t native_ptr) {
  return static_cast<int>(CastToObject<BrushPaint>(native_ptr).self_overlap);
}

int64_t BrushPaintNative_getPaintAnimationLoopDurationMillis(
    int64_t native_pointer) {
  const BrushPaint& brush_paint = CastToObject<BrushPaint>(native_pointer);
  return absl::ToInt64Milliseconds(
      CalculatePaintAnimationLoopDuration(brush_paint));
}

bool BrushPaintNative_isCompatibleWithMeshFormat(
    int64_t native_ptr, int64_t mesh_format_native_ptr) {
  return IsCompatibleWithMeshFormat(
      CastToObject<BrushPaint>(native_ptr),
      CastToObject<MeshFormat>(mesh_format_native_ptr));
}

// ************ Native C-API of BrushPaint TextureLayer ************

int64_t TilingTextureNative_create(
    void* throw_from_status_pass_through, const char* client_texture_id,
    float size_x, float size_y, float offset_x, float offset_y,
    float rotation_degrees, int size_unit, int origin, int wrap_x, int wrap_y,
    int blend_mode, StatusNativeThrowFromStatusFn throw_from_status_callback) {
  BrushPaint::TextureLayer texture_layer = {BrushPaint::TilingTexture{
      .client_texture_id = client_texture_id,
      .origin = static_cast<BrushPaint::TextureOrigin>(origin),
      .size_unit = static_cast<BrushPaint::TextureSizeUnit>(size_unit),
      .wrap_x = static_cast<BrushPaint::TextureWrap>(wrap_x),
      .wrap_y = static_cast<BrushPaint::TextureWrap>(wrap_y),
      .size = Vec{size_x, size_y},
      .offset = Vec{offset_x, offset_y},
      .rotation = Angle::Degrees(rotation_degrees),
      .blend_mode = static_cast<BrushPaint::BlendMode>(blend_mode),
  }};
  if (absl::Status status = ValidateBrushPaintTextureLayer(texture_layer);
      !status.ok()) {
    throw_from_status_callback(throw_from_status_pass_through, &status);
    return 0;
  }
  return NewNativeObject<BrushPaint::TextureLayer>(std::move(texture_layer));
}

int64_t StampingTextureNative_create(
    void* throw_from_status_pass_through, const char* client_texture_id,
    int animation_frames, int animation_rows, int animation_columns,
    int64_t animation_duration_millis, int animation_repeat_mode,
    int blend_mode, StatusNativeThrowFromStatusFn throw_from_status_callback) {
  BrushPaint::TextureLayer texture_layer = {BrushPaint::StampingTexture{
      .client_texture_id = client_texture_id,
      .animation_frames = animation_frames,
      .animation_rows = animation_rows,
      .animation_columns = animation_columns,
      .animation_duration = absl::Milliseconds(animation_duration_millis),
      .animation_repeat_mode =
          static_cast<BrushPaint::AnimationRepeatMode>(animation_repeat_mode),
      .blend_mode = static_cast<BrushPaint::BlendMode>(blend_mode),
  }};
  if (absl::Status status = ValidateBrushPaintTextureLayer(texture_layer);
      !status.ok()) {
    throw_from_status_callback(throw_from_status_pass_through, &status);
    return 0;
  }
  return NewNativeObject<BrushPaint::TextureLayer>(std::move(texture_layer));
}

void TextureLayerNative_free(int64_t native_ptr) {
  DeleteNativeObject<BrushPaint::TextureLayer>(native_ptr);
}

const char* TilingTextureNative_getClientTextureId(int64_t native_ptr) {
  return std::get<BrushPaint::TilingTexture>(
             CastToObject<BrushPaint::TextureLayer>(native_ptr))
      .client_texture_id.c_str();
}

float TilingTextureNative_getSizeX(int64_t native_ptr) {
  return std::get<BrushPaint::TilingTexture>(
             CastToObject<BrushPaint::TextureLayer>(native_ptr))
      .size.x;
}

float TilingTextureNative_getSizeY(int64_t native_ptr) {
  return std::get<BrushPaint::TilingTexture>(
             CastToObject<BrushPaint::TextureLayer>(native_ptr))
      .size.y;
}

float TilingTextureNative_getOffsetX(int64_t native_ptr) {
  return std::get<BrushPaint::TilingTexture>(
             CastToObject<BrushPaint::TextureLayer>(native_ptr))
      .offset.x;
}

float TilingTextureNative_getOffsetY(int64_t native_ptr) {
  return std::get<BrushPaint::TilingTexture>(
             CastToObject<BrushPaint::TextureLayer>(native_ptr))
      .offset.y;
}

float TilingTextureNative_getRotationDegrees(int64_t native_ptr) {
  return std::get<BrushPaint::TilingTexture>(
             CastToObject<BrushPaint::TextureLayer>(native_ptr))
      .rotation.ValueInDegrees();
}

const char* StampingTextureNative_getClientTextureId(int64_t native_ptr) {
  return std::get<BrushPaint::StampingTexture>(
             CastToObject<BrushPaint::TextureLayer>(native_ptr))
      .client_texture_id.c_str();
}

int StampingTextureNative_getAnimationFrames(int64_t native_ptr) {
  return std::get<BrushPaint::StampingTexture>(
             CastToObject<BrushPaint::TextureLayer>(native_ptr))
      .animation_frames;
}

int StampingTextureNative_getAnimationRows(int64_t native_ptr) {
  return std::get<BrushPaint::StampingTexture>(
             CastToObject<BrushPaint::TextureLayer>(native_ptr))
      .animation_rows;
}

int StampingTextureNative_getAnimationColumns(int64_t native_ptr) {
  return std::get<BrushPaint::StampingTexture>(
             CastToObject<BrushPaint::TextureLayer>(native_ptr))
      .animation_columns;
}

int64_t StampingTextureNative_getAnimationDurationMillis(int64_t native_ptr) {
  return absl::ToInt64Milliseconds(
      std::get<BrushPaint::StampingTexture>(
          CastToObject<BrushPaint::TextureLayer>(native_ptr))
          .animation_duration);
}

int StampingTextureNative_getAnimationRepeatModeInt(int64_t native_ptr) {
  return static_cast<int>(
      std::get<BrushPaint::StampingTexture>(
          CastToObject<BrushPaint::TextureLayer>(native_ptr))
          .animation_repeat_mode);
}

int TilingTextureNative_getSizeUnitInt(int64_t native_ptr) {
  return static_cast<int>(
      std::get<BrushPaint::TilingTexture>(
          CastToObject<BrushPaint::TextureLayer>(native_ptr))
          .size_unit);
}

int TilingTextureNative_getOriginInt(int64_t native_ptr) {
  return static_cast<int>(
      std::get<BrushPaint::TilingTexture>(
          CastToObject<BrushPaint::TextureLayer>(native_ptr))
          .origin);
}

int TextureLayerNative_getMappingInt(int64_t native_ptr) {
  return CastToObject<BrushPaint::TextureLayer>(native_ptr).index();
}

int TilingTextureNative_getWrapXInt(int64_t native_ptr) {
  return static_cast<int>(
      std::get<BrushPaint::TilingTexture>(
          CastToObject<BrushPaint::TextureLayer>(native_ptr))
          .wrap_x);
}

int TilingTextureNative_getWrapYInt(int64_t native_ptr) {
  return static_cast<int>(
      std::get<BrushPaint::TilingTexture>(
          CastToObject<BrushPaint::TextureLayer>(native_ptr))
          .wrap_y);
}

int TextureLayerNative_getBlendModeInt(int64_t native_ptr) {
  return static_cast<int>(
      std::visit([](const auto& layer) { return layer.blend_mode; },
                 CastToObject<BrushPaint::TextureLayer>(native_ptr)));
}

// ************ Native C-API of BrushPaint ColorFunction ************

int64_t ColorFunctionNative_createOpacityMultiplier(
    void* throw_from_status_pass_through, float multiplier,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  return ValidateAndHoistColorFunctionOrThrow(
      ColorFunction::OpacityMultiplier{.multiplier = multiplier},
      throw_from_status_pass_through, throw_from_status_callback);
}

int64_t ColorFunctionNative_createHueOffset(
    void* throw_from_status_pass_through, float offsetDegrees,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  return ValidateAndHoistColorFunctionOrThrow(
      ColorFunction::HueOffset{.offset = Angle::Degrees(offsetDegrees)},
      throw_from_status_pass_through, throw_from_status_callback);
}

int64_t ColorFunctionNative_createChromaMultiplier(
    void* throw_from_status_pass_through, float multiplier,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  return ValidateAndHoistColorFunctionOrThrow(
      ColorFunction::ChromaMultiplier{.multiplier = multiplier},
      throw_from_status_pass_through, throw_from_status_callback);
}

int64_t ColorFunctionNative_createLightnessOffset(
    void* throw_from_status_pass_through, float offset,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  return ValidateAndHoistColorFunctionOrThrow(
      ColorFunction::LightnessOffset{.offset = offset},
      throw_from_status_pass_through, throw_from_status_callback);
}

int64_t ColorFunctionNative_createReplaceColor(
    void* throw_from_status_pass_through, float color_red, float color_green,
    float color_blue, float color_alpha, int color_space_id,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  return ValidateAndHoistColorFunctionOrThrow(
      ColorFunction::ReplaceColor{
          .color = Color::FromFloat(color_red, color_green, color_blue,
                                    color_alpha, Color::Format::kGammaEncoded,
                                    static_cast<ColorSpace>(color_space_id))},
      throw_from_status_pass_through, throw_from_status_callback);
}

void ColorFunctionNative_free(int64_t native_ptr) {
  DeleteNativeObject<ColorFunction>(native_ptr);
}

float ColorFunctionNative_getOpacityMultiplier(int64_t native_ptr) {
  return std::get<ColorFunction::OpacityMultiplier>(
             CastToObject<ColorFunction>(native_ptr).parameters)
      .multiplier;
}

float ColorFunctionNative_getHueOffsetDegrees(int64_t native_ptr) {
  return std::get<ColorFunction::HueOffset>(
             CastToObject<ColorFunction>(native_ptr).parameters)
      .offset.ValueInDegrees();
}

float ColorFunctionNative_getChromaMultiplier(int64_t native_ptr) {
  return std::get<ColorFunction::ChromaMultiplier>(
             CastToObject<ColorFunction>(native_ptr).parameters)
      .multiplier;
}

float ColorFunctionNative_getLightnessOffset(int64_t native_ptr) {
  return std::get<ColorFunction::LightnessOffset>(
             CastToObject<ColorFunction>(native_ptr).parameters)
      .offset;
}

int64_t ColorFunctionNative_computeReplaceColorLong(
    void* compose_color_long_pass_through, int64_t native_ptr,
    ColorNativeComposeColorLongFromComponentsFn
        compose_color_long_from_components_callback) {
  return ComputeColorLong(
      compose_color_long_pass_through,
      std::get<ColorFunction::ReplaceColor>(
          CastToObject<ColorFunction>(native_ptr).parameters)
          .color,
      compose_color_long_from_components_callback);
}

int64_t ColorFunctionNative_computeTransformedColorLong(
    void* compose_color_long_pass_through, int64_t native_ptr, float color_red,
    float color_green, float color_blue, float color_alpha, int color_space_id,
    ColorNativeComposeColorLongFromComponentsFn
        compose_color_long_from_components_callback) {
  const Color input_color = Color::FromFloat(
      color_red, color_green, color_blue, color_alpha,
      Color::Format::kGammaEncoded, static_cast<ColorSpace>(color_space_id));
  const Color output_color =
      CastToObject<ColorFunction>(native_ptr)(input_color);
  return ComputeColorLong(compose_color_long_pass_through, output_color,
                          compose_color_long_from_components_callback);
}

int64_t BrushPaintNative_computeTransformedColorLong(
    void* compose_color_long_pass_through, int64_t native_ptr, float color_red,
    float color_green, float color_blue, float color_alpha, int color_space_id,
    ColorNativeComposeColorLongFromComponentsFn
        compose_color_long_from_components_callback) {
  const Color input_color = Color::FromFloat(
      color_red, color_green, color_blue, color_alpha,
      Color::Format::kGammaEncoded, static_cast<ColorSpace>(color_space_id));
  const Color output_color = ColorFunction::ApplyAll(
      CastToObject<BrushPaint>(native_ptr).color_functions, input_color);
  return ComputeColorLong(compose_color_long_pass_through, output_color,
                          compose_color_long_from_components_callback);
}

int BrushPaintNative_calculateMinimumRequiredVersion(int64_t native_ptr) {
  return CalculateMinimumRequiredVersion(CastToObject<BrushPaint>(native_ptr))
      .value();
}

int BrushPaintNative_getBlendModeMinimumRequiredVersion(int blend_mode_int) {
  return CalculateMinimumRequiredVersion(
             static_cast<BrushPaint::BlendMode>(blend_mode_int))
      .value();
}

int BrushPaintNative_getTextureWrapMinimumRequiredVersion(int wrap_int) {
  return CalculateMinimumRequiredVersion(
             static_cast<BrushPaint::TextureWrap>(wrap_int))
      .value();
}

int BrushPaintNative_getTextureOriginMinimumRequiredVersion(int origin_int) {
  return CalculateMinimumRequiredVersion(
             static_cast<BrushPaint::TextureOrigin>(origin_int))
      .value();
}

int BrushPaintNative_getTextureSizeUnitMinimumRequiredVersion(
    int size_unit_int) {
  return CalculateMinimumRequiredVersion(
             static_cast<BrushPaint::TextureSizeUnit>(size_unit_int))
      .value();
}

int BrushPaintNative_getAnimationRepeatModeMinimumRequiredVersion(
    int animation_repeat_mode_int) {
  return CalculateMinimumRequiredVersion(
             static_cast<BrushPaint::AnimationRepeatMode>(
                 animation_repeat_mode_int))
      .value();
}

int TextureLayerNative_calculateMinimumRequiredVersion(int64_t native_ptr) {
  return CalculateMinimumRequiredVersion(
             CastToObject<BrushPaint::TextureLayer>(native_ptr))
      .value();
}

int ColorFunctionNative_calculateMinimumRequiredVersion(int64_t native_ptr) {
  return CalculateMinimumRequiredVersion(
             CastToObject<ColorFunction>(native_ptr))
      .value();
}

}  // extern "C"

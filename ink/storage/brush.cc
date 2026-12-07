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

#include <array>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "absl/container/inlined_vector.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/time/time.h"
#include "absl/types/span.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_behavior.h"
#include "ink/brush/brush_coat.h"
#include "ink/brush/brush_family.h"
#include "ink/brush/brush_paint.h"
#include "ink/brush/brush_tip.h"
#include "ink/brush/color_function.h"
#include "ink/brush/easing_function.h"
#include "ink/brush/internal/brush_family_internal_accessor.h"
#include "ink/brush/version.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/point.h"
#include "ink/geometry/vec.h"
#include "ink/storage/color.h"
#include "ink/storage/proto/brush.pb.h"
#include "ink/storage/proto/brush_family.pb.h"
#include "ink/storage/proto/options.pb.h"
#include "ink/storage/proto/stroke_input_batch.pb.h"
#include "ink/types/duration.h"

namespace ink {
namespace {

constexpr Version kNewTextureLayerEncodingMinVersion = Version::k2();

proto::BrushBehavior::BinaryOp EncodeBrushBehaviorBinaryOp(
    BrushBehavior::BinaryOp binary_op) {
  switch (binary_op) {
    case BrushBehavior::BinaryOp::kProduct:
      return proto::BrushBehavior::BINARY_OP_PRODUCT;
    case BrushBehavior::BinaryOp::kSum:
      return proto::BrushBehavior::BINARY_OP_SUM;
    case BrushBehavior::BinaryOp::kMin:
      return proto::BrushBehavior::BINARY_OP_MIN;
    case BrushBehavior::BinaryOp::kMax:
      return proto::BrushBehavior::BINARY_OP_MAX;
    case BrushBehavior::BinaryOp::kAndThen:
      return proto::BrushBehavior::BINARY_OP_AND_THEN;
    case BrushBehavior::BinaryOp::kOrElse:
      return proto::BrushBehavior::BINARY_OP_OR_ELSE;
    case BrushBehavior::BinaryOp::kXorElse:
      return proto::BrushBehavior::BINARY_OP_XOR_ELSE;
  }
  return proto::BrushBehavior::BINARY_OP_UNSPECIFIED;
}

absl::StatusOr<BrushBehavior::BinaryOp> DecodeBrushBehaviorBinaryOp(
    proto::BrushBehavior::BinaryOp binary_op_proto) {
  switch (binary_op_proto) {
    case proto::BrushBehavior::BINARY_OP_PRODUCT:
      return BrushBehavior::BinaryOp::kProduct;
    case proto::BrushBehavior::BINARY_OP_SUM:
      return BrushBehavior::BinaryOp::kSum;
    case proto::BrushBehavior::BINARY_OP_MIN:
      return BrushBehavior::BinaryOp::kMin;
    case proto::BrushBehavior::BINARY_OP_MAX:
      return BrushBehavior::BinaryOp::kMax;
    case proto::BrushBehavior::BINARY_OP_AND_THEN:
      return BrushBehavior::BinaryOp::kAndThen;
    case proto::BrushBehavior::BINARY_OP_OR_ELSE:
      return BrushBehavior::BinaryOp::kOrElse;
    case proto::BrushBehavior::BINARY_OP_XOR_ELSE:
      return BrushBehavior::BinaryOp::kXorElse;
    default:
      return absl::InvalidArgumentError(absl::StrCat(
          "invalid ink.proto.BrushBehavior.BinaryOp value: ", binary_op_proto));
  }
}

proto::BrushBehavior::ProgressDomain EncodeBrushBehaviorProgressDomain(
    BrushBehavior::ProgressDomain progress_domain) {
  switch (progress_domain) {
    case BrushBehavior::ProgressDomain::kDistanceInCentimeters:
      return proto::BrushBehavior::PROGRESS_DOMAIN_DISTANCE_IN_CENTIMETERS;
    case BrushBehavior::ProgressDomain::kDistanceInMultiplesOfBrushSize:
      return proto::BrushBehavior::
          PROGRESS_DOMAIN_DISTANCE_IN_MULTIPLES_OF_BRUSH_SIZE;
    case BrushBehavior::ProgressDomain::kTimeInSeconds:
      return proto::BrushBehavior::PROGRESS_DOMAIN_TIME_IN_SECONDS;
  }
  return proto::BrushBehavior::PROGRESS_DOMAIN_UNSPECIFIED;
}

absl::StatusOr<BrushBehavior::ProgressDomain> DecodeBrushBehaviorProgressDomain(
    proto::BrushBehavior::ProgressDomain progress_domain_proto) {
  switch (progress_domain_proto) {
    case proto::BrushBehavior::PROGRESS_DOMAIN_TIME_IN_SECONDS:
      return BrushBehavior::ProgressDomain::kTimeInSeconds;
    case proto::BrushBehavior::PROGRESS_DOMAIN_DISTANCE_IN_CENTIMETERS:
      return BrushBehavior::ProgressDomain::kDistanceInCentimeters;
    case proto::BrushBehavior::
        PROGRESS_DOMAIN_DISTANCE_IN_MULTIPLES_OF_BRUSH_SIZE:
      return BrushBehavior::ProgressDomain::kDistanceInMultiplesOfBrushSize;
    default:
      return absl::InvalidArgumentError(
          absl::StrCat("invalid ink.proto.BrushBehavior.ProgressDomain value: ",
                       progress_domain_proto));
  }
}

proto::BrushBehavior::Interpolation EncodeBrushBehaviorInterpolation(
    BrushBehavior::Interpolation interpolation) {
  switch (interpolation) {
    case BrushBehavior::Interpolation::kLerp:
      return proto::BrushBehavior::INTERPOLATION_LERP;
    case BrushBehavior::Interpolation::kInverseLerp:
      return proto::BrushBehavior::INTERPOLATION_INVERSE_LERP;
  }
  return proto::BrushBehavior::INTERPOLATION_UNSPECIFIED;
}

absl::StatusOr<BrushBehavior::Interpolation> DecodeBrushBehaviorInterpolation(
    proto::BrushBehavior::Interpolation interpolation_proto) {
  switch (interpolation_proto) {
    case proto::BrushBehavior::INTERPOLATION_LERP:
      return BrushBehavior::Interpolation::kLerp;
    case proto::BrushBehavior::INTERPOLATION_INVERSE_LERP:
      return BrushBehavior::Interpolation::kInverseLerp;
    default:
      return absl::InvalidArgumentError(
          absl::StrCat("invalid ink.proto.BrushBehavior.Interpolation value: ",
                       interpolation_proto));
  }
}

proto::BrushBehavior::Source EncodeBrushBehaviorSource(
    BrushBehavior::Source source) {
  // NOLINTBEGIN(whitespace/line_length)
  switch (source) {
    case BrushBehavior::Source::kNormalizedPressure:
      return proto::BrushBehavior::SOURCE_NORMALIZED_PRESSURE;
    case BrushBehavior::Source::kTiltInRadians:
      return proto::BrushBehavior::SOURCE_TILT_IN_RADIANS;
    case BrushBehavior::Source::kTiltXInRadians:
      return proto::BrushBehavior::SOURCE_TILT_X_IN_RADIANS;
    case BrushBehavior::Source::kTiltYInRadians:
      return proto::BrushBehavior::SOURCE_TILT_Y_IN_RADIANS;
    case BrushBehavior::Source::kOrientationInRadians:
      return proto::BrushBehavior::SOURCE_ORIENTATION_IN_RADIANS;
    case BrushBehavior::Source::kOrientationAboutZeroInRadians:
      return proto::BrushBehavior::SOURCE_ORIENTATION_ABOUT_ZERO_IN_RADIANS;
    case BrushBehavior::Source::kBarrelTwistInRadians:
      return proto::BrushBehavior::SOURCE_BARREL_TWIST_IN_RADIANS;
    case BrushBehavior::Source::kBarrelTwistAboutZeroInRadians:
      return proto::BrushBehavior::SOURCE_BARREL_TWIST_ABOUT_ZERO_IN_RADIANS;
    case BrushBehavior::Source::kSpeedInMultiplesOfBrushSizePerSecond:
      return proto::BrushBehavior::
          SOURCE_SPEED_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND;
    case BrushBehavior::Source::kVelocityXInMultiplesOfBrushSizePerSecond:
      return proto::BrushBehavior::
          SOURCE_VELOCITY_X_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND;
    case BrushBehavior::Source::kVelocityYInMultiplesOfBrushSizePerSecond:
      return proto::BrushBehavior::
          SOURCE_VELOCITY_Y_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND;
    case BrushBehavior::Source::kDirectionInRadians:
      return proto::BrushBehavior::SOURCE_DIRECTION_IN_RADIANS;
    case BrushBehavior::Source::kDirectionAboutZeroInRadians:
      return proto::BrushBehavior::SOURCE_DIRECTION_ABOUT_ZERO_IN_RADIANS;
    case BrushBehavior::Source::kNormalizedDirectionX:
      return proto::BrushBehavior::SOURCE_NORMALIZED_DIRECTION_X;
    case BrushBehavior::Source::kNormalizedDirectionY:
      return proto::BrushBehavior::SOURCE_NORMALIZED_DIRECTION_Y;
    case BrushBehavior::Source::kDistanceTraveledInMultiplesOfBrushSize:
      return proto::BrushBehavior::
          SOURCE_DISTANCE_TRAVELED_IN_MULTIPLES_OF_BRUSH_SIZE;
    case BrushBehavior::Source::kTimeOfInputInSeconds:
      return proto::BrushBehavior::SOURCE_TIME_OF_INPUT_IN_SECONDS;
    case BrushBehavior::Source::kTimeFromInputToStrokeEndInSeconds:
      return proto::BrushBehavior::
          SOURCE_TIME_FROM_INPUT_TO_STROKE_END_IN_SECONDS;
    case BrushBehavior::Source::
        kPredictedDistanceTraveledInMultiplesOfBrushSize:
      return proto::BrushBehavior::
          SOURCE_PREDICTED_DISTANCE_TRAVELED_IN_MULTIPLES_OF_BRUSH_SIZE;
    case BrushBehavior::Source::kPredictedTimeElapsedInSeconds:
      return proto::BrushBehavior::SOURCE_PREDICTED_TIME_ELAPSED_IN_SECONDS;
    case BrushBehavior::Source::kDistanceRemainingInMultiplesOfBrushSize:
      return proto::BrushBehavior::
          SOURCE_DISTANCE_REMAINING_IN_MULTIPLES_OF_BRUSH_SIZE;
    case BrushBehavior::Source::kTimeSinceInputInSeconds:
      return proto::BrushBehavior::SOURCE_TIME_SINCE_INPUT_IN_SECONDS;
    case BrushBehavior::Source::kTimeSinceStrokeEndInSeconds:
      return proto::BrushBehavior::SOURCE_TIME_SINCE_STROKE_END_IN_SECONDS;
    case BrushBehavior::Source::
        kAccelerationInMultiplesOfBrushSizePerSecondSquared:
      return proto::BrushBehavior::
          SOURCE_ACCELERATION_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND_SQUARED;
    case BrushBehavior::Source::
        kAccelerationXInMultiplesOfBrushSizePerSecondSquared:
      return proto::BrushBehavior::
          SOURCE_ACCELERATION_X_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND_SQUARED;
    case BrushBehavior::Source::
        kAccelerationYInMultiplesOfBrushSizePerSecondSquared:
      return proto::BrushBehavior::
          SOURCE_ACCELERATION_Y_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND_SQUARED;
    case BrushBehavior::Source::
        kAccelerationForwardInMultiplesOfBrushSizePerSecondSquared:
      return proto::BrushBehavior::
          SOURCE_ACCELERATION_FORWARD_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND_SQUARED;
    case BrushBehavior::Source::
        kAccelerationLateralInMultiplesOfBrushSizePerSecondSquared:
      return proto::BrushBehavior::
          SOURCE_ACCELERATION_LATERAL_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND_SQUARED;
    case BrushBehavior::Source::kSpeedInCentimetersPerSecond:
      return proto::BrushBehavior::SOURCE_SPEED_IN_CENTIMETERS_PER_SECOND;
    case BrushBehavior::Source::kVelocityXInCentimetersPerSecond:
      return proto::BrushBehavior::SOURCE_VELOCITY_X_IN_CENTIMETERS_PER_SECOND;
    case BrushBehavior::Source::kVelocityYInCentimetersPerSecond:
      return proto::BrushBehavior::SOURCE_VELOCITY_Y_IN_CENTIMETERS_PER_SECOND;
    case BrushBehavior::Source::kDistanceTraveledInCentimeters:
      return proto::BrushBehavior::SOURCE_DISTANCE_TRAVELED_IN_CENTIMETERS;
    case BrushBehavior::Source::kPredictedDistanceTraveledInCentimeters:
      return proto::BrushBehavior::
          SOURCE_PREDICTED_DISTANCE_TRAVELED_IN_CENTIMETERS;
    case BrushBehavior::Source::kAccelerationInCentimetersPerSecondSquared:
      return proto::BrushBehavior::
          SOURCE_ACCELERATION_IN_CENTIMETERS_PER_SECOND_SQUARED;
    case BrushBehavior::Source::kAccelerationXInCentimetersPerSecondSquared:
      return proto::BrushBehavior::
          SOURCE_ACCELERATION_X_IN_CENTIMETERS_PER_SECOND_SQUARED;
    case BrushBehavior::Source::kAccelerationYInCentimetersPerSecondSquared:
      return proto::BrushBehavior::
          SOURCE_ACCELERATION_Y_IN_CENTIMETERS_PER_SECOND_SQUARED;
    case BrushBehavior::Source::
        kAccelerationForwardInCentimetersPerSecondSquared:
      return proto::BrushBehavior::
          SOURCE_ACCELERATION_FORWARD_IN_CENTIMETERS_PER_SECOND_SQUARED;
    case BrushBehavior::Source::
        kAccelerationLateralInCentimetersPerSecondSquared:
      return proto::BrushBehavior::
          SOURCE_ACCELERATION_LATERAL_IN_CENTIMETERS_PER_SECOND_SQUARED;
    case BrushBehavior::Source::kDistanceRemainingAsFractionOfStrokeLength:
      return proto::BrushBehavior::
          SOURCE_DISTANCE_REMAINING_AS_FRACTION_OF_STROKE_LENGTH;
  }
  // NOLINTEND(whitespace/line_length)
  return proto::BrushBehavior::SOURCE_UNSPECIFIED;
}

// Decodes a proto `Source` enum to a native `Source` enum. If the proto enum is
// using deprecated units, this will mutate `source_value_range` to apply a
// scaling factor to the units of the returned native enum.
absl::StatusOr<BrushBehavior::Source> DecodeBrushBehaviorSource(
    proto::BrushBehavior::Source source_proto,
    std::array<float, 2>& source_value_range) {
  // NOLINTBEGIN(whitespace/line_length)
  switch (source_proto) {
    case proto::BrushBehavior::SOURCE_NORMALIZED_PRESSURE:
      return BrushBehavior::Source::kNormalizedPressure;
    case proto::BrushBehavior::SOURCE_TILT_IN_RADIANS:
      return BrushBehavior::Source::kTiltInRadians;
    case proto::BrushBehavior::SOURCE_TILT_X_IN_RADIANS:
      return BrushBehavior::Source::kTiltXInRadians;
    case proto::BrushBehavior::SOURCE_TILT_Y_IN_RADIANS:
      return BrushBehavior::Source::kTiltYInRadians;
    case proto::BrushBehavior::SOURCE_ORIENTATION_IN_RADIANS:
      return BrushBehavior::Source::kOrientationInRadians;
    case proto::BrushBehavior::SOURCE_ORIENTATION_ABOUT_ZERO_IN_RADIANS:
      return BrushBehavior::Source::kOrientationAboutZeroInRadians;
    case proto::BrushBehavior::SOURCE_BARREL_TWIST_IN_RADIANS:
      return BrushBehavior::Source::kBarrelTwistInRadians;
    case proto::BrushBehavior::SOURCE_BARREL_TWIST_ABOUT_ZERO_IN_RADIANS:
      return BrushBehavior::Source::kBarrelTwistAboutZeroInRadians;
    case proto::BrushBehavior::
        SOURCE_SPEED_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND:
      return BrushBehavior::Source::kSpeedInMultiplesOfBrushSizePerSecond;
    case proto::BrushBehavior::
        SOURCE_VELOCITY_X_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND:
      return BrushBehavior::Source::kVelocityXInMultiplesOfBrushSizePerSecond;
    case proto::BrushBehavior::
        SOURCE_VELOCITY_Y_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND:
      return BrushBehavior::Source::kVelocityYInMultiplesOfBrushSizePerSecond;
    case proto::BrushBehavior::SOURCE_NORMALIZED_DIRECTION_X:
      return BrushBehavior::Source::kNormalizedDirectionX;
    case proto::BrushBehavior::SOURCE_NORMALIZED_DIRECTION_Y:
      return BrushBehavior::Source::kNormalizedDirectionY;
    case proto::BrushBehavior::
        SOURCE_DISTANCE_TRAVELED_IN_MULTIPLES_OF_BRUSH_SIZE:
      return BrushBehavior::Source::kDistanceTraveledInMultiplesOfBrushSize;
    case proto::BrushBehavior::SOURCE_TIME_OF_INPUT_IN_SECONDS:
      return BrushBehavior::Source::kTimeOfInputInSeconds;
    case proto::BrushBehavior::
        SOURCE_PREDICTED_DISTANCE_TRAVELED_IN_MULTIPLES_OF_BRUSH_SIZE:
      return BrushBehavior::Source::
          kPredictedDistanceTraveledInMultiplesOfBrushSize;
    case proto::BrushBehavior::SOURCE_PREDICTED_TIME_ELAPSED_IN_SECONDS:
      return BrushBehavior::Source::kPredictedTimeElapsedInSeconds;
    case proto::BrushBehavior::
        SOURCE_DISTANCE_REMAINING_IN_MULTIPLES_OF_BRUSH_SIZE:
      return BrushBehavior::Source::kDistanceRemainingInMultiplesOfBrushSize;
    case proto::BrushBehavior::SOURCE_TIME_SINCE_INPUT_IN_SECONDS:
      return BrushBehavior::Source::kTimeSinceInputInSeconds;
    case proto::BrushBehavior::SOURCE_DIRECTION_IN_RADIANS:
      return BrushBehavior::Source::kDirectionInRadians;
    case proto::BrushBehavior::SOURCE_DIRECTION_ABOUT_ZERO_IN_RADIANS:
      return BrushBehavior::Source::kDirectionAboutZeroInRadians;
    case proto::BrushBehavior::
        SOURCE_ACCELERATION_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND_SQUARED:
      return BrushBehavior::Source::
          kAccelerationInMultiplesOfBrushSizePerSecondSquared;
    case proto::BrushBehavior::
        SOURCE_ACCELERATION_X_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND_SQUARED:
      return BrushBehavior::Source::
          kAccelerationXInMultiplesOfBrushSizePerSecondSquared;
    case proto::BrushBehavior::
        SOURCE_ACCELERATION_Y_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND_SQUARED:
      return BrushBehavior::Source::
          kAccelerationYInMultiplesOfBrushSizePerSecondSquared;
    case proto::BrushBehavior::
        SOURCE_ACCELERATION_FORWARD_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND_SQUARED:
      return BrushBehavior::Source::
          kAccelerationForwardInMultiplesOfBrushSizePerSecondSquared;
    case proto::BrushBehavior::
        SOURCE_ACCELERATION_LATERAL_IN_MULTIPLES_OF_BRUSH_SIZE_PER_SECOND_SQUARED:
      return BrushBehavior::Source::
          kAccelerationLateralInMultiplesOfBrushSizePerSecondSquared;
    case proto::BrushBehavior::SOURCE_SPEED_IN_CENTIMETERS_PER_SECOND:
      return BrushBehavior::Source::kSpeedInCentimetersPerSecond;
    case proto::BrushBehavior::SOURCE_VELOCITY_X_IN_CENTIMETERS_PER_SECOND:
      return BrushBehavior::Source::kVelocityXInCentimetersPerSecond;
    case proto::BrushBehavior::SOURCE_VELOCITY_Y_IN_CENTIMETERS_PER_SECOND:
      return BrushBehavior::Source::kVelocityYInCentimetersPerSecond;
    case proto::BrushBehavior::SOURCE_DISTANCE_TRAVELED_IN_CENTIMETERS:
      return BrushBehavior::Source::kDistanceTraveledInCentimeters;
    case proto::BrushBehavior::
        SOURCE_PREDICTED_DISTANCE_TRAVELED_IN_CENTIMETERS:
      return BrushBehavior::Source::kPredictedDistanceTraveledInCentimeters;
    case proto::BrushBehavior::
        SOURCE_ACCELERATION_IN_CENTIMETERS_PER_SECOND_SQUARED:
      return BrushBehavior::Source::kAccelerationInCentimetersPerSecondSquared;
    case proto::BrushBehavior::
        SOURCE_ACCELERATION_X_IN_CENTIMETERS_PER_SECOND_SQUARED:
      return BrushBehavior::Source::kAccelerationXInCentimetersPerSecondSquared;
    case proto::BrushBehavior::
        SOURCE_ACCELERATION_Y_IN_CENTIMETERS_PER_SECOND_SQUARED:
      return BrushBehavior::Source::kAccelerationYInCentimetersPerSecondSquared;
    case proto::BrushBehavior::
        SOURCE_ACCELERATION_FORWARD_IN_CENTIMETERS_PER_SECOND_SQUARED:
      return BrushBehavior::Source::
          kAccelerationForwardInCentimetersPerSecondSquared;
    case proto::BrushBehavior::
        SOURCE_ACCELERATION_LATERAL_IN_CENTIMETERS_PER_SECOND_SQUARED:
      return BrushBehavior::Source::
          kAccelerationLateralInCentimetersPerSecondSquared;
    case proto::BrushBehavior::
        SOURCE_DISTANCE_REMAINING_AS_FRACTION_OF_STROKE_LENGTH:
      return BrushBehavior::Source::kDistanceRemainingAsFractionOfStrokeLength;
    case proto::BrushBehavior::SOURCE_TIME_SINCE_STROKE_END_IN_SECONDS:
      return BrushBehavior::Source::kTimeSinceStrokeEndInSeconds;
    case proto::BrushBehavior::SOURCE_TIME_FROM_INPUT_TO_STROKE_END_IN_SECONDS:
      return BrushBehavior::Source::kTimeFromInputToStrokeEndInSeconds;
    default:
      return absl::InvalidArgumentError(absl::StrCat(
          "invalid ink.proto.BrushBehavior.Source value: ", source_proto));
  }
  // NOLINTEND(whitespace/line_length)
}

proto::BrushBehavior::Target EncodeBrushBehaviorTarget(
    BrushBehavior::Target target) {
  switch (target) {
    case BrushBehavior::Target::kWidthMultiplier:
      return proto::BrushBehavior::TARGET_WIDTH_MULTIPLIER;
    case BrushBehavior::Target::kHeightMultiplier:
      return proto::BrushBehavior::TARGET_HEIGHT_MULTIPLIER;
    case BrushBehavior::Target::kSizeMultiplier:
      return proto::BrushBehavior::TARGET_SIZE_MULTIPLIER;
    case BrushBehavior::Target::kSlantOffsetInRadians:
      return proto::BrushBehavior::TARGET_SLANT_OFFSET_IN_RADIANS;
    case BrushBehavior::Target::kPinchOffset:
      return proto::BrushBehavior::TARGET_PINCH_OFFSET;
    case BrushBehavior::Target::kRotationOffsetInRadians:
      return proto::BrushBehavior::TARGET_ROTATION_OFFSET_IN_RADIANS;
    case BrushBehavior::Target::kCornerRoundingOffset:
      return proto::BrushBehavior::TARGET_CORNER_ROUNDING_OFFSET;
    case BrushBehavior::Target::kPositionOffsetXInMultiplesOfBrushSize:
      return proto::BrushBehavior::
          TARGET_POSITION_OFFSET_X_IN_MULTIPLES_OF_BRUSH_SIZE;
    case BrushBehavior::Target::kPositionOffsetYInMultiplesOfBrushSize:
      return proto::BrushBehavior::
          TARGET_POSITION_OFFSET_Y_IN_MULTIPLES_OF_BRUSH_SIZE;
    case BrushBehavior::Target::kPositionOffsetForwardInMultiplesOfBrushSize:
      return proto::BrushBehavior::
          TARGET_POSITION_OFFSET_FORWARD_IN_MULTIPLES_OF_BRUSH_SIZE;
    case BrushBehavior::Target::kPositionOffsetLateralInMultiplesOfBrushSize:
      return proto::BrushBehavior::
          TARGET_POSITION_OFFSET_LATERAL_IN_MULTIPLES_OF_BRUSH_SIZE;
    case BrushBehavior::Target::kPaintAnimationProgressOffset:
      return proto::BrushBehavior::TARGET_PAINT_ANIMATION_PROGRESS_OFFSET;
    case BrushBehavior::Target::kHueOffsetInRadians:
      return proto::BrushBehavior::TARGET_HUE_OFFSET_IN_RADIANS;
    case BrushBehavior::Target::kChromaMultiplier:
      return proto::BrushBehavior::TARGET_CHROMA_MULTIPLIER;
    case BrushBehavior::Target::kLightnessOffset:
      return proto::BrushBehavior::TARGET_LIGHTNESS_OFFSET;
    case BrushBehavior::Target::kOpacityMultiplier:
      return proto::BrushBehavior::TARGET_OPACITY_MULTIPLIER;
  }
  return proto::BrushBehavior::TARGET_UNSPECIFIED;
}

absl::StatusOr<BrushBehavior::Target> DecodeBrushBehaviorTarget(
    proto::BrushBehavior::Target target_proto) {
  switch (target_proto) {
    case proto::BrushBehavior::TARGET_WIDTH_MULTIPLIER:
      return BrushBehavior::Target::kWidthMultiplier;
    case proto::BrushBehavior::TARGET_HEIGHT_MULTIPLIER:
      return BrushBehavior::Target::kHeightMultiplier;
    case proto::BrushBehavior::TARGET_SIZE_MULTIPLIER:
      return BrushBehavior::Target::kSizeMultiplier;
    case proto::BrushBehavior::TARGET_SLANT_OFFSET_IN_RADIANS:
      return BrushBehavior::Target::kSlantOffsetInRadians;
    case proto::BrushBehavior::TARGET_PINCH_OFFSET:
      return BrushBehavior::Target::kPinchOffset;
    case proto::BrushBehavior::TARGET_ROTATION_OFFSET_IN_RADIANS:
      return BrushBehavior::Target::kRotationOffsetInRadians;
    case proto::BrushBehavior::TARGET_CORNER_ROUNDING_OFFSET:
      return BrushBehavior::Target::kCornerRoundingOffset;
    case proto::BrushBehavior::TARGET_HUE_OFFSET_IN_RADIANS:
      return BrushBehavior::Target::kHueOffsetInRadians;
    case proto::BrushBehavior::TARGET_CHROMA_MULTIPLIER:
      return BrushBehavior::Target::kChromaMultiplier;
    case proto::BrushBehavior::TARGET_LIGHTNESS_OFFSET:
      return BrushBehavior::Target::kLightnessOffset;
    case proto::BrushBehavior::TARGET_OPACITY_MULTIPLIER:
      return BrushBehavior::Target::kOpacityMultiplier;
    case proto::BrushBehavior::
        TARGET_POSITION_OFFSET_X_IN_MULTIPLES_OF_BRUSH_SIZE:
      return BrushBehavior::Target::kPositionOffsetXInMultiplesOfBrushSize;
    case proto::BrushBehavior::
        TARGET_POSITION_OFFSET_Y_IN_MULTIPLES_OF_BRUSH_SIZE:
      return BrushBehavior::Target::kPositionOffsetYInMultiplesOfBrushSize;
    case proto::BrushBehavior::
        TARGET_POSITION_OFFSET_FORWARD_IN_MULTIPLES_OF_BRUSH_SIZE:
      return BrushBehavior::Target::
          kPositionOffsetForwardInMultiplesOfBrushSize;
    case proto::BrushBehavior::
        TARGET_POSITION_OFFSET_LATERAL_IN_MULTIPLES_OF_BRUSH_SIZE:
      return BrushBehavior::Target::
          kPositionOffsetLateralInMultiplesOfBrushSize;
    case proto::BrushBehavior::TARGET_PAINT_ANIMATION_PROGRESS_OFFSET:
      return BrushBehavior::Target::kPaintAnimationProgressOffset;
    default:
      return absl::InvalidArgumentError(absl::StrCat(
          "invalid ink.proto.BrushBehavior.Target value: ", target_proto));
  }
}

proto::BrushBehavior::PolarTarget EncodeBrushBehaviorPolarTarget(
    BrushBehavior::PolarTarget target) {
  switch (target) {
    case BrushBehavior::PolarTarget::
        kPositionOffsetAbsoluteInRadiansAndMultiplesOfBrushSize:
      return proto::BrushBehavior::
          POLAR_POSITION_OFFSET_ABSOLUTE_IN_RADIANS_AND_MULTIPLES_OF_BRUSH_SIZE;
    case BrushBehavior::PolarTarget::
        kPositionOffsetRelativeInRadiansAndMultiplesOfBrushSize:
      return proto::BrushBehavior::
          POLAR_POSITION_OFFSET_RELATIVE_IN_RADIANS_AND_MULTIPLES_OF_BRUSH_SIZE;
  }
  return proto::BrushBehavior::POLAR_UNSPECIFIED;
}

absl::StatusOr<BrushBehavior::PolarTarget> DecodeBrushBehaviorPolarTarget(
    proto::BrushBehavior::PolarTarget target_proto) {
  switch (target_proto) {
    case proto::BrushBehavior::
        POLAR_POSITION_OFFSET_ABSOLUTE_IN_RADIANS_AND_MULTIPLES_OF_BRUSH_SIZE:
      return BrushBehavior::PolarTarget::
          kPositionOffsetAbsoluteInRadiansAndMultiplesOfBrushSize;
    case proto::BrushBehavior::
        POLAR_POSITION_OFFSET_RELATIVE_IN_RADIANS_AND_MULTIPLES_OF_BRUSH_SIZE:
      return BrushBehavior::PolarTarget::
          kPositionOffsetRelativeInRadiansAndMultiplesOfBrushSize;
    default:
      return absl::InvalidArgumentError(absl::StrCat(
          "invalid ink.proto.BrushBehavior.PolarTarget value: ", target_proto));
  }
}

proto::BrushBehavior::OutOfRange EncodeBrushBehaviorOutOfRange(
    BrushBehavior::OutOfRange out_of_range) {
  switch (out_of_range) {
    case BrushBehavior::OutOfRange::kClamp:
      return proto::BrushBehavior::OUT_OF_RANGE_CLAMP;
    case BrushBehavior::OutOfRange::kRepeat:
      return proto::BrushBehavior::OUT_OF_RANGE_REPEAT;
    case BrushBehavior::OutOfRange::kMirror:
      return proto::BrushBehavior::OUT_OF_RANGE_MIRROR;
  }
  return proto::BrushBehavior::OUT_OF_RANGE_UNSPECIFIED;
}

absl::StatusOr<BrushBehavior::OutOfRange> DecodeBrushBehaviorOutOfRange(
    proto::BrushBehavior::OutOfRange out_of_range_proto) {
  switch (out_of_range_proto) {
    case proto::BrushBehavior::OUT_OF_RANGE_CLAMP:
      return BrushBehavior::OutOfRange::kClamp;
    case proto::BrushBehavior::OUT_OF_RANGE_REPEAT:
      return BrushBehavior::OutOfRange::kRepeat;
    case proto::BrushBehavior::OUT_OF_RANGE_MIRROR:
      return BrushBehavior::OutOfRange::kMirror;
    default:
      return absl::InvalidArgumentError(
          absl::StrCat("invalid ink.proto.BrushBehavior.OutOfRange value: ",
                       out_of_range_proto));
  }
}

uint32_t EncodeBrushBehaviorEnabledToolTypes(
    BrushBehavior::EnabledToolTypes types) {
  return (types.unknown ? 1u << proto::CodedStrokeInputBatch::UNKNOWN_TYPE
                        : 0u) |
         (types.mouse ? 1u << proto::CodedStrokeInputBatch::MOUSE : 0u) |
         (types.touch ? 1u << proto::CodedStrokeInputBatch::TOUCH : 0u) |
         (types.stylus ? 1u << proto::CodedStrokeInputBatch::STYLUS : 0u);
}

BrushBehavior::EnabledToolTypes DecodeBrushBehaviorEnabledToolTypes(
    uint32_t types) {
  return BrushBehavior::EnabledToolTypes{
      .unknown =
          (types & (1u << proto::CodedStrokeInputBatch::UNKNOWN_TYPE)) != 0,
      .mouse = (types & (1u << proto::CodedStrokeInputBatch::MOUSE)) != 0,
      .touch = (types & (1u << proto::CodedStrokeInputBatch::TOUCH)) != 0,
      .stylus = (types & (1u << proto::CodedStrokeInputBatch::STYLUS)) != 0,
  };
}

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

proto::PredefinedEasingFunction EncodeEasingFunctionPredefined(
    EasingFunction::Predefined predefined) {
  switch (predefined) {
    case EasingFunction::Predefined::kLinear:
      return proto::PredefinedEasingFunction::PREDEFINED_EASING_LINEAR;
    case EasingFunction::Predefined::kEase:
      return proto::PredefinedEasingFunction::PREDEFINED_EASING_EASE;
    case EasingFunction::Predefined::kEaseIn:
      return proto::PredefinedEasingFunction::PREDEFINED_EASING_EASE_IN;
    case EasingFunction::Predefined::kEaseOut:
      return proto::PredefinedEasingFunction::PREDEFINED_EASING_EASE_OUT;
    case EasingFunction::Predefined::kEaseInOut:
      return proto::PredefinedEasingFunction::PREDEFINED_EASING_EASE_IN_OUT;
    case EasingFunction::Predefined::kStepStart:
      return proto::PredefinedEasingFunction::PREDEFINED_EASING_STEP_START;
    case EasingFunction::Predefined::kStepEnd:
      return proto::PredefinedEasingFunction::PREDEFINED_EASING_STEP_END;
  }
  return proto::PredefinedEasingFunction::PREDEFINED_EASING_UNSPECIFIED;
}

absl::StatusOr<EasingFunction::Predefined> DecodeEasingFunctionPredefined(
    proto::PredefinedEasingFunction predefined_proto) {
  switch (predefined_proto) {
    case proto::PredefinedEasingFunction::PREDEFINED_EASING_LINEAR:
      return EasingFunction::Predefined::kLinear;
    case proto::PredefinedEasingFunction::PREDEFINED_EASING_EASE:
      return EasingFunction::Predefined::kEase;
    case proto::PredefinedEasingFunction::PREDEFINED_EASING_EASE_IN:
      return EasingFunction::Predefined::kEaseIn;
    case proto::PredefinedEasingFunction::PREDEFINED_EASING_EASE_OUT:
      return EasingFunction::Predefined::kEaseOut;
    case proto::PredefinedEasingFunction::PREDEFINED_EASING_EASE_IN_OUT:
      return EasingFunction::Predefined::kEaseInOut;
    case proto::PredefinedEasingFunction::PREDEFINED_EASING_STEP_START:
      return EasingFunction::Predefined::kStepStart;
    case proto::PredefinedEasingFunction::PREDEFINED_EASING_STEP_END:
      return EasingFunction::Predefined::kStepEnd;
    default:
      return absl::InvalidArgumentError(
          absl::StrCat("invalid ink.proto.PredefinedEasingFunction value: ",
                       predefined_proto));
  }
}

void EncodeEasingFunctionCubicBezier(
    const EasingFunction::CubicBezier& cubic_bezier,
    proto::CubicBezierEasingFunction& cubic_bezier_proto_out) {
  cubic_bezier_proto_out.set_x1(cubic_bezier.x1);
  cubic_bezier_proto_out.set_y1(cubic_bezier.y1);
  cubic_bezier_proto_out.set_x2(cubic_bezier.x2);
  cubic_bezier_proto_out.set_y2(cubic_bezier.y2);
}

EasingFunction::CubicBezier DecodeEasingFunctionCubicBezier(
    proto::CubicBezierEasingFunction cubic_bezier_proto) {
  return EasingFunction::CubicBezier{
      .x1 = cubic_bezier_proto.x1(),
      .y1 = cubic_bezier_proto.y1(),
      .x2 = cubic_bezier_proto.x2(),
      .y2 = cubic_bezier_proto.y2(),
  };
}

void EncodeEasingFunctionLinear(const EasingFunction::Linear& linear,
                                proto::LinearEasingFunction& linear_proto_out) {
  linear_proto_out.clear_x();
  linear_proto_out.clear_y();
  linear_proto_out.mutable_x()->Reserve(linear.points.size());
  linear_proto_out.mutable_y()->Reserve(linear.points.size());
  for (Point point : linear.points) {
    linear_proto_out.add_x(point.x);
    linear_proto_out.add_y(point.y);
  }
}

absl::StatusOr<EasingFunction::Linear> DecodeEasingFunctionLinear(
    proto::LinearEasingFunction linear_proto) {
  if (linear_proto.x_size() != linear_proto.y_size()) {
    return absl::InvalidArgumentError(
        "x and y fields of LinearEasingFunction must have the same length");
  }
  std::vector<Point> points;
  points.reserve(linear_proto.x_size());
  for (int i = 0; i < linear_proto.x_size(); ++i) {
    points.push_back({linear_proto.x(i), linear_proto.y(i)});
  }
  return EasingFunction::Linear{std::move(points)};
}

proto::StepPosition EncodeStepPosition(
    EasingFunction::StepPosition step_position) {
  switch (step_position) {
    case EasingFunction::StepPosition::kJumpStart:
      return proto::StepPosition::STEP_POSITION_JUMP_START;
    case EasingFunction::StepPosition::kJumpEnd:
      return proto::StepPosition::STEP_POSITION_JUMP_END;
    case EasingFunction::StepPosition::kJumpNone:
      return proto::StepPosition::STEP_POSITION_JUMP_NONE;
    case EasingFunction::StepPosition::kJumpBoth:
      return proto::StepPosition::STEP_POSITION_JUMP_BOTH;
  }
  return proto::StepPosition::STEP_POSITION_UNSPECIFIED;
}

void EncodeEasingFunctionSteps(const EasingFunction::Steps& steps,
                               proto::StepsEasingFunction& steps_proto_out) {
  steps_proto_out.set_step_count(steps.step_count);
  steps_proto_out.set_step_position(EncodeStepPosition(steps.step_position));
}

absl::StatusOr<EasingFunction::StepPosition> DecodeStepPosition(
    proto::StepPosition step_position_proto) {
  switch (step_position_proto) {
    case proto::StepPosition::STEP_POSITION_JUMP_END:
      return EasingFunction::StepPosition::kJumpEnd;
    case proto::StepPosition::STEP_POSITION_JUMP_START:
      return EasingFunction::StepPosition::kJumpStart;
    case proto::StepPosition::STEP_POSITION_JUMP_NONE:
      return EasingFunction::StepPosition::kJumpNone;
    case proto::StepPosition::STEP_POSITION_JUMP_BOTH:
      return EasingFunction::StepPosition::kJumpBoth;
    case proto::StepPosition::STEP_POSITION_UNSPECIFIED:
    default:
      return absl::InvalidArgumentError(absl::StrCat(
          "invalid ink.proto.StepPosition value: ", step_position_proto));
  }
}

absl::StatusOr<EasingFunction::Steps> DecodeEasingFunctionSteps(
    proto::StepsEasingFunction steps_proto) {
  ABSL_ASSIGN_OR_RETURN(auto step_position,
                        DecodeStepPosition(steps_proto.step_position()));
  return EasingFunction::Steps{
      .step_count = steps_proto.step_count(),
      .step_position = step_position,
  };
}

void EncodeEasingFunction(EasingFunction::Predefined predefined,
                          proto::BrushBehavior::ResponseNode& node_proto_out) {
  node_proto_out.set_predefined_response_curve(
      EncodeEasingFunctionPredefined(predefined));
}

void EncodeEasingFunction(const EasingFunction::CubicBezier& cubic_bezier,
                          proto::BrushBehavior::ResponseNode& node_proto_out) {
  EncodeEasingFunctionCubicBezier(
      cubic_bezier, *node_proto_out.mutable_cubic_bezier_response_curve());
}

void EncodeEasingFunction(const EasingFunction::Linear& linear,
                          proto::BrushBehavior::ResponseNode& node_proto_out) {
  EncodeEasingFunctionLinear(linear,
                             *node_proto_out.mutable_linear_response_curve());
}

void EncodeEasingFunction(const EasingFunction::Steps& steps,
                          proto::BrushBehavior::ResponseNode& node_proto_out) {
  EncodeEasingFunctionSteps(steps,
                            *node_proto_out.mutable_steps_response_curve());
}

void EncodeBrushBehaviorNode(const BrushBehavior::SourceNode& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  proto::BrushBehavior::SourceNode* source_node_proto =
      node_proto_out.mutable_source_node();
  source_node_proto->set_source(EncodeBrushBehaviorSource(node.source));
  source_node_proto->set_source_out_of_range_behavior(
      EncodeBrushBehaviorOutOfRange(node.source_out_of_range_behavior));
  source_node_proto->set_source_value_range_start(node.source_value_range[0]);
  source_node_proto->set_source_value_range_end(node.source_value_range[1]);
}

void EncodeBrushBehaviorNode(const BrushBehavior::ConstantNode& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  node_proto_out.mutable_constant_node()->set_value(node.value);
}

void EncodeBrushBehaviorNode(const BrushBehavior::NoiseNode& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  proto::BrushBehavior::NoiseNode* noise_node_proto =
      node_proto_out.mutable_noise_node();
  noise_node_proto->set_seed(node.seed);
  noise_node_proto->set_vary_over(
      EncodeBrushBehaviorProgressDomain(node.vary_over));
  noise_node_proto->set_base_period(node.base_period);
}

void EncodeBrushBehaviorNode(const BrushBehavior::ToolTypeFilterNode& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  node_proto_out.mutable_tool_type_filter_node()->set_enabled_tool_types(
      EncodeBrushBehaviorEnabledToolTypes(node.enabled_tool_types));
}

void EncodeBrushBehaviorNode(const BrushBehavior::DampingNode& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  proto::BrushBehavior::DampingNode* damping_node_proto =
      node_proto_out.mutable_damping_node();
  damping_node_proto->set_damp_over(
      EncodeBrushBehaviorProgressDomain(node.damp_over));
  damping_node_proto->set_strength(node.strength);
}

void EncodeBrushBehaviorNode(const BrushBehavior::ResponseNode& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  std::visit(
      [&node_proto_out](const auto& params) {
        EncodeEasingFunction(params, *node_proto_out.mutable_response_node());
      },
      node.response_curve.parameters);
}

void EncodeBrushBehaviorNode(const BrushBehavior::BinaryOpNode& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  node_proto_out.mutable_binary_op_node()->set_operation(
      EncodeBrushBehaviorBinaryOp(node.operation));
}

void EncodeBrushBehaviorNode(const BrushBehavior::InterpolationNode& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  proto::BrushBehavior::InterpolationNode* interpolation_node_proto =
      node_proto_out.mutable_interpolation_node();
  interpolation_node_proto->set_interpolation(
      EncodeBrushBehaviorInterpolation(node.interpolation));
}

void EncodeBrushBehaviorNode(const BrushBehavior::IntegralNode& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  proto::BrushBehavior::IntegralNode* integral_node_proto =
      node_proto_out.mutable_integral_node();
  integral_node_proto->set_integrate_over(
      EncodeBrushBehaviorProgressDomain(node.integrate_over));
  integral_node_proto->set_integral_out_of_range_behavior(
      EncodeBrushBehaviorOutOfRange(node.integral_out_of_range_behavior));
  integral_node_proto->set_integral_value_range_start(
      node.integral_value_range[0]);
  integral_node_proto->set_integral_value_range_end(
      node.integral_value_range[1]);
}

void EncodeBrushBehaviorNode(const BrushBehavior::TargetNode& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  proto::BrushBehavior::TargetNode* target_node_proto =
      node_proto_out.mutable_target_node();
  target_node_proto->set_target(EncodeBrushBehaviorTarget(node.target));
  target_node_proto->set_target_modifier_range_start(
      node.target_modifier_range[0]);
  target_node_proto->set_target_modifier_range_end(
      node.target_modifier_range[1]);
}

void EncodeBrushBehaviorNode(const BrushBehavior::PolarTargetNode& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  proto::BrushBehavior::PolarTargetNode* target_node_proto =
      node_proto_out.mutable_polar_target_node();
  target_node_proto->set_target(EncodeBrushBehaviorPolarTarget(node.target));
  target_node_proto->set_angle_range_start(node.angle_range[0]);
  target_node_proto->set_angle_range_end(node.angle_range[1]);
  target_node_proto->set_magnitude_range_start(node.magnitude_range[0]);
  target_node_proto->set_magnitude_range_end(node.magnitude_range[1]);
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorSourceNode(
    const proto::BrushBehavior::SourceNode& node_proto) {
  std::array<float, 2> source_value_range = {
      node_proto.source_value_range_start(),
      node_proto.source_value_range_end()};

  ABSL_ASSIGN_OR_RETURN(
      BrushBehavior::Source source,
      DecodeBrushBehaviorSource(node_proto.source(), source_value_range));

  ABSL_ASSIGN_OR_RETURN(
      BrushBehavior::OutOfRange source_out_of_range_behavior,
      DecodeBrushBehaviorOutOfRange(node_proto.source_out_of_range_behavior()));

  return BrushBehavior::SourceNode{
      .source = source,
      .source_out_of_range_behavior = source_out_of_range_behavior,
      .source_value_range = source_value_range,
  };
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorConstantNode(
    const proto::BrushBehavior::ConstantNode& node_proto) {
  return BrushBehavior::ConstantNode{.value = node_proto.value()};
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorNoiseNode(
    const proto::BrushBehavior::NoiseNode& node_proto) {
  ABSL_ASSIGN_OR_RETURN(
      BrushBehavior::ProgressDomain vary_over,
      DecodeBrushBehaviorProgressDomain(node_proto.vary_over()));
  return BrushBehavior::NoiseNode{
      .seed = node_proto.seed(),
      .vary_over = vary_over,
      .base_period = node_proto.base_period(),
  };
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorResponseNode(
    const proto::BrushBehavior::ResponseNode& node_proto) {
  EasingFunction function;
  switch (node_proto.response_curve_case()) {
    case proto::BrushBehavior::ResponseNode::RESPONSE_CURVE_NOT_SET:
      return absl::InvalidArgumentError(
          "ink.proto.BrushBehavior.ResponseNode must specify a response_curve");
    case proto::BrushBehavior::ResponseNode::kPredefinedResponseCurve: {
      ABSL_ASSIGN_OR_RETURN(EasingFunction::Predefined predefined,
                            DecodeEasingFunctionPredefined(
                                node_proto.predefined_response_curve()));
      function.parameters = predefined;
    } break;
    case proto::BrushBehavior::ResponseNode::kCubicBezierResponseCurve:
      function.parameters = DecodeEasingFunctionCubicBezier(
          node_proto.cubic_bezier_response_curve());
      break;
    case proto::BrushBehavior::ResponseNode::kLinearResponseCurve: {
      ABSL_ASSIGN_OR_RETURN(
          EasingFunction::Linear linear,
          DecodeEasingFunctionLinear(node_proto.linear_response_curve()));
      function.parameters = linear;
    } break;
    case proto::BrushBehavior::ResponseNode::kStepsResponseCurve: {
      ABSL_ASSIGN_OR_RETURN(
          EasingFunction::Steps steps,
          DecodeEasingFunctionSteps(node_proto.steps_response_curve()));
      function.parameters = steps;
    } break;
  }
  return BrushBehavior::ResponseNode{.response_curve = std::move(function)};
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorToolTypeFilterNode(
    const proto::BrushBehavior::ToolTypeFilterNode& node_proto) {
  return BrushBehavior::ToolTypeFilterNode{
      .enabled_tool_types =
          DecodeBrushBehaviorEnabledToolTypes(node_proto.enabled_tool_types())};
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorDampingNode(
    const proto::BrushBehavior::DampingNode& node_proto) {
  ABSL_ASSIGN_OR_RETURN(
      BrushBehavior::ProgressDomain damp_over,
      DecodeBrushBehaviorProgressDomain(node_proto.damp_over()));

  return BrushBehavior::DampingNode{
      .damp_over = damp_over,
      .strength = node_proto.strength(),
  };
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorBinaryOpNode(
    proto::BrushBehavior::BinaryOpNode node_proto) {
  ABSL_ASSIGN_OR_RETURN(BrushBehavior::BinaryOp binary_op,
                        DecodeBrushBehaviorBinaryOp(node_proto.operation()));
  return BrushBehavior::BinaryOpNode{.operation = binary_op};
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorInterpolationNode(
    const proto::BrushBehavior::InterpolationNode& node_proto) {
  ABSL_ASSIGN_OR_RETURN(
      BrushBehavior::Interpolation interpolation,
      DecodeBrushBehaviorInterpolation(node_proto.interpolation()));
  return BrushBehavior::InterpolationNode{.interpolation = interpolation};
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorIntegralNode(
    const proto::BrushBehavior::IntegralNode& node_proto) {
  ABSL_ASSIGN_OR_RETURN(
      BrushBehavior::ProgressDomain integrate_over,
      DecodeBrushBehaviorProgressDomain(node_proto.integrate_over()));

  ABSL_ASSIGN_OR_RETURN(
      BrushBehavior::OutOfRange integral_out_of_range_behavior,
      DecodeBrushBehaviorOutOfRange(
          node_proto.integral_out_of_range_behavior()));

  return BrushBehavior::IntegralNode{
      .integrate_over = integrate_over,
      .integral_out_of_range_behavior = integral_out_of_range_behavior,
      .integral_value_range = {node_proto.integral_value_range_start(),
                               node_proto.integral_value_range_end()},
  };
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorTargetNode(
    const proto::BrushBehavior::TargetNode& node_proto) {
  ABSL_ASSIGN_OR_RETURN(BrushBehavior::Target target,
                        DecodeBrushBehaviorTarget(node_proto.target()));

  return BrushBehavior::TargetNode{
      .target = target,
      .target_modifier_range = {node_proto.target_modifier_range_start(),
                                node_proto.target_modifier_range_end()},
  };
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorPolarTargetNode(
    const proto::BrushBehavior::PolarTargetNode& node_proto) {
  ABSL_ASSIGN_OR_RETURN(BrushBehavior::PolarTarget target,
                        DecodeBrushBehaviorPolarTarget(node_proto.target()));

  return BrushBehavior::PolarTargetNode{
      .target = target,
      .angle_range = {node_proto.angle_range_start(),
                      node_proto.angle_range_end()},
      .magnitude_range = {node_proto.magnitude_range_start(),
                          node_proto.magnitude_range_end()},
  };
}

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

// An `EncodedTextureIdProvider` implementation that writes client texture IDs
// unchanged (used by `EncodeBrushPaint` and `EncodeBrushCoat`). Defined as a
// free function rather than an `EncodedTextureIdProvider` (`std::function`)
// variable because `std::function` is not trivially destructible.
std::string EncodedTextureIdUnchanged(absl::string_view client_texture_id) {
  return std::string(client_texture_id);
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
    //   ../brush/brush_paint.cc:animation_defaults,
    //   proto/brush_family.proto:animation_defaults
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
    const EncodedTextureIdProvider& get_encoded_texture_id,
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
    ClientTextureIdProvider get_client_texture_id) {
  ABSL_ASSIGN_OR_RETURN(auto origin,
                        DecodeBrushPaintTextureOrigin(layer_proto.origin()));
  ABSL_ASSIGN_OR_RETURN(auto size_unit,
                        DecodeBrushPaintSizeUnit(layer_proto.size_unit()));
  ABSL_ASSIGN_OR_RETURN(auto wrap_x,
                        DecodeBrushPaintWrap(layer_proto.wrap_x()));
  ABSL_ASSIGN_OR_RETURN(auto wrap_y,
                        DecodeBrushPaintWrap(layer_proto.wrap_y()));
  ABSL_ASSIGN_OR_RETURN(auto blend_mode,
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
    ClientTextureIdProvider get_client_texture_id) {
  ABSL_ASSIGN_OR_RETURN(auto origin,
                        DecodeBrushPaintTextureOrigin(tiling_proto.origin()));
  ABSL_ASSIGN_OR_RETURN(auto size_unit,
                        DecodeBrushPaintSizeUnit(tiling_proto.size_unit()));
  ABSL_ASSIGN_OR_RETURN(auto wrap_x,
                        DecodeBrushPaintWrap(tiling_proto.wrap_x()));
  ABSL_ASSIGN_OR_RETURN(auto wrap_y,
                        DecodeBrushPaintWrap(tiling_proto.wrap_y()));
  ABSL_ASSIGN_OR_RETURN(auto blend_mode,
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
    ClientTextureIdProvider get_client_texture_id) {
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
    ClientTextureIdProvider get_client_texture_id) {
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
    ClientTextureIdProvider get_client_texture_id) {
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
    ClientTextureIdProvider get_client_texture_id) {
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

void EncodeBrushFamilyInputModel(
    const BrushFamily::PassthroughModel& model,
    proto::BrushFamily::InputModel& model_proto_out) {
  model_proto_out.mutable_passthrough_model();  // no fields to set
}

void EncodeBrushFamilyInputModel(
    const BrushFamily::SlidingWindowModel& model,
    proto::BrushFamily::InputModel& model_proto_out) {
  proto::BrushFamily::SlidingWindowModel* sliding_window_model =
      model_proto_out.mutable_sliding_window_model();
  sliding_window_model->set_window_size_seconds(model.window_size.ToSeconds());
  sliding_window_model->set_experimental_upsampling_period_seconds(
      model.upsampling_period.ToSeconds());
}

void EncodeBrushFamilyInputModel(
    const BrushFamily::InputModel& input_model,
    proto::BrushFamily::InputModel& model_proto_out) {
  std::visit(
      [&model_proto_out](const auto& model) {
        EncodeBrushFamilyInputModel(model, model_proto_out);
      },
      input_model);
}

absl::StatusOr<BrushFamily::InputModel> DecodeBrushFamilyInputModel(
    const proto::BrushFamily::InputModel& model_proto) {
  switch (model_proto.input_model_case()) {
    case proto::BrushFamily::InputModel::kPassthroughModel:
      return BrushFamily::PassthroughModel{};
    case proto::BrushFamily::InputModel::kSlidingWindowModel:
      return BrushFamily::SlidingWindowModel{
          .window_size = Duration32::Seconds(
              model_proto.sliding_window_model().window_size_seconds()),
          .upsampling_period = Duration32::Seconds(
              model_proto.sliding_window_model()
                  .experimental_upsampling_period_seconds()),
      };
    case proto::BrushFamily::InputModel::INPUT_MODEL_NOT_SET:
      break;
  }
  // If no input model is set, then either this brush proto is so old that it
  // predates the input model field, or it is using an older input model that
  // was later deprecated and removed. Either way, rather than reject the proto
  // and render the brush unloadable, just use the default input model.
  return BrushFamily::DefaultInputModel();
}

void EncodeBrushPaintAtVersion(
    Version version, const BrushPaint& paint,
    const EncodedTextureIdProvider& get_encoded_texture_id,
    proto::BrushPaint& paint_proto_out) {
  paint_proto_out.mutable_texture_layers()->Clear();
  paint_proto_out.mutable_texture_layers()->Reserve(
      paint.texture_layers.size());
  for (const BrushPaint::TextureLayer& layer : paint.texture_layers) {
    EncodeBrushPaintTextureLayerAtVersion(
        version, layer, get_encoded_texture_id,
        *paint_proto_out.add_texture_layers());
  }
  for (const ColorFunction& color_function : paint.color_functions) {
    EncodeColorFunction(color_function, *paint_proto_out.add_color_functions());
  }
  paint_proto_out.set_self_overlap(
      EncodeBrushPaintSelfOverlap(paint.self_overlap));
}

void EncodeBrushCoatAtVersion(
    Version version, const BrushCoat& coat,
    const EncodedTextureIdProvider& get_encoded_texture_id,
    proto::BrushCoat& coat_proto_out) {
  EncodeBrushTip(coat.tip, *coat_proto_out.mutable_tip());
  coat_proto_out.mutable_paint_preferences()->Clear();
  coat_proto_out.mutable_paint_preferences()->Reserve(
      coat.paint_preferences.size());
  for (const BrushPaint& paint : coat.paint_preferences) {
    EncodeBrushPaintAtVersion(version, paint, get_encoded_texture_id,
                              *coat_proto_out.add_paint_preferences());
  }
}

}  // namespace

void EncodeBrushBehaviorNode(const BrushBehavior::Node& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  std::visit(
      [&node_proto_out](const auto& node) {
        EncodeBrushBehaviorNode(node, node_proto_out);
      },
      node);
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorNodeUnvalidated(
    const proto::BrushBehavior::Node& node_proto) {
  switch (node_proto.node_case()) {
    case proto::BrushBehavior::Node::kSourceNode:
      return DecodeBrushBehaviorSourceNode(node_proto.source_node());
    case proto::BrushBehavior::Node::kConstantNode:
      return DecodeBrushBehaviorConstantNode(node_proto.constant_node());
    case proto::BrushBehavior::Node::kNoiseNode:
      return DecodeBrushBehaviorNoiseNode(node_proto.noise_node());
    case proto::BrushBehavior::Node::kToolTypeFilterNode:
      return DecodeBrushBehaviorToolTypeFilterNode(
          node_proto.tool_type_filter_node());
    case proto::BrushBehavior::Node::kDampingNode:
      return DecodeBrushBehaviorDampingNode(node_proto.damping_node());
    case proto::BrushBehavior::Node::kResponseNode:
      return DecodeBrushBehaviorResponseNode(node_proto.response_node());
    case proto::BrushBehavior::Node::kBinaryOpNode:
      return DecodeBrushBehaviorBinaryOpNode(node_proto.binary_op_node());
    case proto::BrushBehavior::Node::kInterpolationNode:
      return DecodeBrushBehaviorInterpolationNode(
          node_proto.interpolation_node());
    case proto::BrushBehavior::Node::kIntegralNode:
      return DecodeBrushBehaviorIntegralNode(node_proto.integral_node());
    case proto::BrushBehavior::Node::kTargetNode:
      return DecodeBrushBehaviorTargetNode(node_proto.target_node());
    case proto::BrushBehavior::Node::kPolarTargetNode:
      return DecodeBrushBehaviorPolarTargetNode(node_proto.polar_target_node());
    case proto::BrushBehavior::Node::NODE_NOT_SET:
      break;
  }
  return absl::InvalidArgumentError(
      "ink.proto.BrushBehavior.Node must specify a node");
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorNode(
    const proto::BrushBehavior::Node& node_proto) {
  ABSL_ASSIGN_OR_RETURN(BrushBehavior::Node node,
                        DecodeBrushBehaviorNodeUnvalidated(node_proto));
  ABSL_RETURN_IF_ERROR(brush_internal::ValidateBrushBehaviorNode(node));
  return node;
}

void EncodeBrushPaint(const BrushPaint& paint,
                      proto::BrushPaint& paint_proto_out) {
  Version version = brush_internal::CalculateMinimumRequiredVersion(paint);
  EncodeBrushPaintAtVersion(version, paint, EncodedTextureIdUnchanged,
                            paint_proto_out);
}

absl::StatusOr<BrushPaint> DecodeBrushPaint(
    const proto::BrushPaint& paint_proto,
    ClientTextureIdProvider get_client_texture_id) {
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

void EncodeBrushTip(const BrushTip& tip, proto::BrushTip& tip_proto_out) {
  tip_proto_out.set_scale_x(tip.scale.x);
  tip_proto_out.set_scale_y(tip.scale.y);
  tip_proto_out.set_corner_rounding(tip.corner_rounding);
  tip_proto_out.set_slant_radians(tip.slant.ValueInRadians());
  tip_proto_out.set_pinch(tip.pinch);
  tip_proto_out.set_rotation_radians(tip.rotation.ValueInRadians());
  tip_proto_out.set_particle_gap_distance_scale(
      tip.particle_gap_distance_scale);
  tip_proto_out.set_particle_gap_duration_seconds(
      tip.particle_gap_duration.ToSeconds());

  tip_proto_out.mutable_behaviors()->Clear();
  tip_proto_out.mutable_behaviors()->Reserve(tip.behaviors.size());
  for (const BrushBehavior& behavior : tip.behaviors) {
    EncodeBrushBehavior(behavior, *tip_proto_out.add_behaviors());
  }
}

absl::StatusOr<BrushTip> DecodeBrushTip(const proto::BrushTip& tip_proto) {
  std::vector<BrushBehavior> behaviors;
  behaviors.reserve(tip_proto.behaviors_size());
  for (const proto::BrushBehavior& behavior_proto : tip_proto.behaviors()) {
    ABSL_ASSIGN_OR_RETURN(BrushBehavior behavior,
                          DecodeBrushBehavior(behavior_proto));
    behaviors.push_back(std::move(behavior));
  }
  BrushTip tip = {.behaviors = std::move(behaviors)};
  if (tip_proto.has_scale_x()) {
    tip.scale.x = tip_proto.scale_x();
  }
  if (tip_proto.has_scale_y()) {
    tip.scale.y = tip_proto.scale_y();
  }
  if (tip_proto.has_corner_rounding()) {
    tip.corner_rounding = tip_proto.corner_rounding();
  }
  if (tip_proto.has_slant_radians()) {
    tip.slant = Angle::Radians(tip_proto.slant_radians());
  }
  if (tip_proto.has_pinch()) {
    tip.pinch = tip_proto.pinch();
  }
  if (tip_proto.has_rotation_radians()) {
    tip.rotation = Angle::Radians(tip_proto.rotation_radians());
  }
  if (tip_proto.has_particle_gap_distance_scale()) {
    tip.particle_gap_distance_scale = tip_proto.particle_gap_distance_scale();
  }
  if (tip_proto.has_particle_gap_duration_seconds()) {
    tip.particle_gap_duration =
        Duration32::Seconds(tip_proto.particle_gap_duration_seconds());
  }
  ABSL_RETURN_IF_ERROR(brush_internal::ValidateBrushTip(tip));
  return tip;
}

void EncodeBrushBehavior(const BrushBehavior& behavior,
                         proto::BrushBehavior& behavior_proto_out) {
  behavior_proto_out.clear_nodes();
  for (const BrushBehavior::Node& node : behavior.nodes) {
    EncodeBrushBehaviorNode(node, *behavior_proto_out.add_nodes());
  }

  if (behavior.developer_comment.empty()) {
    behavior_proto_out.clear_developer_comment();
  } else {
    behavior_proto_out.set_developer_comment(behavior.developer_comment);
  }
}

absl::StatusOr<BrushBehavior> DecodeBrushBehavior(
    const proto::BrushBehavior& behavior_proto) {
  std::vector<BrushBehavior::Node> nodes;
  nodes.reserve(behavior_proto.nodes_size());
  for (const proto::BrushBehavior::Node& node_proto : behavior_proto.nodes()) {
    ABSL_ASSIGN_OR_RETURN(BrushBehavior::Node node,
                          DecodeBrushBehaviorNode(node_proto));
    nodes.push_back(std::move(node));
  }
  BrushBehavior behavior = {
      .nodes = std::move(nodes),
      .developer_comment = behavior_proto.developer_comment(),
  };
  ABSL_RETURN_IF_ERROR(brush_internal::ValidateBrushBehavior(behavior));
  return behavior;
}

void EncodeBrushCoat(const BrushCoat& coat, proto::BrushCoat& coat_proto_out) {
  Version version = brush_internal::CalculateMinimumRequiredVersion(coat);
  EncodeBrushCoatAtVersion(version, coat, EncodedTextureIdUnchanged,
                           coat_proto_out);
}

absl::StatusOr<BrushCoat> DecodeBrushCoat(
    const proto::BrushCoat& coat_proto,
    ClientTextureIdProvider get_client_texture_id) {
  ABSL_ASSIGN_OR_RETURN(BrushTip tip, DecodeBrushTip(coat_proto.tip()));

  absl::InlinedVector<BrushPaint, 1> paint_preferences;
  paint_preferences.reserve(coat_proto.paint_preferences_size());
  for (const proto::BrushPaint& paint_proto : coat_proto.paint_preferences()) {
    ABSL_ASSIGN_OR_RETURN(BrushPaint paint,
                          DecodeBrushPaint(paint_proto, get_client_texture_id));
    paint_preferences.push_back(std::move(paint));
  }

  if (paint_preferences.empty()) {
    paint_preferences.push_back(BrushPaint{});
  }

  auto coat = BrushCoat{.tip = std::move(tip),
                        .paint_preferences = std::move(paint_preferences)};
  ABSL_RETURN_IF_ERROR(brush_internal::ValidateBrushCoat(coat));
  return coat;
}

void EncodeBrushFamilyTextureMap(
    const BrushFamily& family,
    google::protobuf::Map<std::string, std::string>& texture_id_to_bitmap_out,
    TextureBitmapProvider get_bitmap,
    EncodedTextureIdProvider get_encoded_texture_id) {
  texture_id_to_bitmap_out.clear();
  // The set of texture ids for which we have already called get_bitmap().
  absl::flat_hash_set<std::string> seen_ids;
  for (const BrushCoat& coat : family.GetCoats()) {
    for (const BrushPaint& paint : coat.paint_preferences) {
      for (const BrushPaint::TextureLayer& layer : paint.texture_layers) {
        const std::string& client_texture_id = std::visit(
            [](const auto& layer) { return layer.client_texture_id; }, layer);
        if (seen_ids.find(client_texture_id) != seen_ids.end()) {
          continue;
        }

        std::optional<std::string> bitmap = get_bitmap(client_texture_id);
        seen_ids.insert(client_texture_id);
        if (!bitmap.has_value()) {
          continue;
        }

        texture_id_to_bitmap_out.insert(
            {get_encoded_texture_id(client_texture_id), *bitmap});
      }
    }
  }
}

// Explicitly does not inspect `opaque_decoded_proto_bytes_with_fallbacks`.
// Nor does it populate `newer_brush_families`. This is the responsibility of
// the caller, either `EncodeBrushFamily` or `EncodeMultipleBrushFamilies`.
void EncodeSingleBrushFamily(const BrushFamily& family,
                             proto::BrushFamily& family_proto_out,
                             TextureBitmapProvider get_bitmap,
                             EncodedTextureIdProvider get_encoded_texture_id) {
  family_proto_out.Clear();

  // kDevelopment brush families are not portable. It is OK to serialize them,
  // though, since they cannot be deserialized without opting in to the risk via
  // `max_version`. Consumers of the serialization format may
  // choose to accept development versions (with undefined behavior) or not.
  Version version = family.CalculateMinimumRequiredVersion();
  family_proto_out.set_min_version(version.value());

  EncodeBrushFamilyTextureMap(family,
                              *family_proto_out.mutable_texture_id_to_bitmap(),
                              get_bitmap, get_encoded_texture_id);
  absl::Span<const BrushCoat> coats = family.GetCoats();
  family_proto_out.mutable_coats()->Reserve(coats.size());
  for (const BrushCoat& coat : coats) {
    EncodeBrushCoatAtVersion(version, coat, get_encoded_texture_id,
                             *family_proto_out.add_coats());
  }

  EncodeBrushFamilyInputModel(family.GetInputModel(),
                              *family_proto_out.mutable_input_model());

  const BrushFamily::Metadata& metadata = family.GetMetadata();
  if (metadata.client_brush_family_id.empty()) {
    family_proto_out.clear_client_brush_family_id();
  } else {
    family_proto_out.set_client_brush_family_id(
        metadata.client_brush_family_id);
  }
  if (metadata.developer_comment.empty()) {
    family_proto_out.clear_developer_comment();
  } else {
    family_proto_out.set_developer_comment(metadata.developer_comment);
  }
}

namespace {

template <typename T>
void EncodeMultipleBrushFamiliesInternal(
    const std::vector<T>& families, proto::BrushFamily& family_proto_out,
    TextureBitmapProvider get_bitmap,
    EncodedTextureIdProvider get_encoded_texture_id) {
  if (families.empty()) {
    return;
  }
  // First, serialize all the brush families into a vector of protos.
  std::vector<proto::BrushFamily> family_protos;
  family_protos.reserve(families.size());
  absl::flat_hash_set<int32_t> seen_versions;
  for (const BrushFamily& family : families) {
    int32_t version = family.CalculateMinimumRequiredVersion().value();
    if (!seen_versions.insert(version).second) {
      // Skip duplicate versions.
      continue;
    }

    proto::BrushFamily family_proto;
    EncodeSingleBrushFamily(family, family_proto, get_bitmap,
                            get_encoded_texture_id);
    family_protos.push_back(std::move(family_proto));
  }
  // Find the lowest versioned brush family, and pack the others into its
  // `newer_brush_families` field, in order from lowest to highest version.
  // Decoding does not depend on the order, but sorting ensures that a given set
  // of brush families will always be serialized in exactly the same way.
  absl::c_sort(family_protos,
               [](const proto::BrushFamily& a, const proto::BrushFamily& b) {
                 return a.min_version() < b.min_version();
               });
  family_proto_out = family_protos[0];
  for (const proto::BrushFamily& family_proto : family_protos) {
    // Don't pack the top-level brush family into itself.
    if (family_proto.min_version() == family_proto_out.min_version()) {
      continue;
    }
    *family_proto_out.add_newer_brush_families() = family_proto;
  }
}

}  // namespace

void EncodeMultipleBrushFamilies(
    const std::vector<std::reference_wrapper<const BrushFamily>>& families,
    proto::BrushFamily& family_proto_out, TextureBitmapProvider get_bitmap,
    EncodedTextureIdProvider get_encoded_texture_id) {
  EncodeMultipleBrushFamiliesInternal(families, family_proto_out, get_bitmap,
                                      get_encoded_texture_id);
}

void EncodeMultipleBrushFamilies(
    const std::vector<BrushFamily>& families,
    proto::BrushFamily& family_proto_out, TextureBitmapProvider get_bitmap,
    EncodedTextureIdProvider get_encoded_texture_id) {
  EncodeMultipleBrushFamiliesInternal(families, family_proto_out, get_bitmap,
                                      get_encoded_texture_id);
}

// Having an overload for initializer_list avoids an ambiguous overload when
// this function is called with an initializer list of BrushFamilies.
void EncodeMultipleBrushFamilies(
    std::initializer_list<std::reference_wrapper<const BrushFamily>> families,
    proto::BrushFamily& family_proto_out, TextureBitmapProvider get_bitmap,
    EncodedTextureIdProvider get_encoded_texture_id) {
  EncodeMultipleBrushFamiliesInternal(
      std::vector<std::reference_wrapper<const BrushFamily>>(families),
      family_proto_out, get_bitmap, get_encoded_texture_id);
}

void EncodeBrushFamily(const BrushFamily& family,
                       proto::BrushFamily& family_proto_out,
                       TextureBitmapProvider get_bitmap,
                       EncodedTextureIdProvider get_encoded_texture_id) {
  // The stored proto already contains the texture IDs (and bitmaps) that the
  // family was decoded with, so it is written as-is, without calling either
  // callback.
  if (family.HasFallbacks() &&
      family_proto_out.ParseFromString(
          BrushFamilyInternalAccessor::GetOpaqueDecodedProtoBytesWithFallbacks(
              family))) {
    return;
  }
  EncodeSingleBrushFamily(family, family_proto_out, get_bitmap,
                          get_encoded_texture_id);
}

absl::StatusOr<std::vector<BrushCoat>> DecodeBrushFamilyCoats(
    const proto::BrushFamily& family_proto,
    ClientTextureIdProvider get_client_texture_id) {
  std::vector<BrushCoat> coats;

  coats.reserve(family_proto.coats_size());
  for (const proto::BrushCoat& coat_proto : family_proto.coats()) {
    ABSL_ASSIGN_OR_RETURN(BrushCoat coat,
                          DecodeBrushCoat(coat_proto, get_client_texture_id));
    coats.push_back(std::move(coat));
  }
  return coats;
}

// Explicitly does not inspect `newer_brush_families`. This is the
// responsibility of the caller, either `DecodeBrushFamily` or
// `DecodeMultipleBrushFamilies`.
absl::StatusOr<BrushFamily> DecodeSingleBrushFamily(
    const proto::BrushFamily& family_proto,
    ClientTextureIdProviderAndBitmapReceiver get_client_texture_id,
    Version max_version) {
  // Check that the BrushFamily proto is compatible with the current library
  // version.
  if (family_proto.has_min_version()) {
    // The decoded version is not saved anywhere; we only care whether it's
    // compatible with the current library version or not when deserializing.
    if (family_proto.min_version() > max_version.value()) {
      return absl::InvalidArgumentError(
          absl::StrCat("Version must be less than or equal to ",
                       max_version.ToFormattedString(), ", but was ",
                       family_proto.min_version()));
    }
  }

  // ID map that also serves as a record of the IDs for which we've already
  // called `get_client_texture_id`.
  absl::flat_hash_map<std::string, std::string> old_to_new_id = {};

  ClientTextureIdProvider texture_callback =
      [&family_proto, &old_to_new_id, &get_client_texture_id](
          absl::string_view old_id) -> absl::StatusOr<std::string> {
    if (auto it = old_to_new_id.find(old_id); it != old_to_new_id.end()) {
      // No need to call `get_client_texture_id` again.
      return it->second;
    }

    absl::StatusOr<std::string> new_id_or;
    if (auto bitmap_it = family_proto.texture_id_to_bitmap().find(old_id);
        bitmap_it != family_proto.texture_id_to_bitmap().end()) {
      new_id_or = get_client_texture_id(old_id, bitmap_it->second);
    } else {
      new_id_or = get_client_texture_id(old_id, std::string());
    }
    ABSL_ASSIGN_OR_RETURN(std::string new_id, new_id_or);
    old_to_new_id.insert({std::string(old_id), new_id});
    return new_id;
  };

  ABSL_ASSIGN_OR_RETURN(std::vector<BrushCoat> coats,
                        DecodeBrushFamilyCoats(family_proto, texture_callback));

  ABSL_ASSIGN_OR_RETURN(
      BrushFamily::InputModel input_model,
      DecodeBrushFamilyInputModel(family_proto.input_model()));

  BrushFamily::Metadata metadata = {
      .client_brush_family_id = family_proto.client_brush_family_id(),
      .developer_comment = family_proto.developer_comment(),
  };

  // BrushFamily::Create() validates the BrushFamily.
  return BrushFamily::Create(absl::MakeConstSpan(coats), input_model, metadata);
}

absl::StatusOr<BrushFamily> DecodeBrushFamily(
    const proto::BrushFamily& family_proto, Version max_version) {
  return DecodeBrushFamily(
      family_proto,
      // LINT.IfChange(decode_brush_family_get_client_texture_id)
      [](absl::string_view encoded_id, absl::string_view bitmap) {
        return std::string(encoded_id);
      },
      // LINT.ThenChange(brush.h:decode_brush_family_get_client_texture_id)
      max_version);
}

absl::StatusOr<BrushFamily> DecodeBrushFamily(
    const proto::BrushFamily& family_proto,
    ClientTextureIdProviderAndBitmapReceiver get_client_texture_id,
    Version max_version) {
  // Check the versions of all available brush families, and decode the
  // highest compatible version. If none are compatible, return an error.
  // If the highest compatible version cannot be deserialized, return the
  // status from that attempt.
  const proto::BrushFamily* best_supported_family_proto = &family_proto;
  for (const proto::BrushFamily& family : family_proto.newer_brush_families()) {
    if (family.min_version() <= max_version.value() &&
        family.min_version() > best_supported_family_proto->min_version()) {
      best_supported_family_proto = &family;
    }
  }
  absl::StatusOr<BrushFamily> best_supported_family = DecodeSingleBrushFamily(
      *best_supported_family_proto, get_client_texture_id, max_version);
  if (best_supported_family.ok() &&
      !std::empty(family_proto.newer_brush_families())) {
    BrushFamilyInternalAccessor::SetOpaqueDecodedProtoBytesWithFallbacks(
        family_proto.SerializeAsString(), *best_supported_family);
  }
  return best_supported_family;
}

absl::StatusOr<std::vector<BrushFamily>> DecodeMultipleBrushFamilies(
    const proto::BrushFamily& family_proto, Version max_version) {
  return DecodeMultipleBrushFamilies(
      family_proto,
      // LINT.IfChange(decode_multiple_brush_families_get_client_texture_id)
      [](absl::string_view encoded_id, absl::string_view bitmap) {
        return std::string(encoded_id);
      },
      // LINT.ThenChange(brush.h:decode_multiple_brush_families_get_client_texture_id)
      max_version);
}

absl::StatusOr<std::vector<BrushFamily>> DecodeMultipleBrushFamilies(
    const proto::BrushFamily& family_proto,
    ClientTextureIdProviderAndBitmapReceiver get_client_texture_id,
    Version max_version) {
  // Deserialize all of the brush families.
  std::vector<BrushFamily> brush_families;
  brush_families.reserve(family_proto.newer_brush_families_size() + 1);

  // The top-level brush family.
  ABSL_ASSIGN_OR_RETURN(BrushFamily family,
                        DecodeSingleBrushFamily(
                            family_proto, get_client_texture_id, max_version));
  brush_families.push_back(std::move(family));

  // And the nested ones.
  for (const proto::BrushFamily& newer_family_proto :
       family_proto.newer_brush_families()) {
    ABSL_ASSIGN_OR_RETURN(
        BrushFamily newer_family,
        DecodeSingleBrushFamily(newer_family_proto, get_client_texture_id,
                                max_version));
    brush_families.push_back(std::move(newer_family));
  }
  return brush_families;
}

void EncodeBrush(const Brush& brush, proto::Brush& brush_proto_out,
                 TextureBitmapProvider get_bitmap,
                 EncodedTextureIdProvider get_encoded_texture_id) {
  EncodeColor(brush.GetColor(), *brush_proto_out.mutable_color());
  brush_proto_out.set_size_stroke_space(brush.GetSize());
  brush_proto_out.set_epsilon_stroke_space(brush.GetEpsilon());
  EncodeBrushFamily(brush.GetFamily(), *brush_proto_out.mutable_brush_family(),
                    get_bitmap, get_encoded_texture_id);
}

absl::StatusOr<Brush> DecodeBrush(const proto::Brush& brush_proto,
                                  Version max_version) {
  return DecodeBrush(
      brush_proto,
      // LINT.IfChange(decode_brush_get_client_texture_id)
      [](absl::string_view encoded_id, absl::string_view bitmap) {
        return std::string(encoded_id);
      },
      // LINT.ThenChange(brush.h:decode_brush_get_client_texture_id)
      max_version);
}

absl::StatusOr<Brush> DecodeBrush(
    const proto::Brush& brush_proto,
    ClientTextureIdProviderAndBitmapReceiver get_client_texture_id,
    Version max_version) {
  ABSL_ASSIGN_OR_RETURN(BrushFamily brush_family,
                        DecodeBrushFamily(brush_proto.brush_family(),
                                          get_client_texture_id, max_version));
  // Brush::Create() validates the brush.
  return Brush::Create(
      std::move(brush_family), DecodeColor(brush_proto.color()),
      brush_proto.size_stroke_space(), brush_proto.epsilon_stroke_space());
}

}  // namespace ink

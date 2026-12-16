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

#include "ink/storage/internal/brush_behavior.h"

#include <array>
#include <cstdint>
#include <utility>
#include <variant>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "ink/brush/brush_behavior.h"
#include "ink/brush/easing_function.h"
#include "ink/storage/internal/easing_function.h"
#include "ink/storage/proto/brush_family.pb.h"
#include "ink/storage/proto/stroke_input_batch.pb.h"

namespace ink::storage_internal {
namespace {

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
    case BrushBehavior::Source::kDistanceRemainingInCentimeters:
      return proto::BrushBehavior::SOURCE_DISTANCE_REMAINING_IN_CENTIMETERS;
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
    case proto::BrushBehavior::SOURCE_DISTANCE_REMAINING_IN_CENTIMETERS:
      return BrushBehavior::Source::kDistanceRemainingInCentimeters;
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

void EncodeBrushBehaviorNodeVariant(
    const BrushBehavior::SourceNode& node,
    proto::BrushBehavior::Node& node_proto_out) {
  proto::BrushBehavior::SourceNode* source_node_proto =
      node_proto_out.mutable_source_node();
  source_node_proto->set_source(EncodeBrushBehaviorSource(node.source));
  source_node_proto->set_source_out_of_range_behavior(
      EncodeBrushBehaviorOutOfRange(node.source_out_of_range_behavior));
  source_node_proto->set_source_value_range_start(node.source_value_range[0]);
  source_node_proto->set_source_value_range_end(node.source_value_range[1]);
}

void EncodeBrushBehaviorNodeVariant(
    const BrushBehavior::ConstantNode& node,
    proto::BrushBehavior::Node& node_proto_out) {
  node_proto_out.mutable_constant_node()->set_value(node.value);
}

void EncodeBrushBehaviorNodeVariant(
    const BrushBehavior::NoiseNode& node,
    proto::BrushBehavior::Node& node_proto_out) {
  proto::BrushBehavior::NoiseNode* noise_node_proto =
      node_proto_out.mutable_noise_node();
  noise_node_proto->set_seed(node.seed);
  noise_node_proto->set_vary_over(
      EncodeBrushBehaviorProgressDomain(node.vary_over));
  noise_node_proto->set_base_period(node.base_period);
}

void EncodeBrushBehaviorNodeVariant(
    const BrushBehavior::ToolTypeFilterNode& node,
    proto::BrushBehavior::Node& node_proto_out) {
  node_proto_out.mutable_tool_type_filter_node()->set_enabled_tool_types(
      EncodeBrushBehaviorEnabledToolTypes(node.enabled_tool_types));
}

void EncodeBrushBehaviorNodeVariant(
    const BrushBehavior::DampingNode& node,
    proto::BrushBehavior::Node& node_proto_out) {
  proto::BrushBehavior::DampingNode* damping_node_proto =
      node_proto_out.mutable_damping_node();
  damping_node_proto->set_damp_over(
      EncodeBrushBehaviorProgressDomain(node.damp_over));
  damping_node_proto->set_strength(node.strength);
}

void EncodeBrushBehaviorNodeVariant(
    const BrushBehavior::ResponseNode& node,
    proto::BrushBehavior::Node& node_proto_out) {
  EncodeEasingFunction(node.response_curve,
                       *node_proto_out.mutable_response_node());
}

void EncodeBrushBehaviorNodeVariant(
    const BrushBehavior::BinaryOpNode& node,
    proto::BrushBehavior::Node& node_proto_out) {
  node_proto_out.mutable_binary_op_node()->set_operation(
      EncodeBrushBehaviorBinaryOp(node.operation));
}

void EncodeBrushBehaviorNodeVariant(
    const BrushBehavior::InterpolationNode& node,
    proto::BrushBehavior::Node& node_proto_out) {
  proto::BrushBehavior::InterpolationNode* interpolation_node_proto =
      node_proto_out.mutable_interpolation_node();
  interpolation_node_proto->set_interpolation(
      EncodeBrushBehaviorInterpolation(node.interpolation));
}

void EncodeBrushBehaviorNodeVariant(
    const BrushBehavior::IntegralNode& node,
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

void EncodeBrushBehaviorNodeVariant(
    const BrushBehavior::TargetNode& node,
    proto::BrushBehavior::Node& node_proto_out) {
  proto::BrushBehavior::TargetNode* target_node_proto =
      node_proto_out.mutable_target_node();
  target_node_proto->set_target(EncodeBrushBehaviorTarget(node.target));
  target_node_proto->set_target_modifier_range_start(
      node.target_modifier_range[0]);
  target_node_proto->set_target_modifier_range_end(
      node.target_modifier_range[1]);
}

void EncodeBrushBehaviorNodeVariant(
    const BrushBehavior::PolarTargetNode& node,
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
  ABSL_ASSIGN_OR_RETURN(EasingFunction function,
                        DecodeEasingFunction(node_proto));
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
    const proto::BrushBehavior::BinaryOpNode& node_proto) {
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

}  // namespace

void EncodeBrushBehaviorNode(const BrushBehavior::Node& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  std::visit(
      [&node_proto_out](const auto& node_variant) {
        EncodeBrushBehaviorNodeVariant(node_variant, node_proto_out);
      },
      node);
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorNode(
    const proto::BrushBehavior::Node& node_proto) {
  ABSL_ASSIGN_OR_RETURN(BrushBehavior::Node node,
                        DecodeBrushBehaviorNodeUnvalidated(node_proto));
  ABSL_RETURN_IF_ERROR(brush_internal::ValidateBrushBehaviorNode(node));
  return node;
}

void EncodeBrushBehavior(const BrushBehavior& behavior,
                         proto::BrushBehavior& behavior_proto_out) {
  behavior_proto_out.Clear();
  behavior_proto_out.mutable_nodes()->Reserve(behavior.nodes.size());
  for (const BrushBehavior::Node& node : behavior.nodes) {
    EncodeBrushBehaviorNode(node, *behavior_proto_out.add_nodes());
  }

  if (!behavior.developer_comment.empty()) {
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

}  // namespace ink::storage_internal

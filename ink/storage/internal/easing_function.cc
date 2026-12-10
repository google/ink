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

#include "ink/storage/internal/easing_function.h"

#include <utility>
#include <variant>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "ink/brush/easing_function.h"
#include "ink/geometry/point.h"
#include "ink/storage/proto/brush_family.pb.h"

namespace ink::storage_internal {
namespace {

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
    const proto::CubicBezierEasingFunction& cubic_bezier_proto) {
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
    const proto::LinearEasingFunction& linear_proto) {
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
    const proto::StepsEasingFunction& steps_proto) {
  ABSL_ASSIGN_OR_RETURN(EasingFunction::StepPosition step_position,
                        DecodeStepPosition(steps_proto.step_position()));
  return EasingFunction::Steps{
      .step_count = steps_proto.step_count(),
      .step_position = step_position,
  };
}

void EncodeEasingFunctionParameters(
    EasingFunction::Predefined predefined,
    proto::BrushBehavior::ResponseNode& node_proto_out) {
  node_proto_out.set_predefined_response_curve(
      EncodeEasingFunctionPredefined(predefined));
}

void EncodeEasingFunctionParameters(
    const EasingFunction::CubicBezier& cubic_bezier,
    proto::BrushBehavior::ResponseNode& node_proto_out) {
  EncodeEasingFunctionCubicBezier(
      cubic_bezier, *node_proto_out.mutable_cubic_bezier_response_curve());
}

void EncodeEasingFunctionParameters(
    const EasingFunction::Linear& linear,
    proto::BrushBehavior::ResponseNode& node_proto_out) {
  EncodeEasingFunctionLinear(linear,
                             *node_proto_out.mutable_linear_response_curve());
}

void EncodeEasingFunctionParameters(
    const EasingFunction::Steps& steps,
    proto::BrushBehavior::ResponseNode& node_proto_out) {
  EncodeEasingFunctionSteps(steps,
                            *node_proto_out.mutable_steps_response_curve());
}

}  // namespace

void EncodeEasingFunction(const EasingFunction& easing_function,
                          proto::BrushBehavior::ResponseNode& node_proto_out) {
  std::visit(
      [&node_proto_out](const auto& params) {
        EncodeEasingFunctionParameters(params, node_proto_out);
      },
      easing_function.parameters);
}

absl::StatusOr<EasingFunction> DecodeEasingFunction(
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
      break;
    }
    case proto::BrushBehavior::ResponseNode::kCubicBezierResponseCurve:
      function.parameters = DecodeEasingFunctionCubicBezier(
          node_proto.cubic_bezier_response_curve());
      break;
    case proto::BrushBehavior::ResponseNode::kLinearResponseCurve: {
      ABSL_ASSIGN_OR_RETURN(
          EasingFunction::Linear linear,
          DecodeEasingFunctionLinear(node_proto.linear_response_curve()));
      function.parameters = std::move(linear);
      break;
    }
    case proto::BrushBehavior::ResponseNode::kStepsResponseCurve: {
      ABSL_ASSIGN_OR_RETURN(
          EasingFunction::Steps steps,
          DecodeEasingFunctionSteps(node_proto.steps_response_curve()));
      function.parameters = steps;
      break;
    }
  }
  ABSL_RETURN_IF_ERROR(brush_internal::ValidateEasingFunction(function));
  return function;
}

}  // namespace ink::storage_internal

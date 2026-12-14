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

#include "ink/brush/internal/jni/easing_function_native.h"

#include <cstdint>
#include <utility>
#include <variant>
#include <vector>

#include "absl/functional/overload.h"
#include "absl/status/status.h"
#include "ink/brush/easing_function.h"
#include "ink/geometry/point.h"
#include "ink/jni/internal/native_object_helper.h"
#include "ink/jni/internal/status_native.h"

namespace {

using ink::EasingFunction;
using ink::Point;
using ink::brush_internal::CalculateMinimumRequiredVersion;
using ink::native::CastToObject;
using ink::native::DeleteNativeObject;
using ink::native::NewNativeObject;

int64_t ValidateAndHoistEasingFunction(
    void* throw_from_status_pass_through, EasingFunction::Parameters parameters,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  EasingFunction easing_function{.parameters = std::move(parameters)};
  if (absl::Status status =
          ink::brush_internal::ValidateEasingFunction(easing_function);
      !status.ok()) {
    throw_from_status_callback(throw_from_status_pass_through, &status);
    return 0;
  }
  return NewNativeObject<EasingFunction>(std::move(easing_function));
}

constexpr int kPredefined = 0;
constexpr int kCubicBezier = 1;
constexpr int kLinear = 2;
constexpr int kSteps = 3;

}  // namespace

extern "C" {

int64_t EasingFunctionNative_createCopyOf(int64_t other_native_ptr) {
  return NewNativeObject<EasingFunction>(
      CastToObject<EasingFunction>(other_native_ptr));
}

int64_t EasingFunctionNative_createPredefined(
    void* throw_from_status_pass_through, int value,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  return ValidateAndHoistEasingFunction(
      throw_from_status_pass_through,
      static_cast<EasingFunction::Predefined>(value),
      throw_from_status_callback);
}

int64_t EasingFunctionNative_createCubicBezier(
    void* throw_from_status_pass_through, float x1, float y1, float x2,
    float y2, StatusNativeThrowFromStatusFn throw_from_status_callback) {
  return ValidateAndHoistEasingFunction(
      throw_from_status_pass_through,
      EasingFunction::CubicBezier{.x1 = x1, .y1 = y1, .x2 = x2, .y2 = y2},
      throw_from_status_callback);
}

int64_t EasingFunctionNative_createSteps(
    void* throw_from_status_pass_through, int step_count, int step_position,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  return ValidateAndHoistEasingFunction(
      throw_from_status_pass_through,
      EasingFunction::Steps{
          .step_count = step_count,
          .step_position =
              static_cast<EasingFunction::StepPosition>(step_position),
      },
      throw_from_status_callback);
}

int64_t EasingFunctionNative_createLinear(
    void* throw_from_status_pass_through, const float* points, int num_coords,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  std::vector<Point> points_vector;
  points_vector.reserve(num_coords / 2);
  for (int i = 0; i < num_coords; i += 2) {
    points_vector.push_back(Point{points[i], points[i + 1]});
  }
  return ValidateAndHoistEasingFunction(
      throw_from_status_pass_through,
      EasingFunction::Linear{.points = std::move(points_vector)},
      throw_from_status_callback);
}

void EasingFunctionNative_free(int64_t native_ptr) {
  DeleteNativeObject<EasingFunction>(native_ptr);
}

int EasingFunctionNative_getParametersType(int64_t native_ptr) {
  constexpr auto visitor = absl::Overload{
      [](const EasingFunction::Predefined&) { return kPredefined; },
      [](const EasingFunction::CubicBezier&) { return kCubicBezier; },
      [](const EasingFunction::Steps&) { return kSteps; },
      [](const EasingFunction::Linear&) { return kLinear; },
  };
  return std::visit(visitor,
                    CastToObject<EasingFunction>(native_ptr).parameters);
}

int EasingFunctionNative_getPredefinedValueInt(int64_t native_ptr) {
  return static_cast<int>(std::get<EasingFunction::Predefined>(
      CastToObject<EasingFunction>(native_ptr).parameters));
}

float EasingFunctionNative_getCubicBezierX1(int64_t native_ptr) {
  return std::get<EasingFunction::CubicBezier>(
             CastToObject<EasingFunction>(native_ptr).parameters)
      .x1;
}

float EasingFunctionNative_getCubicBezierY1(int64_t native_ptr) {
  return std::get<EasingFunction::CubicBezier>(
             CastToObject<EasingFunction>(native_ptr).parameters)
      .y1;
}

float EasingFunctionNative_getCubicBezierX2(int64_t native_ptr) {
  return std::get<EasingFunction::CubicBezier>(
             CastToObject<EasingFunction>(native_ptr).parameters)
      .x2;
}

float EasingFunctionNative_getCubicBezierY2(int64_t native_ptr) {
  return std::get<EasingFunction::CubicBezier>(
             CastToObject<EasingFunction>(native_ptr).parameters)
      .y2;
}

int EasingFunctionNative_getLinearNumPoints(int64_t native_ptr) {
  return static_cast<int>(
      std::get<EasingFunction::Linear>(
          CastToObject<EasingFunction>(native_ptr).parameters)
          .points.size());
}

float EasingFunctionNative_getLinearPointX(int64_t native_ptr, int index) {
  return std::get<EasingFunction::Linear>(
             CastToObject<EasingFunction>(native_ptr).parameters)
      .points[index]
      .x;
}

float EasingFunctionNative_getLinearPointY(int64_t native_ptr, int index) {
  return std::get<EasingFunction::Linear>(
             CastToObject<EasingFunction>(native_ptr).parameters)
      .points[index]
      .y;
}

int EasingFunctionNative_getStepsCount(int64_t native_ptr) {
  return std::get<EasingFunction::Steps>(
             CastToObject<EasingFunction>(native_ptr).parameters)
      .step_count;
}

int EasingFunctionNative_getStepsPositionInt(int64_t native_ptr) {
  return static_cast<int>(
      std::get<EasingFunction::Steps>(
          CastToObject<EasingFunction>(native_ptr).parameters)
          .step_position);
}

int EasingFunctionNative_calculateMinimumRequiredVersion(int64_t native_ptr) {
  return CalculateMinimumRequiredVersion(
             CastToObject<EasingFunction>(native_ptr))
      .value();
}

int EasingFunctionNative_getStepPositionMinimumRequiredVersion(
    int step_position_int) {
  return CalculateMinimumRequiredVersion(
             static_cast<EasingFunction::StepPosition>(step_position_int))
      .value();
}

}  // extern "C"

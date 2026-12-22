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

#include "ink/geometry/internal/jni/parallelogram_native.h"

#include <array>
#include <utility>

#include "ink/geometry/angle.h"
#include "ink/geometry/box.h"
#include "ink/geometry/box_accumulator.h"
#include "ink/geometry/internal/jni/geometry_types_native.h"
#include "ink/geometry/parallelogram.h"
#include "ink/geometry/point.h"
#include "ink/geometry/vec.h"

using ::ink::Angle;
using ::ink::Box;
using ::ink::BoxAccumulator;
using ::ink::Parallelogram;
using ::ink::Point;
using ::ink::Vec;

extern "C" {

GeometryNative_Box ParallelogramNative_computeBoundingBox(
    float center_x, float center_y, float width, float height,
    float rotation_degrees, float skew) {
  Parallelogram parallelogram =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {center_x, center_y}, width, height, Angle::Degrees(rotation_degrees),
          skew);
  Box box = BoxAccumulator(parallelogram).AsBox().value();
  return {box.XMin(), box.YMin(), box.XMax(), box.YMax()};
}

ParallelogramNative_SemiAxes ParallelogramNative_computeSemiAxes(
    float center_x, float center_y, float width, float height,
    float rotation_degrees, float skew) {
  Parallelogram parallelogram =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {center_x, center_y}, width, height, Angle::Degrees(rotation_degrees),
          skew);
  std::pair<Vec, Vec> axes = parallelogram.SemiAxes();
  return {{axes.first.x, axes.first.y}, {axes.second.x, axes.second.y}};
}

ParallelogramNative_Corners ParallelogramNative_computeCorners(
    float center_x, float center_y, float width, float height,
    float rotation_degrees, float skew) {
  Parallelogram parallelogram =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {center_x, center_y}, width, height, Angle::Degrees(rotation_degrees),
          skew);
  std::array<Point, 4> corners = parallelogram.Corners();
  return {{corners[0].x, corners[0].y},
          {corners[1].x, corners[1].y},
          {corners[2].x, corners[2].y},
          {corners[3].x, corners[3].y}};
}

bool ParallelogramNative_contains(float center_x, float center_y, float width,
                                  float height, float rotation_degrees,
                                  float skew, float point_x, float point_y) {
  Parallelogram parallelogram =
      Parallelogram::FromCenterDimensionsRotationAndSkew(
          {center_x, center_y}, width, height, Angle::Degrees(rotation_degrees),
          skew);
  return parallelogram.Contains({point_x, point_y});
}

}  // extern "C"

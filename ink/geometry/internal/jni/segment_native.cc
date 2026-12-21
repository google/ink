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

#include "ink/geometry/internal/jni/segment_native.h"

#include <optional>

#include "absl/status/status.h"
#include "ink/geometry/internal/jni/geometry_types_native.h"
#include "ink/geometry/point.h"
#include "ink/geometry/segment.h"
#include "ink/jni/internal/status_native.h"

using ::ink::Point;
using ::ink::Segment;

extern "C" {

GeometryNative_Vec SegmentNative_computeMidpoint(float start_x, float start_y,
                                                 float end_x, float end_y) {
  Point midpoint = Segment{{start_x, start_y}, {end_x, end_y}}.Midpoint();
  return {midpoint.x, midpoint.y};
}

GeometryNative_Vec SegmentNative_computeLerpPoint(float start_x, float start_y,
                                                  float end_x, float end_y,
                                                  float ratio) {
  Point point = Segment{{start_x, start_y}, {end_x, end_y}}.Lerp(ratio);
  return {point.x, point.y};
}

float SegmentNative_project(
    void* throw_from_status_pass_through, float start_x, float start_y,
    float end_x, float end_y, float point_x, float point_y,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  std::optional<float> projection =
      Segment{{start_x, start_y}, {end_x, end_y}}.Project({point_x, point_y});
  if (!projection.has_value()) {
    absl::Status status = absl::InvalidArgumentError(
        "Projecting onto a segment of zero length is undefined.");
    throw_from_status_callback(throw_from_status_pass_through, &status);
    return 0.0f;
  }
  return *projection;
}

}  // extern "C"

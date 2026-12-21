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

#include "ink/geometry/internal/jni/box_native.h"

#include "ink/geometry/box.h"
#include "ink/geometry/internal/jni/geometry_types_native.h"
#include "ink/geometry/point.h"

using ::ink::Box;
using ::ink::Point;

extern "C" {

GeometryNative_Vec BoxNative_createCenter(float box_x_min, float box_y_min,
                                          float box_x_max, float box_y_max) {
  Box box = Box::FromTwoPoints({box_x_min, box_y_min}, {box_x_max, box_y_max});
  Point center = box.Center();
  return {center.x, center.y};
}

bool BoxNative_containsPoint(float box_x_min, float box_y_min, float box_x_max,
                             float box_y_max, float point_x, float point_y) {
  Box box = Box::FromTwoPoints({box_x_min, box_y_min}, {box_x_max, box_y_max});
  return box.Contains(Point{point_x, point_y});
}

bool BoxNative_containsBox(float box_x_min, float box_y_min, float box_x_max,
                           float box_y_max, float other_x_min,
                           float other_y_min, float other_x_max,
                           float other_y_max) {
  Box box = Box::FromTwoPoints({box_x_min, box_y_min}, {box_x_max, box_y_max});
  Box other_box = Box::FromTwoPoints({other_x_min, other_y_min},
                                     {other_x_max, other_y_max});
  return box.Contains(other_box);
}

}  // extern "C"

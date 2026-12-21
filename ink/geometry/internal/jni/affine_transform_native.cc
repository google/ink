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

#include "ink/geometry/internal/jni/affine_transform_native.h"

#include "ink/geometry/affine_transform.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/parallelogram.h"

using ::ink::AffineTransform;
using ::ink::Angle;
using ::ink::Parallelogram;

extern "C" {

AffineTransformNative_Parallelogram AffineTransformNative_apply(
    float m00, float m10, float m20, float m01, float m11, float m21,
    float parallelogram_center_x, float parallelogram_center_y,
    float parallelogram_width, float parallelogram_height,
    float parallelogram_rotation_degrees, float parallelogram_shear_factor) {
  Parallelogram transformed =
      AffineTransform(m00, m10, m20, m01, m11, m21)
          .Apply(Parallelogram::FromCenterDimensionsRotationAndSkew(
              {.x = parallelogram_center_x, .y = parallelogram_center_y},
              parallelogram_width, parallelogram_height,
              Angle::Degrees(parallelogram_rotation_degrees),
              parallelogram_shear_factor));
  return {{transformed.Center().x, transformed.Center().y},
          transformed.Width(),
          transformed.Height(),
          transformed.Rotation().ValueInDegrees(),
          transformed.Skew()};
}

}  // extern "C"

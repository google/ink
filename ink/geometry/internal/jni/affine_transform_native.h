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

#ifndef INK_GEOMETRY_INTERNAL_JNI_AFFINE_TRANSFORM_NATIVE_H_
#define INK_GEOMETRY_INTERNAL_JNI_AFFINE_TRANSFORM_NATIVE_H_

#include "ink/geometry/internal/jni/geometry_types_native.h"

// C-compatible library header for Kotlin-native bindings.

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  GeometryNative_Vec center;
  float width;
  float height;
  float rotation_degrees;
  float skew;
} AffineTransformNative_Parallelogram;

AffineTransformNative_Parallelogram AffineTransformNative_apply(
    float m00, float m10, float m20, float m01, float m11, float m21,
    float parallelogram_center_x, float parallelogram_center_y,
    float parallelogram_width, float parallelogram_height,
    float parallelogram_rotation_degrees, float parallelogram_shear_factor);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // INK_GEOMETRY_INTERNAL_JNI_AFFINE_TRANSFORM_NATIVE_H_

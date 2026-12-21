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

#include <jni.h>

#include "ink/geometry/internal/jni/affine_transform_native.h"
#include "ink/geometry/internal/jni/parallelogram_jni_helper.h"
#include "ink/jni/internal/jni_defines.h"

namespace {

using ::ink::jni::CreateJImmutableParallelogramOrThrow;
using ::ink::jni::FillJMutableParallelogramOrThrow;

}  // namespace

extern "C" {

JNI_METHOD(geometry, AffineTransformNative, jobject,
           createTransformedParallelogram)
(JNIEnv* env, jobject object, jfloat affine_transform_A,
 jfloat affine_transform_B, jfloat affine_transform_C,
 jfloat affine_transform_D, jfloat affine_transform_E,
 jfloat affine_transform_F, jfloat parallelogram_center_x,
 jfloat parallelogram_center_y, jfloat parallelogram_width,
 jfloat parallelogram_height, jfloat parallelogram_rotation_degrees,
 jfloat parallelogram_shear_factor) {
  return CreateJImmutableParallelogramOrThrow(
      env, AffineTransformNative_apply(
               affine_transform_A, affine_transform_B, affine_transform_C,
               affine_transform_D, affine_transform_E, affine_transform_F,
               parallelogram_center_x, parallelogram_center_y,
               parallelogram_width, parallelogram_height,
               parallelogram_rotation_degrees, parallelogram_shear_factor));
}

JNI_METHOD(geometry, AffineTransformNative, void,
           populateTransformedParallelogram)
(JNIEnv* env, jobject object, jfloat affine_transform_A,
 jfloat affine_transform_B, jfloat affine_transform_C,
 jfloat affine_transform_D, jfloat affine_transform_E,
 jfloat affine_transform_F, jfloat parallelogram_center_x,
 jfloat parallelogram_center_y, jfloat parallelogram_width,
 jfloat parallelogram_height, jfloat parallelogram_rotation_degrees,
 jfloat parallelogram_shear_factor, jobject mutable_parallelogram) {
  FillJMutableParallelogramOrThrow(
      env,
      AffineTransformNative_apply(
          affine_transform_A, affine_transform_B, affine_transform_C,
          affine_transform_D, affine_transform_E, affine_transform_F,
          parallelogram_center_x, parallelogram_center_y, parallelogram_width,
          parallelogram_height, parallelogram_rotation_degrees,
          parallelogram_shear_factor),
      mutable_parallelogram);
}

}  // extern "C"

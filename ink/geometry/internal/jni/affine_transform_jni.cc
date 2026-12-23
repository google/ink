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

#include "absl/base/nullability.h"
#include "absl/log/absl_check.h"
#include "ink/geometry/internal/jni/affine_transform_native.h"
#include "ink/jni/internal/jni_defines.h"

extern "C" {

JNI_METHOD(geometry, AffineTransformNative, void,
           fillTransformedParallelogramValues)
(JNIEnv* env, jobject object, jfloat affine_transform_A,
 jfloat affine_transform_B, jfloat affine_transform_C,
 jfloat affine_transform_D, jfloat affine_transform_E,
 jfloat affine_transform_F, jfloat parallelogram_center_x,
 jfloat parallelogram_center_y, jfloat parallelogram_width,
 jfloat parallelogram_height, jfloat parallelogram_rotation_degrees,
 jfloat parallelogram_shear_factor,
 absl_nonnull jfloatArray out_parallelogram) {
  ABSL_CHECK_NE(out_parallelogram, nullptr);
  AffineTransformNative_Parallelogram parallelogram =
      AffineTransformNative_apply(
          affine_transform_A, affine_transform_B, affine_transform_C,
          affine_transform_D, affine_transform_E, affine_transform_F,
          parallelogram_center_x, parallelogram_center_y, parallelogram_width,
          parallelogram_height, parallelogram_rotation_degrees,
          parallelogram_shear_factor);
  const jfloat values[6] = {
      parallelogram.center.x,
      parallelogram.center.y,
      parallelogram.width,
      parallelogram.height,
      parallelogram.rotation_degrees,
      parallelogram.skew,
  };
  env->SetFloatArrayRegion(out_parallelogram, 0, 6, values);
}

}  // extern "C"

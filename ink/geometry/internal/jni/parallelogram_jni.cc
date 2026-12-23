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
#include "ink/geometry/internal/jni/box_jni_helper.h"
#include "ink/geometry/internal/jni/parallelogram_native.h"
#include "ink/jni/internal/jni_defines.h"

using ::ink::jni::FillJFloatArrayFromBoxOrThrow;

extern "C" {

JNI_METHOD(geometry, ParallelogramNative, void, fillBoundingBoxValues)
(JNIEnv* env, jobject object, jfloat center_x, jfloat center_y, jfloat width,
 jfloat height, jfloat rotation_degrees, jfloat skew, jfloatArray out_bounds) {
  FillJFloatArrayFromBoxOrThrow(
      env,
      ParallelogramNative_computeBoundingBox(center_x, center_y, width, height,
                                             rotation_degrees, skew),
      out_bounds);
}

JNI_METHOD(geometry, ParallelogramNative, void, fillSemiAxesValues)
(JNIEnv* env, jobject object, jfloat center_x, jfloat center_y, jfloat width,
 jfloat height, jfloat rotation_degrees, jfloat skew,
 absl_nonnull jfloatArray out_semi_axes) {
  ABSL_CHECK_NE(out_semi_axes, nullptr);
  ParallelogramNative_SemiAxes axes = ParallelogramNative_computeSemiAxes(
      center_x, center_y, width, height, rotation_degrees, skew);
  const jfloat values[4] = {axes.first.x, axes.first.y, axes.second.x,
                            axes.second.y};
  env->SetFloatArrayRegion(out_semi_axes, 0, 4, values);
}

JNI_METHOD(geometry, ParallelogramNative, void, fillCornersValues)
(JNIEnv* env, jobject object, jfloat center_x, jfloat center_y, jfloat width,
 jfloat height, jfloat rotation_degrees, jfloat skew,
 absl_nonnull jfloatArray out_corners) {
  ABSL_CHECK_NE(out_corners, nullptr);
  ParallelogramNative_Corners corners = ParallelogramNative_computeCorners(
      center_x, center_y, width, height, rotation_degrees, skew);
  const jfloat values[8] = {
      corners.corner1.x, corners.corner1.y, corners.corner2.x,
      corners.corner2.y, corners.corner3.x, corners.corner3.y,
      corners.corner4.x, corners.corner4.y,
  };
  env->SetFloatArrayRegion(out_corners, 0, 8, values);
}

JNI_METHOD(geometry, ParallelogramNative, jboolean, contains)
(JNIEnv* env, jobject object, jfloat center_x, jfloat center_y, jfloat width,
 jfloat height, jfloat rotation_degrees, jfloat skew, jfloat point_x,
 jfloat point_y) {
  return ParallelogramNative_contains(center_x, center_y, width, height,
                                      rotation_degrees, skew, point_x, point_y);
}

}  // extern "C"

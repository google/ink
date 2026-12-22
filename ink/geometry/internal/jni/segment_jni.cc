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

#include <jni.h>

#include "ink/geometry/internal/jni/segment_native.h"
#include "ink/geometry/internal/jni/vec_jni_helper.h"
#include "ink/jni/internal/jni_defines.h"
#include "ink/jni/internal/status_jni_helper.h"

using ::ink::jni::PackVecToJLong;
using ::ink::jni::ThrowExceptionFromStatusCallback;

extern "C" {

JNI_METHOD(geometry, SegmentNative, jlong, packedMidpoint)
(JNIEnv* env, jobject object, jfloat start_x, jfloat start_y, jfloat end_x,
 jfloat end_y) {
  return PackVecToJLong(
      SegmentNative_computeMidpoint(start_x, start_y, end_x, end_y));
}

JNI_METHOD(geometry, SegmentNative, jlong, packedLerpPoint)
(JNIEnv* env, jobject object, jfloat start_x, jfloat start_y, jfloat end_x,
 jfloat end_y, jfloat ratio) {
  return PackVecToJLong(
      SegmentNative_computeLerpPoint(start_x, start_y, end_x, end_y, ratio));
}

JNI_METHOD(geometry, SegmentNative, jfloat, project)
(JNIEnv* env, jobject object, jfloat start_x, jfloat start_y, jfloat end_x,
 jfloat end_y, jfloat point_x, jfloat point_y) {
  return SegmentNative_project(env, start_x, start_y, end_x, end_y, point_x,
                               point_y, &ThrowExceptionFromStatusCallback);
}

}  // extern "C"

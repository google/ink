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

#ifndef INK_GEOMETRY_INTERNAL_JNI_BOX_JNI_HELPER_H_
#define INK_GEOMETRY_INTERNAL_JNI_BOX_JNI_HELPER_H_

#include <jni.h>

#include "absl/base/nullability.h"
#include "absl/log/absl_check.h"
#include "ink/geometry/internal/jni/geometry_types_native.h"

namespace ink::jni {

// Writes `[box.x_min, box.y_min, box.x_max, box.y_max]` into `out_bounds`
// (non-null, length >= 4) without invoking JVM callbacks. If `out_bounds` is
// shorter than 4, JNI raises `ArrayIndexOutOfBoundsException`; callers must
// return to the JVM or check `env->ExceptionCheck()` before further JNI calls.
inline void FillJFloatArrayFromBoxOrThrow(JNIEnv* absl_nonnull env,
                                          const GeometryNative_Box& box,
                                          absl_nonnull jfloatArray out_bounds) {
  ABSL_CHECK_NE(out_bounds, nullptr);
  const jfloat values[4] = {box.x_min, box.y_min, box.x_max, box.y_max};
  env->SetFloatArrayRegion(out_bounds, 0, 4, values);
}

}  // namespace ink::jni

#endif  // INK_GEOMETRY_INTERNAL_JNI_BOX_JNI_HELPER_H_

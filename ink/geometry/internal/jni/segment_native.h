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

#ifndef INK_GEOMETRY_INTERNAL_JNI_SEGMENT_NATIVE_H_
#define INK_GEOMETRY_INTERNAL_JNI_SEGMENT_NATIVE_H_

#include "ink/geometry/internal/jni/geometry_types_native.h"
#include "ink/jni/internal/status_native.h"

// C-compatible library header for Kotlin-native bindings.

#ifdef __cplusplus
extern "C" {
#endif

GeometryNative_Vec SegmentNative_computeMidpoint(float start_x, float start_y,
                                                 float end_x, float end_y);

GeometryNative_Vec SegmentNative_computeLerpPoint(float start_x, float start_y,
                                                  float end_x, float end_y,
                                                  float ratio);

float SegmentNative_project(
    void* throw_from_status_pass_through, float start_x, float start_y,
    float end_x, float end_y, float point_x, float point_y,
    StatusNativeThrowFromStatusFn throw_from_status_callback);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // INK_GEOMETRY_INTERNAL_JNI_SEGMENT_NATIVE_H_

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

#ifndef INK_STROKES_INTERNAL_JNI_STROKES_TYPES_NATIVE_H_
#define INK_STROKES_INTERNAL_JNI_STROKES_TYPES_NATIVE_H_

#include <stdint.h>

// Shared C-ABI stroke value types for Kotlin-native and JNI bindings.

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  int tool_type_int;
  float x;
  float y;
  int64_t elapsed_time_millis;
  float stroke_unit_length_cm;
  float pressure;
  float tilt_radians;
  float orientation_radians;
  float barrel_twist_radians;
} StrokesNative_StrokeInput;

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // INK_STROKES_INTERNAL_JNI_STROKES_TYPES_NATIVE_H_

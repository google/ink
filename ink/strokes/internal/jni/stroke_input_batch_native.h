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

#ifndef INK_STROKES_INTERNAL_JNI_STROKE_INPUT_BATCH_NATIVE_H_
#define INK_STROKES_INTERNAL_JNI_STROKE_INPUT_BATCH_NATIVE_H_

#include <stdbool.h>
#include <stdint.h>

#include "ink/jni/internal/status_native.h"
#include "ink/strokes/internal/jni/strokes_types_native.h"

#ifdef __cplusplus
extern "C" {
#endif

int64_t StrokeInputBatchNative_create(void);

void StrokeInputBatchNative_free(int64_t native_pointer);

int StrokeInputBatchNative_getSize(int64_t native_pointer);

StrokesNative_StrokeInput StrokeInputBatchNative_getStrokeInput(
    int64_t native_pointer, int index);

int64_t StrokeInputBatchNative_getDurationMillis(int64_t native_pointer);

int StrokeInputBatchNative_getToolType(int64_t native_pointer);

float StrokeInputBatchNative_getStrokeUnitLengthCm(int64_t native_pointer);

bool StrokeInputBatchNative_hasStrokeUnitLength(int64_t native_pointer);

bool StrokeInputBatchNative_hasPressure(int64_t native_pointer);

bool StrokeInputBatchNative_hasTilt(int64_t native_pointer);

bool StrokeInputBatchNative_hasOrientation(int64_t native_pointer);

bool StrokeInputBatchNative_hasBarrelTwist(int64_t native_pointer);

int StrokeInputBatchNative_getNoiseSeed(int64_t native_pointer);

float StrokeInputBatchNative_getBasePaintAnimationPhase(int64_t native_pointer);

void MutableStrokeInputBatchNative_clear(int64_t native_pointer);

bool MutableStrokeInputBatchNative_appendSingle(
    void* throw_from_status_pass_through, int64_t native_pointer, int tool_type,
    float x, float y, int64_t elapsed_time_millis, float stroke_unit_length_cm,
    float pressure, float tilt, float orientation, float barrel_twist,
    StatusNativeThrowFromStatusFn throw_from_status_callback);

bool MutableStrokeInputBatchNative_appendBatch(
    void* throw_from_status_pass_through, int64_t native_pointer,
    int64_t append_from_native_pointer,
    StatusNativeThrowFromStatusFn throw_from_status_callback);

int64_t MutableStrokeInputBatchNative_newCopy(int64_t native_pointer);

void MutableStrokeInputBatchNative_setNoiseSeed(int64_t native_pointer,
                                                int seed);

void MutableStrokeInputBatchNative_setBasePaintAnimationPhase(
    int64_t native_pointer, float phase);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // INK_STROKES_INTERNAL_JNI_STROKE_INPUT_BATCH_NATIVE_H_

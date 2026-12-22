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

#ifndef INK_GEOMETRY_INTERNAL_JNI_VEC_JNI_HELPER_H_
#define INK_GEOMETRY_INTERNAL_JNI_VEC_JNI_HELPER_H_

#include <jni.h>

#include <bit>
#include <cstdint>

#include "ink/geometry/internal/jni/geometry_types_native.h"

namespace ink::jni {

// Calls back into the JVM to create a new ImmutableVec object
// with the provided input. The caller must check if an exception was thrown by
// this call, e.g. with env->ExceptionCheck(). If an exception was thrown, the
// caller must bail out instead of continuing execution.
jobject CreateJImmutableVecOrThrow(JNIEnv* env, float x, float y);
jobject CreateJImmutableVecOrThrow(JNIEnv* env, const GeometryNative_Vec& vec);

// Calls back into the JVM to populate an existing MutableVec object
// with the provided input. The caller must check if an exception was thrown by
// this call, e.g. with env->ExceptionCheck(). If an exception was thrown, the
// caller must bail out instead of continuing execution.
void FillJMutableVecOrThrow(JNIEnv* env, float x, float y, jobject mutable_vec);
void FillJMutableVecOrThrow(JNIEnv* env, const GeometryNative_Vec& vec,
                            jobject mutable_vec);

// Packs `vec`'s IEEE-754 float bit patterns into a single `jlong` (high 32 bits
// = `vec.x`, low 32 bits = `vec.y`) so 2D vector results can be returned across
// JNI as a primitive without allocating or invoking JVM callbacks.
inline jlong PackVecToJLong(const GeometryNative_Vec& vec) {
  static_assert(sizeof(uint32_t) == sizeof(float));
  const uint64_t x_bits = static_cast<uint64_t>(std::bit_cast<uint32_t>(vec.x))
                          << 32;
  const uint64_t y_bits = std::bit_cast<uint32_t>(vec.y);
  return static_cast<jlong>(x_bits | y_bits);
}

}  // namespace ink::jni

#endif  // INK_GEOMETRY_INTERNAL_JNI_VEC_JNI_HELPER_H_

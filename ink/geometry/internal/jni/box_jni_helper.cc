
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

#include "ink/geometry/internal/jni/box_jni_helper.h"

#include <jni.h>

#include "ink/geometry/internal/jni/geometry_types_native.h"
#include "ink/geometry/internal/jni/vec_jni_helper.h"
#include "ink/jni/internal/jni_jvm_interface.h"

namespace ink::jni {

jobject CreateJImmutableBoxOrThrow(JNIEnv* env, const GeometryNative_Box& box) {
  return env->CallStaticObjectMethod(
      ClassImmutableBox(env), MethodImmutableBoxFromTwoPoints(env),
      CreateJImmutableVecOrThrow(env, box.x_min, box.y_min),
      CreateJImmutableVecOrThrow(env, box.x_max, box.y_max));
}

void FillJMutableBoxOrThrow(JNIEnv* env, const GeometryNative_Box& box,
                            jobject mutable_box) {
  env->CallObjectMethod(mutable_box, MethodMutableBoxSetXBounds(env), box.x_min,
                        box.x_max);
  if (env->ExceptionCheck()) return;
  env->CallObjectMethod(mutable_box, MethodMutableBoxSetYBounds(env), box.y_min,
                        box.y_max);
}

}  // namespace ink::jni

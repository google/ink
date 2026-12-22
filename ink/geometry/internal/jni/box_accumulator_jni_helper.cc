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

#include "ink/geometry/internal/jni/box_accumulator_jni_helper.h"

#include <jni.h>

#include "ink/geometry/box.h"
#include "ink/geometry/box_accumulator.h"
#include "ink/jni/internal/jni_jvm_interface.h"

namespace ink::jni {

void FillJBoxAccumulatorOrThrow(JNIEnv* env,
                                const BoxAccumulator& box_accumulator,
                                jobject j_box_accumulator) {
  if (box_accumulator.IsEmpty()) {
    env->CallObjectMethod(j_box_accumulator, MethodBoxAccumulatorReset(env));
  } else {
    const Box box = *box_accumulator.AsBox();
    env->CallObjectMethod(j_box_accumulator,
                          MethodBoxAccumulatorPopulateFrom(env), box.XMin(),
                          box.YMin(), box.XMax(), box.YMax());
  }
}

}  // namespace ink::jni

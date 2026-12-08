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

#ifndef INK_BRUSH_INTERNAL_JNI_BRUSH_NATIVE_HELPER_H_
#define INK_BRUSH_INTERNAL_JNI_BRUSH_NATIVE_HELPER_H_

#include "ink/brush/version.h"

namespace ink::native {

// Converts the integer value of a Kotlin `Version` into a C++ `Version`.
Version IntToVersion(int version);

}  // namespace ink::native

#endif  // INK_BRUSH_INTERNAL_JNI_BRUSH_NATIVE_HELPER_H_

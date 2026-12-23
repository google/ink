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

#ifndef INK_JNI_INTERNAL_JNI_STRING_UTIL_H_
#define INK_JNI_INTERNAL_JNI_STRING_UTIL_H_

#include <jni.h>

#include <string>

#include "absl/base/nullability.h"
#include "absl/strings/string_view.h"

namespace ink {
namespace jni {

// Gets the contents of a JVM `String` object as a UTF8-encoded `std::string`.
// Returns an empty `std::string` if the JVM `String` object is null.
std::string JStringToStdString(JNIEnv* absl_nonnull env,
                               absl_nullable jstring j_string);

// Creates a new JVM `String` object from a UTF8-encoded `std::string`.
absl_nonnull jstring StdStringToJString(JNIEnv* absl_nonnull env,
                                        absl::string_view str);

// Converts an `absl::string_view to a JVM `jbyteArray`. Returns `nullptr` if
// the input string view is empty.
absl_nullable jbyteArray AbslStringViewToOptionalJByteArray(
    JNIEnv* absl_nonnull env, absl::string_view str);

// Converts a JVM `jbyteArray` to a `std::string`.
std::string JByteArrayToStdString(JNIEnv* absl_nonnull env,
                                  absl_nonnull jbyteArray byteArray);

}  // namespace jni
}  // namespace ink

#endif  // INK_JNI_INTERNAL_JNI_STRING_UTIL_H_

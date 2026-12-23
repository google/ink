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

#include "ink/jni/internal/jni_string_util.h"

#include <jni.h>

#include <string>

#include "absl/base/nullability.h"
#include "absl/log/absl_check.h"
#include "absl/strings/string_view.h"
#include "unicode/unistr.h"

namespace ink {
namespace jni {

std::string JStringToStdString(JNIEnv* absl_nonnull env,
                               absl_nullable jstring j_string) {
  if (j_string == nullptr) {
    return "";
  }
  // Note that generally despite the behavior of "attempt to not copy",
  // GetStringCritical still generally copies on Android. This is because
  // Android attempts to store strings as one byte per character when possible,
  // but this needs to return a buffer of char16_t. GetStringUTF needs to be
  // null-terminated, so it also doesn't avoid the copy even when the underlying
  // buffer has one-byte chars. If we want to at least avoid a heap-allocated
  // copy for short strings, we could have an absl::InlinedVector<jchar, N>
  // character buffer and copy to that with GetStringRegion:
  // https://developer.android.com/ndk/guides/jni-tips#utf-8-and-utf-16-strings
  //
  // In Ink's current usage, this is mostly to map texture IDs to textures
  // across the JNI boundary, and the map is constructed lazily and cached on
  // the C++ side. Or it's to construct Kotlin strings for structs that wrap
  // native objects, done once on initialization. That avoids the need to do
  // these conversions e.g. on every frame. So probably not worth the extra
  // complexity to optimize further.
  jsize length = env->GetStringLength(j_string);
  // There need to be no JNI operations between this and ReleaseStringCritical.
  const jchar* chars = env->GetStringCritical(j_string, nullptr);
  ABSL_CHECK_NE(chars, nullptr);
  icu::UnicodeString utf16_str = icu::UnicodeString(
      /*isTerminated*/ false, reinterpret_cast<const char16_t*>(chars), length);
  std::string utf8_str;
  utf16_str.toUTF8String(utf8_str);
  env->ReleaseStringCritical(j_string, chars);
  return utf8_str;
}

absl_nonnull jstring StdStringToJString(JNIEnv* absl_nonnull env,
                                        absl::string_view str) {
  icu::UnicodeString utf16_str = icu::UnicodeString::fromUTF8(str);
  return env->NewString(reinterpret_cast<const jchar*>(utf16_str.getBuffer()),
                        utf16_str.length());
}

absl_nullable jbyteArray AbslStringViewToOptionalJByteArray(
    JNIEnv* absl_nonnull env, absl::string_view str) {
  if (str.empty()) {
    return nullptr;
  }
  jbyteArray array = env->NewByteArray(str.size());
  env->SetByteArrayRegion(array, 0, str.size(),
                          reinterpret_cast<const jbyte*>(str.data()));
  return array;
}

std::string JByteArrayToStdString(JNIEnv* absl_nonnull env,
                                  absl_nonnull jbyteArray byteArray) {
  ABSL_CHECK_NE(byteArray, nullptr);
  jsize length = env->GetArrayLength(byteArray);
  jbyte* buffer = env->GetByteArrayElements(byteArray, nullptr);
  ABSL_CHECK(buffer != nullptr);
  std::string result(reinterpret_cast<char*>(buffer), length);
  env->ReleaseByteArrayElements(byteArray, buffer, JNI_ABORT);
  return result;
}

}  // namespace jni
}  // namespace ink

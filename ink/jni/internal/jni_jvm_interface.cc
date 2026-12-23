// Copyright 2025 Google LLC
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

#include "ink/jni/internal/jni_jvm_interface.h"

#include <jni.h>

#include "absl/log/absl_check.h"

namespace ink::jni {

namespace {

static jclass class_native_exception_handling = nullptr;
static jmethodID method_native_exception_handling_throw_for_non_ok_status =
    nullptr;

static jclass class_color_callbacks = nullptr;
static jmethodID method_color_callbacks_compose_color_long_from_components =
    nullptr;

static jclass class_stroke_input = nullptr;
static jmethodID method_stroke_input_update = nullptr;

jmethodID GetMethodId(JNIEnv* env, jclass cached_class, const char* method_name,
                      const char* signature) {
  jmethodID method_id = env->GetMethodID(cached_class, method_name, signature);
  ABSL_CHECK_NE(method_id, nullptr) << "Method not found: " << method_name;
  return method_id;
}

jmethodID GetStaticMethodId(JNIEnv* env, jclass cached_class,
                            const char* method_name, const char* signature) {
  jmethodID method_id =
      env->GetStaticMethodID(cached_class, method_name, signature);
  ABSL_CHECK_NE(method_id, nullptr)
      << "Static method not found: " << method_name;
  return method_id;
}

jclass FindAndCacheClass(JNIEnv* env, const char* class_name) {
  jclass cached_class = env->FindClass(class_name);
  ABSL_CHECK_NE(cached_class, nullptr) << "Class not found: " << class_name;
  return static_cast<jclass>(env->NewGlobalRef(cached_class));
}

}  // namespace

jclass ClassNativeExceptionHandling(JNIEnv* env) {
  if (class_native_exception_handling == nullptr) {
    class_native_exception_handling = FindAndCacheClass(
        env, "androidx/ink/nativeloader/NativeExceptionHandling");
  }
  return class_native_exception_handling;
}

jmethodID MethodNativeExceptionHandlingThrowForNonOkStatus(JNIEnv* env) {
  if (method_native_exception_handling_throw_for_non_ok_status == nullptr) {
    method_native_exception_handling_throw_for_non_ok_status =
        GetStaticMethodId(env, ClassNativeExceptionHandling(env),
                          "throwForNonOkStatus", "(ILjava/lang/String;)V");
  }
  return method_native_exception_handling_throw_for_non_ok_status;
}

jclass ClassColorCallbacks(JNIEnv* env) {
  if (class_color_callbacks == nullptr) {
    class_color_callbacks =
        FindAndCacheClass(env, "androidx/ink/brush/ColorCallbacks");
  }
  return class_color_callbacks;
}

jmethodID MethodColorCallbacksComposeColorLongFromComponents(JNIEnv* env) {
  if (method_color_callbacks_compose_color_long_from_components == nullptr) {
    method_color_callbacks_compose_color_long_from_components =
        GetStaticMethodId(env, ClassColorCallbacks(env),
                          "composeColorLongFromComponents", "(IFFFF)J");
  }
  return method_color_callbacks_compose_color_long_from_components;
}

jclass ClassStrokeInput(JNIEnv* env) {
  if (class_stroke_input == nullptr) {
    class_stroke_input =
        FindAndCacheClass(env, "androidx/ink/strokes/StrokeInput");
  }
  return class_stroke_input;
}

jmethodID MethodStrokeInputUpdate(JNIEnv* env) {
  if (method_stroke_input_update == nullptr) {
    method_stroke_input_update =
        GetMethodId(env, ClassStrokeInput(env), "update", "(FFJIFFFFF)V");
  }
  return method_stroke_input_update;
}

}  // namespace ink::jni

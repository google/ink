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

#include <jni.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "ink/jni/internal/jni_defines.h"
#include "ink/jni/internal/native_object_helper.h"
#include "ink/jni/internal/status_jni_helper.h"
#include "ink/rendering/opengl/opengl_renderer.h"
#include "ink/rendering/opengl/opengl_renderer_native.h"
#include "ink/rendering/opengl/opengl_texture_store.h"

namespace {

using ::ink::jni::ThrowExceptionFromStatus;
using ::ink::jni::ThrowExceptionFromStatusCallback;
using ::ink::native::NewNativeObject;
using ::ink::rendering::opengl::OpenGlRenderer;
using ::ink::rendering::opengl::OpenGlTextureData;
using ::ink::rendering::opengl::OpenGlTextureStore;

OpenGlRenderer::FramebufferColorEncoding ToFramebufferColorEncoding(
    jint encoding) {
  switch (encoding) {
    case kOpenGlFramebufferColorEncodingSrgb:
      return OpenGlRenderer::FramebufferColorEncoding::kSrgb;
    case kOpenGlFramebufferColorEncodingLinear:
      return OpenGlRenderer::FramebufferColorEncoding::kLinear;
    case kOpenGlFramebufferColorEncodingAuto:
    default:
      return OpenGlRenderer::FramebufferColorEncoding::kAuto;
  }
}

// Holds JNI global references for invoking a Kotlin `GLTextureStore` lazily
// during draw calls on any JVM-attached GL thread.
class JniTextureStoreState {
 public:
  static absl::StatusOr<std::shared_ptr<JniTextureStoreState>> Create(
      JNIEnv* env, jobject texture_store) {
    JavaVM* jvm = nullptr;
    if (env->GetJavaVM(&jvm) != JNI_OK || jvm == nullptr) {
      return absl::InternalError("Failed to obtain JavaVM from JNIEnv.");
    }

    jclass store_cls = env->GetObjectClass(texture_store);
    if (store_cls == nullptr) {
      return absl::InternalError("Failed to inspect GLTextureStore class.");
    }
    jmethodID get_method = env->GetMethodID(
        store_cls, "get",
        "(Ljava/lang/String;)Landroidx/ink/rendering/gl/GLTextureData;");
    env->DeleteLocalRef(store_cls);
    if (get_method == nullptr) {
      return absl::InternalError(
          "GLTextureStore.get(String) -> GLTextureData method not found.");
    }

    jclass local_data_cls =
        env->FindClass("androidx/ink/rendering/gl/GLTextureData");
    if (local_data_cls == nullptr) {
      return absl::InternalError(
          "androidx/ink/rendering/gl/GLTextureData class not found.");
    }
    jmethodID gl_texture_id_method =
        env->GetMethodID(local_data_cls, "getGlTextureId", "()I");
    jmethodID width_method =
        env->GetMethodID(local_data_cls, "getWidth", "()I");
    jmethodID height_method =
        env->GetMethodID(local_data_cls, "getHeight", "()I");
    jmethodID rgba8_pixels_method =
        env->GetMethodID(local_data_cls, "getRgba8Pixels", "()[B");
    jmethodID is_premultiplied_method =
        env->GetMethodID(local_data_cls, "isPremultiplied", "()Z");

    if (gl_texture_id_method == nullptr || width_method == nullptr ||
        height_method == nullptr || rgba8_pixels_method == nullptr ||
        is_premultiplied_method == nullptr) {
      env->DeleteLocalRef(local_data_cls);
      return absl::InternalError(
          "Required GLTextureData getter methods were not found.");
    }

    auto state = std::shared_ptr<JniTextureStoreState>(new JniTextureStoreState(
        jvm, env->NewGlobalRef(texture_store),
        static_cast<jclass>(env->NewGlobalRef(local_data_cls)), get_method,
        gl_texture_id_method, width_method, height_method, rgba8_pixels_method,
        is_premultiplied_method));
    env->DeleteLocalRef(local_data_cls);
    return state;
  }

  ~JniTextureStoreState() {
    JNIEnv* env = nullptr;
    if (jvm_ != nullptr &&
        jvm_->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) ==
            JNI_OK &&
        env != nullptr) {
      if (store_ref_ != nullptr) env->DeleteGlobalRef(store_ref_);
      if (data_class_ != nullptr) env->DeleteGlobalRef(data_class_);
    }
  }

  std::optional<OpenGlTextureData> GetTexture(
      absl::string_view texture_id) const {
    JNIEnv* env = nullptr;
    if (jvm_ == nullptr ||
        jvm_->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) !=
            JNI_OK ||
        env == nullptr) {
      return std::nullopt;
    }
    if (env->ExceptionCheck()) {
      return std::nullopt;
    }

    std::string id_str(texture_id);
    jstring j_id = env->NewStringUTF(id_str.c_str());
    if (j_id == nullptr) {
      return std::nullopt;
    }
    jobject j_data = env->CallObjectMethod(store_ref_, get_method_, j_id);
    env->DeleteLocalRef(j_id);
    if (env->ExceptionCheck() || j_data == nullptr) {
      if (j_data != nullptr) env->DeleteLocalRef(j_data);
      return std::nullopt;
    }

    OpenGlTextureData data;
    data.gl_texture_id = static_cast<uint32_t>(
        env->CallIntMethod(j_data, gl_texture_id_method_));
    data.width =
        static_cast<int32_t>(env->CallIntMethod(j_data, width_method_));
    data.height =
        static_cast<int32_t>(env->CallIntMethod(j_data, height_method_));
    data.is_premultiplied =
        env->CallBooleanMethod(j_data, is_premultiplied_method_) != JNI_FALSE;

    auto j_pixels = static_cast<jbyteArray>(
        env->CallObjectMethod(j_data, rgba8_pixels_method_));
    if (!env->ExceptionCheck() && j_pixels != nullptr) {
      jsize len = env->GetArrayLength(j_pixels);
      if (len > 0) {
        data.rgba8_pixels.resize(static_cast<size_t>(len));
        env->GetByteArrayRegion(
            j_pixels, 0, len,
            reinterpret_cast<jbyte*>(data.rgba8_pixels.data()));
      }
      env->DeleteLocalRef(j_pixels);
    }
    env->DeleteLocalRef(j_data);

    if (env->ExceptionCheck()) {
      return std::nullopt;
    }
    return data;
  }

 private:
  JniTextureStoreState(JavaVM* jvm, jobject store_ref, jclass data_class,
                       jmethodID get_method, jmethodID gl_texture_id_method,
                       jmethodID width_method, jmethodID height_method,
                       jmethodID rgba8_pixels_method,
                       jmethodID is_premultiplied_method)
      : jvm_(jvm),
        store_ref_(store_ref),
        data_class_(data_class),
        get_method_(get_method),
        gl_texture_id_method_(gl_texture_id_method),
        width_method_(width_method),
        height_method_(height_method),
        rgba8_pixels_method_(rgba8_pixels_method),
        is_premultiplied_method_(is_premultiplied_method) {}

  JavaVM* jvm_;
  jobject store_ref_;
  jclass data_class_;
  jmethodID get_method_;
  jmethodID gl_texture_id_method_;
  jmethodID width_method_;
  jmethodID height_method_;
  jmethodID rgba8_pixels_method_;
  jmethodID is_premultiplied_method_;
};

}  // namespace

extern "C" {

JNI_METHOD(rendering_gl, GLRendererNative, jlong, create)
(JNIEnv* env, jobject object, jint sample_count, jboolean has_stencil_buffer,
 jint framebuffer_color_encoding, jobject texture_store) {
  std::shared_ptr<OpenGlTextureStore> cpp_texture_store;
  if (texture_store != nullptr) {
    absl::StatusOr<std::shared_ptr<JniTextureStoreState>> state =
        JniTextureStoreState::Create(env, texture_store);
    if (!state.ok()) {
      ThrowExceptionFromStatus(env, state.status());
      return 0;
    }
    std::shared_ptr<JniTextureStoreState> captured = std::move(*state);
    cpp_texture_store = std::make_shared<OpenGlTextureStore>(
        [captured = std::move(captured)](absl::string_view texture_id) {
          return captured->GetTexture(texture_id);
        });
  }

  OpenGlRenderer::Options options;
  options.sample_count =
      sample_count >= 0 ? std::make_optional<int>(sample_count) : std::nullopt;
  options.has_stencil_buffer = has_stencil_buffer != JNI_FALSE;
  options.framebuffer_color_encoding =
      ToFramebufferColorEncoding(framebuffer_color_encoding);

  absl::StatusOr<OpenGlRenderer> renderer =
      OpenGlRenderer::Create(std::move(cpp_texture_store), options);
  if (!renderer.ok()) {
    ThrowExceptionFromStatus(env, renderer.status());
    return 0;
  }
  return NewNativeObject<OpenGlRenderer>(std::move(*renderer));
}

JNI_METHOD(rendering_gl, GLRendererNative, void, drawInProgressStroke)
(JNIEnv* env, jobject object, jlong native_ptr,
 jlong in_progress_stroke_native_ptr, jint viewport_width, jint viewport_height,
 jfloat stroke_to_screen_transform_m00, jfloat stroke_to_screen_transform_m10,
 jfloat stroke_to_screen_transform_m20, jfloat stroke_to_screen_transform_m01,
 jfloat stroke_to_screen_transform_m11, jfloat stroke_to_screen_transform_m21,
 jlong animator_clock_state_millis) {
  OpenGlRendererNative_drawInProgressStroke(
      env, native_ptr, in_progress_stroke_native_ptr, viewport_width,
      viewport_height, stroke_to_screen_transform_m00,
      stroke_to_screen_transform_m10, stroke_to_screen_transform_m20,
      stroke_to_screen_transform_m01, stroke_to_screen_transform_m11,
      stroke_to_screen_transform_m21, animator_clock_state_millis,
      &ThrowExceptionFromStatusCallback);
}

JNI_METHOD(rendering_gl, GLRendererNative, void, drawStroke)
(JNIEnv* env, jobject object, jlong native_ptr, jlong stroke_native_ptr,
 jint viewport_width, jint viewport_height,
 jfloat stroke_to_screen_transform_m00, jfloat stroke_to_screen_transform_m10,
 jfloat stroke_to_screen_transform_m20, jfloat stroke_to_screen_transform_m01,
 jfloat stroke_to_screen_transform_m11, jfloat stroke_to_screen_transform_m21,
 jlong animator_clock_state_millis) {
  OpenGlRendererNative_drawStroke(
      env, native_ptr, stroke_native_ptr, viewport_width, viewport_height,
      stroke_to_screen_transform_m00, stroke_to_screen_transform_m10,
      stroke_to_screen_transform_m20, stroke_to_screen_transform_m01,
      stroke_to_screen_transform_m11, stroke_to_screen_transform_m21,
      animator_clock_state_millis, &ThrowExceptionFromStatusCallback);
}

JNI_METHOD(rendering_gl, GLRendererNative, void, destroy)
(JNIEnv* env, jobject object, jlong native_ptr) {
  OpenGlRendererNative_destroy(native_ptr);
}

JNI_METHOD(rendering_gl, GLRendererNative, void, free)
(JNIEnv* env, jobject object, jlong native_ptr) {
  OpenGlRendererNative_free(native_ptr);
}

}  // extern "C"

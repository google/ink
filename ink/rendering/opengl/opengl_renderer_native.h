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

#ifndef INK_RENDERING_OPENGL_OPENGL_RENDERER_NATIVE_H_
#define INK_RENDERING_OPENGL_OPENGL_RENDERER_NATIVE_H_

// C-compatible library header for Kotlin/Native and JNI bindings.

#include <stdbool.h>
#include <stdint.h>

#include "ink/jni/internal/status_native.h"

#ifdef __cplusplus
extern "C" {
#endif

// The `native_ptr` parameter of these functions contains the raw pointer to a
// C++ `ink::rendering::opengl::OpenGlRenderer` object stored in Kotlin on
// `GLRenderer.nativePointer`.

// Framebuffer color encoding modes matching
// `ink::rendering::opengl::OpenGlRenderer::FramebufferColorEncoding`.
enum OpenGlNativeFramebufferColorEncoding {
  kOpenGlFramebufferColorEncodingAuto = 0,
  kOpenGlFramebufferColorEncodingSrgb = 1,
  kOpenGlFramebufferColorEncodingLinear = 2,
};

// Result populated by `OpenGlNativeGetTextureFn`.
typedef struct OpenGlNativeTextureResult {
  uint32_t gl_texture_id;
  int32_t width;
  int32_t height;
  const uint8_t* rgba8_pixels;
  int32_t rgba8_byte_count;
  bool is_premultiplied;
} OpenGlNativeTextureResult;

// Callback signature for supplying texture metadata or pixel data for
// `texture_id`. Populates `*out_result` and returns `true` if found; returns
// `false` otherwise. `pass_through` is the opaque pointer registered alongside
// the callback.
typedef bool (*OpenGlNativeGetTextureFn)(void* pass_through,
                                         const char* texture_id,
                                         OpenGlNativeTextureResult* out_result);

// Callback signature for releasing a non-null `rgba8_pixels` buffer returned by
// `OpenGlNativeGetTextureFn`. `pass_through` is the opaque pointer registered
// alongside the callback.
typedef void (*OpenGlNativeReleasePixelsFn)(void* pass_through,
                                            const uint8_t* pixels);

// Creates a heap-allocated `ink::rendering::opengl::OpenGlRenderer` in the
// currently bound OpenGL ES 3.0+ context, returning a raw pointer to it (or 0
// after invoking `throw_from_status_callback` with
// `throw_from_status_pass_through` on failure).
//
// * `throw_from_status_pass_through`: Call-scoped opaque pointer forwarded only
//   synchronously to `throw_from_status_callback` if creation fails.
// * `sample_count`: MSAA sample count when `>= 1` (`1` disables both MSAA and
//   shader-based anti-aliasing), or `< 0` (conventionally `-1`) to enable
//   shader-based anti-aliasing. `0` is invalid and fails with an
//   invalid-argument error.
// * `texture_callback_pass_through`: Opaque caller-owned pointer (for example,
//   a Kotlin/Native `StableRef`) forwarded as `pass_through` to
//   `get_texture_callback` and `release_pixels_callback` during draw calls. If
//   non-null, it must remain valid until `OpenGlRendererNative_destroy`
//   completes (or `OpenGlRendererNative_free` if `OpenGlRendererNative_destroy`
//   is not called).
// * `get_texture_callback` / `release_pixels_callback`: Optional lazy texture
//   lookup hooks. Whenever `get_texture_callback` returns `true` with a
//   non-null `out_result->rgba8_pixels`, the renderer copies
//   `out_result->rgba8_byte_count` bytes (when `> 0`) and immediately invokes
//   `release_pixels_callback` (if non-null) with
//   `texture_callback_pass_through` and `out_result->rgba8_pixels`.
int64_t OpenGlRendererNative_create(
    void* throw_from_status_pass_through, int32_t sample_count,
    bool has_stencil_buffer, int32_t framebuffer_color_encoding,
    void* texture_callback_pass_through,
    OpenGlNativeGetTextureFn get_texture_callback,
    OpenGlNativeReleasePixelsFn release_pixels_callback,
    StatusNativeThrowFromStatusFn throw_from_status_callback);

// Draws an `InProgressStroke` into the currently bound framebuffer.
void OpenGlRendererNative_drawInProgressStroke(
    void* throw_from_status_pass_through, int64_t native_ptr,
    int64_t in_progress_stroke_native_ptr, int32_t viewport_width,
    int32_t viewport_height, float stroke_to_screen_transform_m00,
    float stroke_to_screen_transform_m10, float stroke_to_screen_transform_m20,
    float stroke_to_screen_transform_m01, float stroke_to_screen_transform_m11,
    float stroke_to_screen_transform_m21, int64_t animator_clock_state_millis,
    StatusNativeThrowFromStatusFn throw_from_status_callback);

// Draws a completed `Stroke` into the currently bound framebuffer.
void OpenGlRendererNative_drawStroke(
    void* throw_from_status_pass_through, int64_t native_ptr,
    int64_t stroke_native_ptr, int32_t viewport_width, int32_t viewport_height,
    float stroke_to_screen_transform_m00, float stroke_to_screen_transform_m10,
    float stroke_to_screen_transform_m20, float stroke_to_screen_transform_m01,
    float stroke_to_screen_transform_m11, float stroke_to_screen_transform_m21,
    int64_t animator_clock_state_millis,
    StatusNativeThrowFromStatusFn throw_from_status_callback);

// Releases OpenGL resources owned by the renderer on the current GL thread.
// Idempotent; must be called before deleting the GL context.
void OpenGlRendererNative_destroy(int64_t native_ptr);

// Deletes the heap-allocated `OpenGlRenderer` instance. Safe to call from any
// thread once `OpenGlRendererNative_destroy` has run on the GL thread.
void OpenGlRendererNative_free(int64_t native_ptr);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // INK_RENDERING_OPENGL_OPENGL_RENDERER_NATIVE_H_

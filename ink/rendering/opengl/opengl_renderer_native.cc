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

#include "ink/rendering/opengl/opengl_renderer_native.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/log/absl_check.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "absl/time/time.h"
#include "ink/geometry/affine_transform.h"
#include "ink/jni/internal/native_object_helper.h"
#include "ink/jni/internal/status_native.h"
#include "ink/rendering/opengl/opengl_renderer.h"
#include "ink/rendering/opengl/opengl_texture_store.h"
#include "ink/strokes/in_progress_stroke.h"
#include "ink/strokes/internal/jni/in_progress_stroke_native_helper.h"
#include "ink/strokes/stroke.h"

namespace {

using ::ink::AffineTransform;
using ::ink::InProgressStroke;
using ::ink::Stroke;
using ::ink::native::CastToMutableObject;
using ::ink::native::CastToObject;
using ::ink::native::DeleteNativeObject;
using ::ink::native::InProgressStrokeWrapper;
using ::ink::native::NewNativeObject;
using ::ink::rendering::opengl::OpenGlRenderer;
using ::ink::rendering::opengl::OpenGlTextureData;
using ::ink::rendering::opengl::OpenGlTextureStore;

// Builds an orthographic 2D transform mapping viewport pixel coordinates
// (origin at top-left `(0, 0)`, bottom-right at `(width, height)`, Y-down) to
// OpenGL normalized device coordinates (NDC, spanning `[-1, 1]` on both axes,
// with `(-1, 1)` at top-left and `(1, -1)` at bottom-right, Y-up). Scales an
// axis to `0` if its viewport dimension is `<= 0`.
AffineTransform OrthographicCanvasToNdc(int32_t width, int32_t height) {
  float sx = width > 0 ? 2.0f / static_cast<float>(width) : 0.0f;
  float sy = height > 0 ? -2.0f / static_cast<float>(height) : 0.0f;
  return AffineTransform(sx, 0.0f, -1.0f, 0.0f, sy, 1.0f);
}

OpenGlRenderer::FramebufferColorEncoding ToFramebufferColorEncoding(
    int32_t encoding) {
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

}  // namespace

extern "C" {

int64_t OpenGlRendererNative_create(
    void* throw_from_status_pass_through, int32_t sample_count,
    bool has_stencil_buffer, int32_t framebuffer_color_encoding,
    void* texture_callback_pass_through,
    OpenGlNativeGetTextureFn get_texture_callback,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  std::shared_ptr<OpenGlTextureStore> texture_store;
  if (get_texture_callback != nullptr) {
    texture_store = std::make_shared<OpenGlTextureStore>(
        [texture_callback_pass_through, get_texture_callback](
            absl::string_view texture_id) -> std::optional<OpenGlTextureData> {
          std::string id_str(texture_id);
          OpenGlNativeTextureResult result{};
          OpenGlTextureData data;
          // This can't be a lambda capture since it needs to go through the C
          // interface, so data.rgba8_pixels is passed through void*.
          auto* pixels_ptr = &data.rgba8_pixels;
          auto pixel_alloc_callback = [](void* pass_through,
                                         int32_t size) -> uint8_t* {
            ABSL_CHECK_NE(pass_through, nullptr);
            ABSL_CHECK_GE(size, 0);
            auto& pixels = *static_cast<decltype(pixels_ptr)>(pass_through);
            pixels.resize(size);
            return pixels.data();
          };
          if (!get_texture_callback(texture_callback_pass_through,
                                    id_str.c_str(), &result, pixels_ptr,
                                    pixel_alloc_callback)) {
            return std::nullopt;
          }

          data.gl_texture_id = result.gl_texture_id;
          data.width = result.width;
          data.height = result.height;
          data.is_premultiplied = result.is_premultiplied;
          return data;
        });
  }

  OpenGlRenderer::Options options;
  options.sample_count =
      sample_count >= 0 ? std::make_optional(sample_count) : std::nullopt;
  options.has_stencil_buffer = has_stencil_buffer;
  options.framebuffer_color_encoding =
      ToFramebufferColorEncoding(framebuffer_color_encoding);

  absl::StatusOr<OpenGlRenderer> renderer =
      OpenGlRenderer::Create(std::move(texture_store), options);
  if (!renderer.ok()) {
    if (throw_from_status_callback != nullptr) {
      throw_from_status_callback(throw_from_status_pass_through,
                                 &renderer.status());
    }
    return 0;
  }

  return NewNativeObject<OpenGlRenderer>(std::move(*renderer));
}

void OpenGlRendererNative_drawInProgressStroke(
    void* throw_from_status_pass_through, int64_t native_ptr,
    int64_t in_progress_stroke_native_ptr, int32_t viewport_width,
    int32_t viewport_height, float stroke_to_screen_transform_m00,
    float stroke_to_screen_transform_m10, float stroke_to_screen_transform_m20,
    float stroke_to_screen_transform_m01, float stroke_to_screen_transform_m11,
    float stroke_to_screen_transform_m21, int64_t animator_clock_state_millis,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  OpenGlRenderer& renderer = CastToMutableObject<OpenGlRenderer>(native_ptr);
  const InProgressStroke& in_progress_stroke =
      CastToObject<InProgressStrokeWrapper>(in_progress_stroke_native_ptr)
          .Stroke();
  AffineTransform object_to_canvas(
      stroke_to_screen_transform_m00, stroke_to_screen_transform_m10,
      stroke_to_screen_transform_m20, stroke_to_screen_transform_m01,
      stroke_to_screen_transform_m11, stroke_to_screen_transform_m21);
  AffineTransform canvas_to_ndc =
      OrthographicCanvasToNdc(viewport_width, viewport_height);
  absl::Status status =
      renderer.Draw(in_progress_stroke, object_to_canvas, canvas_to_ndc,
                    absl::Milliseconds(animator_clock_state_millis));
  if (!status.ok() && throw_from_status_callback != nullptr) {
    throw_from_status_callback(throw_from_status_pass_through, &status);
  }
}

void OpenGlRendererNative_drawStroke(
    void* throw_from_status_pass_through, int64_t native_ptr,
    int64_t stroke_native_ptr, int32_t viewport_width, int32_t viewport_height,
    float stroke_to_screen_transform_m00, float stroke_to_screen_transform_m10,
    float stroke_to_screen_transform_m20, float stroke_to_screen_transform_m01,
    float stroke_to_screen_transform_m11, float stroke_to_screen_transform_m21,
    int64_t animator_clock_state_millis,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  OpenGlRenderer& renderer = CastToMutableObject<OpenGlRenderer>(native_ptr);
  const Stroke& stroke = CastToObject<Stroke>(stroke_native_ptr);
  AffineTransform object_to_canvas(
      stroke_to_screen_transform_m00, stroke_to_screen_transform_m10,
      stroke_to_screen_transform_m20, stroke_to_screen_transform_m01,
      stroke_to_screen_transform_m11, stroke_to_screen_transform_m21);
  AffineTransform canvas_to_ndc =
      OrthographicCanvasToNdc(viewport_width, viewport_height);
  absl::Status status =
      renderer.Draw(stroke, object_to_canvas, canvas_to_ndc,
                    absl::Milliseconds(animator_clock_state_millis));
  if (!status.ok() && throw_from_status_callback != nullptr) {
    throw_from_status_callback(throw_from_status_pass_through, &status);
  }
}

void OpenGlRendererNative_destroy(int64_t native_ptr) {
  if (native_ptr != 0) {
    CastToMutableObject<OpenGlRenderer>(native_ptr).Destroy();
  }
}

void OpenGlRendererNative_free(int64_t native_ptr) {
  DeleteNativeObject<OpenGlRenderer>(native_ptr);
}

}  // extern "C"

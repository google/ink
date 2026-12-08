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

#ifndef INK_RENDERING_OPENGL_OPENGL_RENDERER_H_
#define INK_RENDERING_OPENGL_OPENGL_RENDERER_H_

#include <memory>
#include <optional>

#include "absl/base/nullability.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/time/time.h"
#include "ink/geometry/affine_transform.h"
#include "ink/rendering/opengl/opengl_texture_store.h"
#include "ink/strokes/in_progress_stroke.h"
#include "ink/strokes/stroke.h"

namespace ink::rendering::opengl {

// Callback signature for resolving OpenGL ES 3.0 entry points by name
// (matching `eglGetProcAddress` / `wglGetProcAddress` / `glXGetProcAddress`).
using GlGetProcAddressFn = void* (*)(const char*);

// OpenGL ES 3.0 C++ renderer for Ink strokes.
//
// All methods (`Create`, `Draw`, `Destroy`) must be called on the thread where
// the owning OpenGL ES 3.0 context is current. Call `Destroy()` explicitly on
// the GL thread before destroying the GL context so GPU resources are cleanly
// released.
class OpenGlRenderer {
 public:
  // Controls whether output colors are emitted as premultiplied linear sRGB
  // (for `GL_SRGB8_ALPHA8` attachments with hardware linear<->sRGB blending) or
  // sRGB-encoded directly (for non-sRGB `GL_RGBA8` surfaces).
  enum class FramebufferColorEncoding {
    // Queries `GL_FRAMEBUFFER_ATTACHMENT_COLOR_ENCODING` on the currently bound
    // draw framebuffer at draw time.
    kAuto,
    // Assumes an sRGB draw framebuffer (`GL_SRGB8_ALPHA8`).
    kSrgb,
    // Assumes a non-sRGB linear draw framebuffer (`GL_RGBA8`) and applies
    // linear-to-sRGB encoding before output.
    kLinear,
  };

  struct Options {
    // Number of MSAA samples for hardware anti-aliasing, or `std::nullopt` to
    // enable shader-based anti-aliasing instead. Set to `1` to disable both
    // MSAA and shader-based anti-aliasing.
    std::optional<int> sample_count = std::nullopt;

    // Whether the bound framebuffer has a stencil attachment (required for
    // `BrushPaint::SelfOverlap::kDiscard`). When false, `kDiscard` paint
    // preferences fall back to the next preference in `coat.paint_preferences`.
    bool has_stencil_buffer = true;

    // Framebuffer color encoding handling.
    FramebufferColorEncoding framebuffer_color_encoding =
        FramebufferColorEncoding::kAuto;

    // Optional GL function loader callback. When null, `OpenGlRenderer`
    // resolves GLES 3.0 entry points dynamically via `dlsym` /
    // `eglGetProcAddress`.
    GlGetProcAddressFn get_proc_address = nullptr;
  };

  // Returns the default `Options` used by `Create()` when none are specified.
  static constexpr Options DefaultOptions() { return Options{}; }

  // Creates and initializes an `OpenGlRenderer` in the currently bound OpenGL
  // ES 3.0+ context.
  //
  // `texture_store`: Optional texture store used to resolve brush paint
  //   textures by client texture ID. If null, textured brushes render without
  //   texture layers.
  // `options`: Configuration options for anti-aliasing, stencil support,
  //   framebuffer color encoding, and GL symbol loading.
  static absl::StatusOr<OpenGlRenderer> Create(
      absl_nullable std::shared_ptr<const OpenGlTextureStore> texture_store =
          nullptr,
      Options options = DefaultOptions());

  OpenGlRenderer(const OpenGlRenderer&) = delete;
  OpenGlRenderer& operator=(const OpenGlRenderer&) = delete;
  OpenGlRenderer(OpenGlRenderer&&) noexcept;
  OpenGlRenderer& operator=(OpenGlRenderer&&) noexcept;
  ~OpenGlRenderer();

  // Draws an `InProgressStroke` into the currently bound framebuffer.
  //
  // `in_progress_stroke`: The in-progress stroke to render.
  // `object_to_canvas`: Affine transform from stroke coordinates to
  //   render-target hardware pixel coordinates so shader-based anti-aliasing
  //   computes accurate pixel coverage.
  // `canvas_to_ndc`: Affine transform mapping render-target hardware pixel
  //   coordinates to Y-up normalized device coordinates (`[-1, 1]`, with
  //   top-left at `(-1, 1)` and bottom-right at `(1, -1)`).
  // `animator_clock_state`: Current state of the paint animation clock.
  absl::Status Draw(const InProgressStroke& in_progress_stroke,
                    const AffineTransform& object_to_canvas,
                    const AffineTransform& canvas_to_ndc,
                    absl::Duration animator_clock_state = absl::ZeroDuration());

  // Draws a finished `Stroke` into the currently bound framebuffer.
  //
  // `stroke`: The finished stroke to render.
  // `object_to_canvas`: Affine transform from stroke coordinates to
  //   render-target hardware pixel coordinates so shader-based anti-aliasing
  //   computes accurate pixel coverage.
  // `canvas_to_ndc`: Affine transform mapping render-target hardware pixel
  //   coordinates to Y-up normalized device coordinates (`[-1, 1]`, with
  //   top-left at `(-1, 1)` and bottom-right at `(1, -1)`).
  // `animator_clock_state`: Current state of the paint animation clock.
  absl::Status Draw(const Stroke& stroke,
                    const AffineTransform& object_to_canvas,
                    const AffineTransform& canvas_to_ndc,
                    absl::Duration animator_clock_state = absl::ZeroDuration());

  // Releases all OpenGL resources owned by this renderer. Must be called on
  // the thread with the owning GL context current. Safe to call multiple times.
  void Destroy();

  // Returns the configured MSAA sample count (`std::nullopt` for shader AA).
  std::optional<int> GetSampleCount() const;

 private:
  struct Impl;
  explicit OpenGlRenderer(std::unique_ptr<Impl> impl);

  std::unique_ptr<Impl> impl_;
};

}  // namespace ink::rendering::opengl

#endif  // INK_RENDERING_OPENGL_OPENGL_RENDERER_H_

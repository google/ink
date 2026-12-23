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

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "absl/base/nullability.h"
#include "absl/container/flat_hash_map.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "absl/time/time.h"
#include "absl/types/span.h"
#include "ink/brush/brush_paint.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/mesh.h"
#include "ink/geometry/point.h"
#include "ink/rendering/common/stroke_attribute_helpers.h"
#include "ink/rendering/common/wgsl_shader_helpers.h"
#include "ink/rendering/opengl/gl_functions.h"
#include "ink/rendering/opengl/gl_pipeline_resources.h"
#include "ink/rendering/opengl/opengl_texture_store.h"
#include "ink/rendering/opengl/scoped_gl_state.h"
#include "ink/rendering/opengl/shader_uniforms.h"
#include "ink/strokes/in_progress_stroke.h"
#include "ink/strokes/stroke.h"

namespace ink::rendering::opengl {

// Callback signature for resolving OpenGL ES 3.0 entry points by name
// (matching `eglGetProcAddress` / `wglGetProcAddress` / `glXGetProcAddress`).
using GlGetProcAddressFn = void* absl_nullable (*)(const char* absl_nonnull);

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
    // draw framebuffer at draw time. On desktop OpenGL, temporarily enables and
    // restores `GL_FRAMEBUFFER_SRGB` during `Draw()` when the attachment
    // encoding is `GL_SRGB`.
    kAuto,
    // Assumes an sRGB draw framebuffer (`GL_SRGB8_ALPHA8`). On desktop OpenGL,
    // temporarily enables and restores `GL_FRAMEBUFFER_SRGB` during `Draw()`.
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
    absl_nullable GlGetProcAddressFn get_proc_address = nullptr;
  };

  // Returns the default `Options` used by `Create()` when none are specified.
  static constexpr Options DefaultOptions() { return Options{}; }

  // Creates and initializes an `OpenGlRenderer` in the currently bound OpenGL
  // ES 3.0+ context.
  //
  // `texture_store`: Optional texture store used to resolve brush paint
  //   textures by client texture ID. If null, textured brushes render without
  //   texture layers. Successfully resolved textures (both caller-owned GL
  //   texture IDs and uploaded pixel buffers) are cached on the renderer until
  //   `Destroy()`; `std::nullopt` responses and invalid payloads are not
  //   cached.
  // `options`: Configuration options for anti-aliasing, stencil support,
  //   framebuffer color encoding, and GL symbol loading.
  static absl::StatusOr<OpenGlRenderer> Create(
      absl_nullable std::shared_ptr<const OpenGlTextureStore> texture_store =
          nullptr,
      Options options = DefaultOptions());

  OpenGlRenderer(const OpenGlRenderer&) = delete;
  OpenGlRenderer& operator=(const OpenGlRenderer&) = delete;
  OpenGlRenderer(OpenGlRenderer&&) noexcept = default;
  OpenGlRenderer& operator=(OpenGlRenderer&&) noexcept = default;
  ~OpenGlRenderer() = default;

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
  // Wraps `GlFunctions` so `OpenGlRenderer` and `RendererGlResources` can only
  // enter a `ScopedGlState` scope and cannot call raw GL entry points directly.
  class GlScopeFactory {
   public:
    GlScopeFactory() = default;
    explicit GlScopeFactory(const opengl_internal::GlFunctions& gl) : gl_(gl) {}
    opengl_internal::ScopedGlState Enter() const {
      return opengl_internal::ScopedGlState(gl_);
    }

   private:
    opengl_internal::GlFunctions gl_{};
  };

  // Owns renderer-instance-scoped OpenGL ES 3.0 objects (shader program, UBO,
  // placeholder texture, samplers, dynamic mesh buffers, uploaded textures, and
  // deferred mesh cache). All GL operations accept a caller-owned
  // `ScopedGlState&`.
  class RendererGlResources {
   public:
    static absl::StatusOr<std::unique_ptr<RendererGlResources>> Create(
        opengl_internal::ScopedGlState& gl_state,
        absl_nullable std::shared_ptr<const OpenGlTextureStore> texture_store);

    RendererGlResources(const RendererGlResources&) = delete;
    RendererGlResources& operator=(const RendererGlResources&) = delete;
    ~RendererGlResources();

    void Destroy(opengl_internal::ScopedGlState& gl_state);
    void FlushPendingMeshDeletions(opengl_internal::ScopedGlState& gl_state);

    opengl_internal::GlUint UploadDynamicMesh(
        opengl_internal::ScopedGlState& gl_state,
        absl::Span<const std::byte> vertex_data,
        absl::Span<const std::byte> index_data,
        const StrokeAttributeTypesAndOffsets& offsets,
        opengl_internal::GlSizei vertex_stride);
    opengl_internal::GlUint GetOrCreateCachedMeshVao(
        opengl_internal::ScopedGlState& gl_state, const Mesh& mesh,
        const StrokeAttributeTypesAndOffsets& offsets,
        opengl_internal::GlSizei vertex_stride);
    void BindTexturesAndUploadUniforms(opengl_internal::ScopedGlState& gl_state,
                                       const Uniforms& uniforms,
                                       const BrushPaint& paint,
                                       float brush_size, Point first_input_pos,
                                       Point last_input_pos);

    opengl_internal::GlUint program() const { return program_; }
    bool is_desktop_gl() const { return is_desktop_gl_; }

   private:
    struct CachedTexture {
      opengl_internal::GlUint gl_texture_id = 0;
      bool owned = false;
    };

    RendererGlResources(
        const opengl_internal::ScopedGlState& gl_state,
        absl_nullable std::shared_ptr<const OpenGlTextureStore> texture_store);

    absl::Status Acquire(opengl_internal::ScopedGlState& gl_state);
    opengl_internal::GlUint GetOrLoadTexture(
        opengl_internal::ScopedGlState& gl_state, absl::string_view client_id);

    absl_nullable std::shared_ptr<const OpenGlTextureStore> texture_store_;
    bool is_desktop_gl_ = false;
    opengl_internal::GlUint program_ = 0;
    opengl_internal::GlUint ubo_ = 0;
    opengl_internal::GlUint placeholder_texture_ = 0;
    std::array<
        std::array<opengl_internal::GlUint, opengl_internal::kWrapModeCount>,
        opengl_internal::kWrapModeCount>
        samplers_ = {};
    opengl_internal::GlUint dynamic_vao_ = 0;
    opengl_internal::GlUint dynamic_vbo_ = 0;
    opengl_internal::GlUint dynamic_ebo_ = 0;
    absl::flat_hash_map<std::string, CachedTexture> uploaded_textures_;
    opengl_internal::GlMeshCache mesh_cache_;
    bool destroyed_ = false;
  };

  OpenGlRenderer(GlScopeFactory gl_scope, Options options,
                 std::unique_ptr<RendererGlResources> resources);

  absl::Status Draw(opengl_internal::ScopedGlState& gl_state,
                    const InProgressStroke& in_progress_stroke,
                    const AffineTransform& object_to_canvas,
                    const AffineTransform& canvas_to_ndc,
                    absl::Duration animator_clock_state);
  absl::Status Draw(opengl_internal::ScopedGlState& gl_state,
                    const Stroke& stroke,
                    const AffineTransform& object_to_canvas,
                    const AffineTransform& canvas_to_ndc,
                    absl::Duration animator_clock_state);
  // Returns true if the fragment shader should encode linear sRGB output to
  // gamma-encoded sRGB (for `kLinear`, or `kAuto` on a non-sRGB framebuffer).
  // Returns false when linear-to-sRGB encoding is left to the framebuffer
  // (`kSrgb`, or `kAuto` on a `GL_SRGB` attachment); in those cases on desktop
  // OpenGL, also enables `GL_FRAMEBUFFER_SRGB` via `gl_state` (restored when
  // `gl_state` is destroyed).
  bool ResolveEncodeOutputAsSrgb(
      opengl_internal::ScopedGlState& gl_state) const;
  void SetupCommonPipelineState(opengl_internal::ScopedGlState& gl_state) const;
  void ConfigureStencilForPaint(opengl_internal::ScopedGlState& gl_state,
                                const BrushPaint& paint) const;
  absl::Status DrawMesh(opengl_internal::ScopedGlState& gl_state,
                        const Uniforms& uniforms, const BrushPaint& paint,
                        float brush_size, Point first_input_pos,
                        Point last_input_pos, opengl_internal::GlUint vao,
                        size_t index_stride, uint32_t index_count);

  GlScopeFactory gl_scope_;
  Options options_;
  std::unique_ptr<RendererGlResources> resources_;
};

}  // namespace ink::rendering::opengl

#endif  // INK_RENDERING_OPENGL_OPENGL_RENDERER_H_

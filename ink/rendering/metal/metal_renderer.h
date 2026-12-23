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

#ifndef INK_RENDERING_METAL_METAL_RENDERER_H_
#define INK_RENDERING_METAL_METAL_RENDERER_H_

#include <simd/matrix_types.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include "absl/base/nullability.h"
#include "absl/status/statusor.h"
#include "absl/time/time.h"
#include "ink/brush/brush_paint.h"
#include "ink/geometry/mesh.h"
#include "ink/geometry/point.h"
#include "ink/rendering/common/wgsl_shader_helpers.h"
#include "ink/strokes/in_progress_stroke.h"
#include "ink/strokes/stroke.h"

namespace ink::rendering {

// A utility for rendering Ink strokes using Metal.
class MetalRenderer {
 public:
  // Creates a `MetalRenderer`.
  //
  // `color_pixel_format`: `MTLPixelFormat` cast to uint64_t. Non-sRGB 8-bit
  //   normalized formats (`MTLPixelFormatBGRA8Unorm` and
  //   `MTLPixelFormatRGBA8Unorm`) automatically apply shader-side
  //   linear-to-sRGB encoding; prefer `*_sRGB` formats when possible so
  //   blending between coats and strokes also stays in linear light.
  // `stencil_pixel_format`: `MTLPixelFormat` cast to uint64_t.
  // `sample_count`: The number of samples used for multisampling, or
  //   `std::nullopt` to enable shader-based anti-aliasing instead. Set to `1`
  //   to disable both MSAA and shader-based anti-aliasing.
  // `texture_bitmap_store`: Optional opaque pointer to
  //   `id<INKTextureImageSource>`. Successfully uploaded `MTLTexture` entries
  //   are cached on the renderer for its lifetime; `nil` returns and failed
  //   uploads are not cached.
  static absl::StatusOr<MetalRenderer> Create(
      void* absl_nonnull device, uint64_t color_pixel_format,
      uint64_t stencil_pixel_format,
      std::optional<int> sample_count = std::nullopt,
      void* absl_nullable texture_bitmap_store = nullptr);

  MetalRenderer(const MetalRenderer&) = delete;
  MetalRenderer& operator=(const MetalRenderer&) = delete;
  MetalRenderer(MetalRenderer&&) noexcept = default;
  MetalRenderer& operator=(MetalRenderer&&) noexcept = default;
  ~MetalRenderer() = default;

  // Draws the given `in_progress_stroke` to the given `render_encoder`.
  //
  // The stroke is drawn using the given projection matrix and color, and is
  // rendered into the target specified by the render encoder.
  //
  // `in_progress_stroke`: The stroke to be drawn.
  // `object_to_canvas_transform`: The object-to-canvas transform to be applied
  //   in the vertex shader. Must transform from stroke coordinates to view
  //   coordinates.
  // `projection_transform`: The projection matrix to be applied in the vertex
  //   shader. Must transform from view coordinates to Y-up normalized device
  //   coordinates (the lower-left corner is (-1, -1) and the upper-right corner
  //   is (1, 1)).
  // `render_encoder`: Opaque pointer to `id<MTLRenderCommandEncoder>`.
  // `animator_clock_state`: The current state of the paint animation clock,
  //   used to calculate the animation phase for animated brush paints.
  void Draw(const InProgressStroke& in_progress_stroke,
            simd_float4x4 object_to_canvas_transform,
            simd_float4x4 projection_transform,
            void* absl_nonnull render_encoder,
            absl::Duration animator_clock_state = absl::ZeroDuration());

  // Draws the given `stroke` to the given `render_encoder`.
  //
  // The stroke is drawn using the given projection matrix and color, and is
  // rendered into the target specified by the render encoder.
  //
  // `stroke`: The stroke to be drawn.
  // `object_to_canvas_transform`: The object-to-canvas transform to be applied
  //   in the vertex shader. Must transform from stroke coordinates to view
  //   coordinates.
  // `projection_transform`: The projection matrix to be applied in the vertex
  //   shader. Must transform from view coordinates to Y-up normalized device
  //   coordinates (the lower-left corner is (-1, -1) and the upper-right
  //   corner is (1, 1)).
  // `render_encoder`: Opaque pointer to `id<MTLRenderCommandEncoder>`.
  // `animator_clock_state`: The current state of the paint animation clock,
  //   used to calculate the animation phase for animated brush paints.
  void Draw(const Stroke& stroke, simd_float4x4 object_to_canvas_transform,
            simd_float4x4 projection_transform,
            void* absl_nonnull render_encoder,
            absl::Duration animator_clock_state = absl::ZeroDuration());

 private:
  // Constructs a `MetalRenderer` with initialized Metal pipeline objects.
  MetalRenderer(std::unique_ptr<void, std::function<void(void* absl_nonnull)>>
                    objc_renderer_state,
                bool request_shader_based_anti_aliasing,
                bool encode_output_as_srgb);

  // Configures the encoder's depth-stencil state for a coat draw, clearing the
  // stencil buffer first when `use_discard_stencil` is true.
  //
  // `render_encoder`: Opaque pointer to `id<MTLRenderCommandEncoder>`.
  void PrepareCoatStencilState(bool use_discard_stencil,
                               void* absl_nonnull render_encoder);

  // Clears the stencil buffer using `clear_stencil_mesh_`.
  //
  // `render_encoder`: Opaque pointer to `id<MTLRenderCommandEncoder>`.
  void ClearStencilBuffer(void* absl_nonnull render_encoder);

  // Creates the `ShaderTextureLayer`s for the given `BrushPaint` and sets the
  // fragment textures and samplers on the given render encoder.
  //
  // `render_encoder`: Opaque pointer to `id<MTLRenderCommandEncoder>`.
  // `layers`: Pointer to `Uniforms.layers`.
  // `layer_count`: Pointer to `Uniforms.texture_layer_count`.
  void FillTextureLayers(const BrushPaint& paint, float brush_size,
                         Point first_input_pos, Point last_input_pos,
                         void* absl_nonnull render_encoder,
                         ShaderTextureLayer* absl_nonnull layers,
                         uint32_t* absl_nonnull layer_count);

  // Opaque pointer to `INKMetalRendererState` which handles cleanup of ObjC
  // state when the renderer is destroyed.
  std::unique_ptr<void, std::function<void(void* absl_nonnull)>>
      objc_renderer_state_;

  // Whether the client has requested shader-based anti-aliasing.
  //
  // If false, MSAA is enabled and anti-aliasing is performed by the GPU. If
  // true, anti-aliasing is performed in the shader. If a coat has been stripped
  // of the vertex attributes required for shader-based anti-aliasing, it falls
  // back to rendering without shader-based anti-aliasing.
  bool request_shader_based_anti_aliasing_ = false;

  // Whether the fragment shader applies linear-to-sRGB encoding before output
  // because the target `color_pixel_format` is a non-sRGB 8-bit UNORM format.
  bool encode_output_as_srgb_ = false;

  // A single invisible packed clip-space triangle used to clear the stencil
  // buffer using the main stroke render pipeline without switching pipeline
  // state. Its GPU buffers are uploaded once on first clear and cached on the
  // `Mesh` for the lifetime of the renderer.
  Mesh clear_stencil_mesh_;
};

}  // namespace ink::rendering

#endif  // INK_RENDERING_METAL_METAL_RENDERER_H_

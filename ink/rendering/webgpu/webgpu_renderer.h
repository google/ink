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

#ifndef INK_RENDERING_WEBGPU_WEBGPU_RENDERER_H_
#define INK_RENDERING_WEBGPU_WEBGPU_RENDERER_H_

#include <webgpu/webgpu_cpp.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "absl/base/nullability.h"
#include "absl/container/flat_hash_map.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "absl/time/time.h"
#include "absl/types/span.h"
#include "ink/brush/brush_paint.h"
#include "ink/color/color.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/point.h"
#include "ink/rendering/common/wgsl_shader_helpers.h"
#include "ink/strokes/in_progress_stroke.h"
#include "ink/strokes/stroke.h"

namespace ink::rendering::webgpu {

// Stores pre-created `wgpu::Texture` objects mapped by their client texture ID
// for use by `WebGpuRenderer`.
class WebGpuTextureStore {
 public:
  // Alpha representation of caller-supplied sRGB RGBA8 pixel bytes.
  enum class AlphaType {
    // Straight-alpha sRGB bytes, premultiplied in linear sRGB before sRGB
    // encoding so hardware sRGB sampling decodes directly to premultiplied
    // linear sRGB (matching `OpenGlTextureStore` and `MetalRenderer`).
    kStraight,
    // Already premultiplied in linear sRGB and sRGB-encoded; uploaded directly
    // without re-premultiplying.
    kPremultiplied,
  };

  WebGpuTextureStore() = default;

  // Registers a pre-created WebGPU texture for `id`.
  void SetTexture(absl::string_view id, wgpu::Texture texture);

  // Uploads tightly packed top-down sRGB RGBA8 pixels (`width * height * 4`
  // bytes, row 0 at `v = 0`) into a new `wgpu::TextureFormat::RGBA8UnormSrgb`
  // texture on `device` and registers it under `id`.
  absl::Status SetSrgbRgba8Texture(absl::string_view id,
                                   const wgpu::Device& device, uint32_t width,
                                   uint32_t height,
                                   absl::Span<const uint8_t> rgba8_pixels,
                                   AlphaType alpha_type = AlphaType::kStraight);

  // Retrieves the pre-created texture for `id`, or a null `wgpu::Texture` if
  // not found. `WebGpuRenderer` queries this map and creates a
  // `wgpu::TextureView` on each draw call without maintaining a separate
  // texture cache.
  wgpu::Texture GetTexture(absl::string_view id) const;

 private:
  absl::flat_hash_map<std::string, wgpu::Texture> textures_;
};

// Dawn C++ renderer for Ink strokes using `StrokeShader.wgsl`.
class WebGpuRenderer {
 public:
  // Creates and initializes a `WebGpuRenderer` on `device`.
  //
  // `texture_store`: Optional store of pre-created `wgpu::Texture` objects
  //   used to resolve brush paint textures by client texture ID. If null,
  //   textured brushes render without texture layers. `WebGpuRenderer` queries
  //   `texture_store->GetTexture(...)` on each draw call without maintaining a
  //   separate texture cache.
  // `color_format`: Format of the target color attachment view. Defaults to
  //   `RGBA8UnormSrgb` so the GPU performs linear-to-sRGB encoding and blends
  //   between coats and strokes in linear sRGB. Non-sRGB 8-bit normalized
  //   formats (`RGBA8Unorm` and `BGRA8Unorm`) automatically apply shader-side
  //   linear-to-sRGB encoding.
  // `sample_count`: The number of samples used for multisampling, or
  //   `std::nullopt` to enable shader-based anti-aliasing instead. Set to `1`
  //   to disable both MSAA and shader-based anti-aliasing.
  static absl::StatusOr<WebGpuRenderer> Create(
      wgpu::Device device,
      absl_nullable std::shared_ptr<const WebGpuTextureStore> texture_store =
          nullptr,
      wgpu::TextureFormat color_format = wgpu::TextureFormat::RGBA8UnormSrgb,
      wgpu::TextureFormat depth_stencil_format = wgpu::TextureFormat::Stencil8,
      std::optional<int> sample_count = std::nullopt);

  // Encodes draw commands for an `InProgressStroke` into `render_pass`.
  //
  // `object_to_canvas`: An affine transform from stroke coordinates to
  //   render-target hardware pixel coordinates (e.g., incorporating device
  //   pixel ratio / display scale rather than virtual CSS pixels or UI points)
  //   so shader-based anti-aliasing computes pixel coverage accurately.
  // `canvas_to_ndc`: An affine transform mapping render-target hardware pixel
  //   coordinates to normalized device coordinates (`[-1, 1]`).
  // `animator_clock_state`: The current state of the paint animation clock,
  //   used to calculate the animation phase for animated brush paints.
  absl::Status Draw(const InProgressStroke& in_progress_stroke,
                    const AffineTransform& object_to_canvas,
                    const AffineTransform& canvas_to_ndc,
                    wgpu::RenderPassEncoder& render_pass,
                    absl::Duration animator_clock_state = absl::ZeroDuration());

  // Encodes draw commands for a finished `Stroke` into `render_pass`.
  //
  // `object_to_canvas`: An affine transform from stroke coordinates to
  //   render-target hardware pixel coordinates (e.g., incorporating device
  //   pixel ratio / display scale rather than virtual CSS pixels or UI points)
  //   so shader-based anti-aliasing computes pixel coverage accurately.
  // `canvas_to_ndc`: An affine transform mapping render-target hardware pixel
  //   coordinates to normalized device coordinates (`[-1, 1]`).
  // `animator_clock_state`: The current state of the paint animation clock,
  //   used to calculate the animation phase for animated brush paints.
  absl::Status Draw(const Stroke& stroke,
                    const AffineTransform& object_to_canvas,
                    const AffineTransform& canvas_to_ndc,
                    wgpu::RenderPassEncoder& render_pass,
                    absl::Duration animator_clock_state = absl::ZeroDuration());

  // Convenience render-pass lifecycle methods for rendering one or more strokes
  // into `target_texture` with an automatically managed stencil attachment.
  // `object_to_canvas`, `canvas_to_ndc`, and `animator_clock_state` have the
  // same meaning as in `Draw`.
  absl::Status BeginRenderPass(wgpu::Texture target_texture,
                               const Color& clear_color = Color::White());
  absl::Status DrawInActivePass(
      const InProgressStroke& in_progress_stroke,
      const AffineTransform& object_to_canvas,
      const AffineTransform& canvas_to_ndc,
      absl::Duration animator_clock_state = absl::ZeroDuration());
  absl::Status DrawInActivePass(
      const Stroke& stroke, const AffineTransform& object_to_canvas,
      const AffineTransform& canvas_to_ndc,
      absl::Duration animator_clock_state = absl::ZeroDuration());
  absl::Status EndRenderPass();

  const wgpu::Device& GetDevice() const { return device_; }
  wgpu::TextureFormat GetColorFormat() const { return color_format_; }
  std::optional<int> GetSampleCount() const { return sample_count_; }

 private:
  WebGpuRenderer(
      wgpu::Device device,
      absl_nullable std::shared_ptr<const WebGpuTextureStore> texture_store,
      wgpu::TextureFormat color_format,
      wgpu::TextureFormat depth_stencil_format, std::optional<int> sample_count,
      wgpu::BindGroupLayout bind_group_layout,
      wgpu::RenderPipeline pipeline_normal,
      wgpu::RenderPipeline pipeline_discard,
      wgpu::RenderPipeline pipeline_clear_stencil,
      wgpu::Texture placeholder_texture,
      wgpu::TextureView placeholder_texture_view,
      wgpu::Sampler default_sampler);

  void ClearStencilBuffer(wgpu::RenderPassEncoder& render_pass) const;
  wgpu::Sampler GetOrCreateSampler(wgpu::AddressMode address_mode_u,
                                   wgpu::AddressMode address_mode_v);
  absl::Status EncodeMeshDraw(const Uniforms& uniforms, const BrushPaint& paint,
                              float brush_size, Point first_input_pos,
                              Point last_input_pos,
                              const wgpu::Buffer& vertex_buffer,
                              const wgpu::Buffer& index_buffer,
                              size_t index_stride, uint32_t index_count,
                              wgpu::RenderPassEncoder& render_pass);
  absl::Status EnsureActiveRenderPass(absl::string_view caller) const;

  wgpu::Device device_;
  absl_nullable std::shared_ptr<const WebGpuTextureStore> texture_store_;
  wgpu::TextureFormat color_format_;
  wgpu::TextureFormat depth_stencil_format_;
  std::optional<int> sample_count_;
  wgpu::BindGroupLayout bind_group_layout_;
  wgpu::RenderPipeline pipeline_normal_;
  wgpu::RenderPipeline pipeline_discard_;
  wgpu::RenderPipeline pipeline_clear_stencil_;
  wgpu::Texture placeholder_texture_;
  std::array<wgpu::TextureView, kMaxTextureLayers> placeholder_texture_views_;
  std::array<wgpu::Sampler, kMaxTextureLayers> default_samplers_;
  absl::flat_hash_map<std::pair<wgpu::AddressMode, wgpu::AddressMode>,
                      wgpu::Sampler>
      samplers_;

  // State for active render pass started via `BeginRenderPass`.
  wgpu::CommandEncoder active_command_encoder_;
  wgpu::Texture active_msaa_color_texture_;
  wgpu::TextureView active_msaa_color_view_;
  wgpu::Texture active_depth_stencil_texture_;
  wgpu::TextureView active_depth_stencil_view_;
  wgpu::RenderPassEncoder active_render_pass_;
};

}  // namespace ink::rendering::webgpu

#endif  // INK_RENDERING_WEBGPU_WEBGPU_RENDERER_H_

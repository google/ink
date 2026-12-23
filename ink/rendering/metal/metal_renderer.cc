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

#include "ink/rendering/metal/metal_renderer.h"

#include <simd/matrix.h>
#include <simd/types.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "absl/base/nullability.h"
#include "absl/container/inlined_vector.h"
#include "absl/log/absl_check.h"
#include "absl/log/absl_log.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/time/time.h"
#include "absl/types/span.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_coat.h"
#include "ink/brush/brush_paint.h"
#include "ink/geometry/mesh.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/mutable_mesh.h"
#include "ink/geometry/partitioned_mesh.h"
#include "ink/geometry/point.h"
#include "ink/rendering/common/stroke_attribute_helpers.h"
#include "ink/rendering/common/wgsl_shader_helpers.h"
#include "ink/rendering/metal/metal_renderer_objc_helper.h"
#include "ink/strokes/in_progress_stroke.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/internal/stroke_vertex.h"
#include "ink/strokes/stroke.h"
#include "ink/strokes/stroke_paint_animation_clock.h"

namespace ink::rendering {
namespace {

using ::ink::strokes_internal::StrokeVertex;

constexpr std::array<float, 16> kIdentityMat4 = {
    1.0f, 0.0f, 0.0f, 0.0f,  // Column 0
    0.0f, 1.0f, 0.0f, 0.0f,  // Column 1
    0.0f, 0.0f, 1.0f, 0.0f,  // Column 2
    0.0f, 0.0f, 0.0f, 1.0f,  // Column 3
};

std::array<float, 16> SimdMat4ToArray(const simd_float4x4& m) {
  return {
      m.columns[0][0], m.columns[0][1], m.columns[0][2], m.columns[0][3],
      m.columns[1][0], m.columns[1][1], m.columns[1][2], m.columns[1][3],
      m.columns[2][0], m.columns[2][1], m.columns[2][2], m.columns[2][3],
      m.columns[3][0], m.columns[3][1], m.columns[3][2], m.columns[3][3],
  };
}

std::array<float, 4> MatrixUpperLeft2x2ToArray(const simd_float4x4& m) {
  return {m.columns[0][0], m.columns[0][1], m.columns[1][0], m.columns[1][1]};
}

struct MeshBuffers {
  // Opaque pointer to `INKMeshBuffers`, configured to handle cleanup.
  std::shared_ptr<void> objc_ptr;
};

Mesh MakeClearStencilMesh() {
  // Single clip-space triangle slightly oversized past [-1, 1] on every edge
  // so 12-bit packed vertex quantization still covers the entire viewport.
  MutableMesh mutable_mesh(strokes_internal::StrokeVertex::FullMeshFormat());
  strokes_internal::StrokeVertex::AppendToMesh(
      mutable_mesh, {.position = Point{-1.1f, -1.1f}});
  strokes_internal::StrokeVertex::AppendToMesh(
      mutable_mesh, {.position = Point{3.2f, -1.1f}});
  strokes_internal::StrokeVertex::AppendToMesh(
      mutable_mesh, {.position = Point{-1.1f, 3.2f}});
  mutable_mesh.AppendTriangleIndices({0, 1, 2});
  strokes_internal::StrokeVertex::CustomPackingArray packing_array =
      strokes_internal::StrokeVertex::MakeCustomPackingArray(
          mutable_mesh.Format());
  absl::StatusOr<absl::InlinedVector<Mesh, 1>> meshes =
      mutable_mesh.AsMeshes(packing_array.Values());
  ABSL_CHECK_OK(meshes);
  ABSL_CHECK_EQ(meshes->size(), 1u);
  return std::move((*meshes)[0]);
}

}  // namespace

absl::StatusOr<MetalRenderer> MetalRenderer::Create(
    void* absl_nonnull device, uint64_t color_pixel_format,
    uint64_t stencil_pixel_format, std::optional<int> sample_count,
    void* absl_nullable texture_bitmap_store) {
  ABSL_ASSIGN_OR_RETURN(auto objc_renderer_state,
                        metal_objc::CreateINKMetalRendererState(
                            device, color_pixel_format, stencil_pixel_format,
                            sample_count, texture_bitmap_store));
  return MetalRenderer(
      std::move(objc_renderer_state),
      /*request_shader_based_anti_aliasing=*/!sample_count.has_value(),
      /*encode_output_as_srgb=*/
      metal_objc::NeedsSrgbOutputEncoding(color_pixel_format));
}

MetalRenderer::MetalRenderer(
    std::unique_ptr<void, std::function<void(void* absl_nonnull)>>
        objc_renderer_state,
    bool request_shader_based_anti_aliasing, bool encode_output_as_srgb)
    : objc_renderer_state_(std::move(objc_renderer_state)),
      request_shader_based_anti_aliasing_(request_shader_based_anti_aliasing),
      encode_output_as_srgb_(encode_output_as_srgb),
      clear_stencil_mesh_(MakeClearStencilMesh()) {}

void MetalRenderer::Draw(const InProgressStroke& in_progress_stroke,
                         simd_float4x4 object_to_canvas_transform,
                         simd_float4x4 projection_transform,
                         void* absl_nonnull render_encoder,
                         absl::Duration animator_clock_state) {
  const Brush* brush = in_progress_stroke.GetBrush();
  if (!brush || in_progress_stroke.InputCount() <= 0) return;

  const StrokeInputBatch& inputs = in_progress_stroke.GetInputs();
  Point first_input_pos = inputs.Get(0).position;
  Point last_input_pos =
      inputs.Get(in_progress_stroke.InputCount() - 1).position;
  std::array<float, 16> object_to_ndc_mat = SimdMat4ToArray(
      simd_mul(projection_transform, object_to_canvas_transform));
  std::array<float, 4> object_to_canvas_linear =
      MatrixUpperLeft2x2ToArray(object_to_canvas_transform);
  bool supports_discard =
      metal_objc::SupportsSelfOverlapDiscard(objc_renderer_state_.get());

  metal_objc::SetRenderPipelineState(render_encoder,
                                     objc_renderer_state_.get());

  uint32_t coat_count = in_progress_stroke.BrushCoatCount();
  absl::Span<const BrushCoat> coats = brush->GetCoats();

  for (uint32_t coat_index = 0; coat_index < coat_count; ++coat_index) {
    if (coat_index >= coats.size()) break;
    const MutableMesh& mesh = in_progress_stroke.GetMesh(coat_index);
    uint32_t triangle_count = mesh.TriangleCount();
    if (triangle_count == 0) continue;

    StrokeAttributeTypesAndOffsets offsets =
        GetInProgressStrokeAttributeTypesAndOffsets(
            in_progress_stroke.GetMeshFormat(coat_index),
            StrokeVertex::kFullFormatAttributeIndices);
    std::optional<CoatDrawPlan> plan = CoatDrawPlan::Create(
        coats[coat_index], offsets,
        {.supports_self_overlap_discard = supports_discard,
         .request_shader_aa = request_shader_based_anti_aliasing_});
    if (!plan.has_value()) continue;

    float paint_animation_progress =
        CalculateCurrentAnimationPhaseForBrushPaint(
            animator_clock_state, brush->GetFamily(), plan->Paint(),
            inputs.GetBasePaintAnimationPhase());
    std::optional<Uniforms> uniforms = MakeCoatUniforms({
        .brush = *brush,
        .paint = plan->Paint(),
        .attribute_offsets = offsets,
        .vertex_stride = -static_cast<int32_t>(mesh.VertexStride()),
        .object_to_ndc_transform = object_to_ndc_mat,
        .object_to_canvas_linear = object_to_canvas_linear,
        .paint_animation_progress = paint_animation_progress,
        .encode_output_as_srgb = encode_output_as_srgb_,
    });
    if (!uniforms.has_value()) continue;

    PrepareCoatStencilState(plan->UseDiscardStencil(), render_encoder);
    FillTextureLayers(plan->Paint(), brush->GetSize(), first_input_pos,
                      last_input_pos, render_encoder, uniforms->layers.data(),
                      &uniforms->texture_layer_count);

    // For InProgressStrokes, the buffers are created per draw because the
    // underlying data is mutable, and reused across both passes when drawing a
    // self-overlap discard coat with shader-based AA.
    absl::Span<const std::byte> vertex_data = mesh.RawVertexData();
    absl::Span<const std::byte> index_data = mesh.RawIndexData();
    std::shared_ptr<void> mesh_buffers = metal_objc::CreateINKMeshBuffers(
        objc_renderer_state_.get(), vertex_data.data(), vertex_data.size(),
        index_data.data(), index_data.size());
    for (ShaderAntiAliasing pass_shader_aa : plan->ShaderAaPasses()) {
      SetShaderAntiAliasingOffsets(offsets, pass_shader_aa, *uniforms);
      metal_objc::DrawIndexedTriangles(render_encoder, &*uniforms,
                                       sizeof(Uniforms), triangle_count,
                                       mesh.IndexStride(), mesh_buffers.get());
    }
  }
}

void MetalRenderer::Draw(const Stroke& stroke,
                         simd_float4x4 object_to_canvas_transform,
                         simd_float4x4 projection_transform,
                         void* absl_nonnull render_encoder,
                         absl::Duration animator_clock_state) {
  const StrokeInputBatch& inputs = stroke.GetInputs();
  if (inputs.Size() <= 0) return;

  Point first_input_pos = inputs.Get(0).position;
  Point last_input_pos = inputs.Get(inputs.Size() - 1).position;
  std::array<float, 16> object_to_ndc_mat = SimdMat4ToArray(
      simd_mul(projection_transform, object_to_canvas_transform));
  std::array<float, 4> object_to_canvas_linear =
      MatrixUpperLeft2x2ToArray(object_to_canvas_transform);
  bool supports_discard =
      metal_objc::SupportsSelfOverlapDiscard(objc_renderer_state_.get());

  metal_objc::SetRenderPipelineState(render_encoder,
                                     objc_renderer_state_.get());

  const PartitionedMesh& shape = stroke.GetShape();
  uint32_t group_count = shape.RenderGroupCount();
  const Brush& brush = stroke.GetBrush();
  absl::Span<const BrushCoat> coats = brush.GetCoats();

  for (uint32_t coat_index = 0; coat_index < group_count; ++coat_index) {
    if (coat_index >= coats.size()) break;
    absl::Span<const Mesh> meshes = shape.RenderGroupMeshes(coat_index);
    if (meshes.empty()) continue;

    const MeshFormat& format = shape.RenderGroupFormat(coat_index);
    StrokeVertex::FormatAttributeIndices attribute_indices =
        StrokeVertex::FindAttributeIndices(format);
    absl::StatusOr<StrokeAttributeTypesAndOffsets> offsets =
        GetValidatedStrokeAttributeTypesAndOffsets(format, attribute_indices);
    if (!offsets.ok()) continue;

    std::optional<CoatDrawPlan> plan = CoatDrawPlan::Create(
        coats[coat_index], *offsets,
        {.supports_self_overlap_discard = supports_discard,
         .request_shader_aa = request_shader_based_anti_aliasing_});
    if (!plan.has_value()) continue;

    float paint_animation_progress =
        CalculateCurrentAnimationPhaseForBrushPaint(
            animator_clock_state, brush.GetFamily(), plan->Paint(),
            inputs.GetBasePaintAnimationPhase());
    std::optional<Uniforms> uniforms = MakeCoatUniforms({
        .brush = brush,
        .paint = plan->Paint(),
        .attribute_offsets = *offsets,
        .vertex_stride = static_cast<int32_t>(format.PackedVertexStride()),
        .object_to_ndc_transform = object_to_ndc_mat,
        .object_to_canvas_linear = object_to_canvas_linear,
        .paint_animation_progress = paint_animation_progress,
        .encode_output_as_srgb = encode_output_as_srgb_,
    });
    if (!uniforms.has_value()) continue;

    PrepareCoatStencilState(plan->UseDiscardStencil(), render_encoder);
    FillTextureLayers(plan->Paint(), brush.GetSize(), first_input_pos,
                      last_input_pos, render_encoder, uniforms->layers.data(),
                      &uniforms->texture_layer_count);

    for (ShaderAntiAliasing pass_shader_aa : plan->ShaderAaPasses()) {
      SetShaderAntiAliasingOffsets(*offsets, pass_shader_aa, *uniforms);
      for (const Mesh& mesh : meshes) {
        uint32_t triangle_count = mesh.TriangleCount();
        if (triangle_count == 0) continue;

        SetPackedMeshUnpackingTransforms(mesh, attribute_indices,
                                         pass_shader_aa, *uniforms);
        if (!mesh.HasCachedRenderingData<MeshBuffers>()) {
          absl::Span<const std::byte> vertex_data = mesh.RawVertexData();
          absl::Span<const std::byte> index_data = mesh.RawIndexData();
          mesh.SetCachedRenderingData(MeshBuffers{
              .objc_ptr = metal_objc::CreateINKMeshBuffers(
                  objc_renderer_state_.get(), vertex_data.data(),
                  vertex_data.size(), index_data.data(), index_data.size())});
        }
        metal_objc::DrawIndexedTriangles(
            render_encoder, &*uniforms, sizeof(Uniforms), triangle_count,
            mesh.IndexStride(),
            mesh.GetCachedRenderingData<MeshBuffers>().objc_ptr.get());
      }
    }
  }
}

void MetalRenderer::PrepareCoatStencilState(bool use_discard_stencil,
                                            void* absl_nonnull render_encoder) {
  if (use_discard_stencil) {
    ClearStencilBuffer(render_encoder);
    metal_objc::SetDiscardSelfOverlapStencilState(render_encoder,
                                                  objc_renderer_state_.get());
  } else {
    // No need to clear the stencil buffer, as the no-op stencil state will not
    // use it. It will be cleared the next time it is needed.
    metal_objc::SetNoOpStencilState(render_encoder, objc_renderer_state_.get());
  }
}

void MetalRenderer::ClearStencilBuffer(void* absl_nonnull render_encoder) {
  metal_objc::SetClearStencilBufferStencilState(render_encoder,
                                                objc_renderer_state_.get());
  const MeshFormat& format = clear_stencil_mesh_.Format();
  StrokeVertex::FormatAttributeIndices attribute_indices =
      StrokeVertex::FindAttributeIndices(format);
  absl::StatusOr<StrokeAttributeTypesAndOffsets> offsets =
      GetValidatedStrokeAttributeTypesAndOffsets(format, attribute_indices);
  ABSL_CHECK_OK(offsets);
  ABSL_CHECK_GE(offsets->position_and_opacity_shift.offset, 0);
  Uniforms uniforms{
      .object_to_ndc_transform = kIdentityMat4,
      .object_to_canvas_linear = {1.0f, 0.0f, 0.0f, 1.0f},
      .color_oklab = {0.0f, 0.0f, 0.0f, 0.0f},
      .position_unpacking_transform = GetMeshUnpackingTransform(
          clear_stencil_mesh_, attribute_indices.position),
      .vertex_stride = static_cast<int32_t>(format.PackedVertexStride()),
      .position_and_opacity_shift_offset =
          static_cast<uint32_t>(offsets->position_and_opacity_shift.offset),
  };
  if (!clear_stencil_mesh_.HasCachedRenderingData<MeshBuffers>()) {
    absl::Span<const std::byte> vertex_data =
        clear_stencil_mesh_.RawVertexData();
    absl::Span<const std::byte> index_data = clear_stencil_mesh_.RawIndexData();
    clear_stencil_mesh_.SetCachedRenderingData(MeshBuffers{
        .objc_ptr = metal_objc::CreateINKMeshBuffers(
            objc_renderer_state_.get(), vertex_data.data(), vertex_data.size(),
            index_data.data(), index_data.size())});
  }
  metal_objc::DrawIndexedTriangles(
      render_encoder, &uniforms, sizeof(Uniforms),
      clear_stencil_mesh_.TriangleCount(), clear_stencil_mesh_.IndexStride(),
      clear_stencil_mesh_.GetCachedRenderingData<MeshBuffers>().objc_ptr.get());
}

void MetalRenderer::FillTextureLayers(const BrushPaint& paint, float brush_size,
                                      Point first_input_pos,
                                      Point last_input_pos,
                                      void* absl_nonnull render_encoder,
                                      ShaderTextureLayer* absl_nonnull layers,
                                      uint32_t* absl_nonnull layer_count) {
  *layer_count = 0;
  if (!metal_objc::SupportsTextureLookup(objc_renderer_state_.get())) {
    return;
  }

  for (const BrushPaint::TextureLayer& layer : paint.texture_layers) {
    if (*layer_count >= kMaxTextureLayers) {
      ABSL_LOG(WARNING) << "Exceeded maximum number of texture layers.";
      break;
    }

    TextureLayerParams params = TextureToLayoutParams(
        layer, brush_size, first_input_pos, last_input_pos);
    if (params.client_id.empty()) continue;

    std::string client_texture_id(params.client_id);
    void* texture = metal_objc::GetOrLoadMTLTexture(objc_renderer_state_.get(),
                                                    client_texture_id.c_str());
    if (!texture) {
      ABSL_LOG(WARNING) << "Failed to create MTLTexture for "
                        << client_texture_id;
      continue;
    }

    void* sampler = metal_objc::GetOrCreateMTLSamplerState(
        objc_renderer_state_.get(), params.wrap_x, params.wrap_y);
    if (!sampler) {
      ABSL_LOG(WARNING)
          << "Failed to create MTLSamplerState for texture wrap settings.";
      continue;
    }

    layers[*layer_count] = params.shader_params;

    // Tint's MSL generator ignores the binding index for texture layers,
    // and numbers each texture and each sampler sequentially starting from
    // 0. Note that the index here matches the index in the returned array,
    // not the index in `paint.texture_layers`, just in case any requested
    // layers failed to be initialized.
    metal_objc::SetFragmentTextureAndSampler(render_encoder, texture, sampler,
                                             *layer_count);
    (*layer_count)++;
  }
}

}  // namespace ink::rendering

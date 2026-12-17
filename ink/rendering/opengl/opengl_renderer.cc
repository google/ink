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

#include "ink/rendering/opengl/opengl_renderer.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/base/nullability.h"
#include "absl/container/flat_hash_map.h"
#include "absl/log/absl_log.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/time/time.h"
#include "absl/types/span.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_coat.h"
#include "ink/brush/brush_paint.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/mesh.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/mutable_mesh.h"
#include "ink/geometry/partitioned_mesh.h"
#include "ink/geometry/point.h"
#include "ink/rendering/common/srgb_texture_helpers.h"
#include "ink/rendering/common/stroke_attribute_helpers.h"
#include "ink/rendering/common/wgsl_shader_helpers.h"
#include "ink/rendering/opengl/gl_functions.h"
#include "ink/rendering/opengl/gl_pipeline_resources.h"
#include "ink/rendering/opengl/opengl_texture_store.h"
#include "ink/rendering/opengl/scoped_gl_state.h"
#include "ink/rendering/opengl/shader_uniforms.h"
#include "ink/strokes/in_progress_stroke.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/internal/stroke_vertex.h"
#include "ink/strokes/stroke.h"
#include "ink/strokes/stroke_paint_animation_clock.h"

namespace ink::rendering::opengl {
namespace {

using ::ink::rendering::AffineTransformLinearToVec4;
using ::ink::rendering::AffineTransformToMat4;
using ::ink::rendering::CoatDrawPlan;
using ::ink::rendering::kMaxTextureLayers;
using ::ink::rendering::MakeCoatUniforms;
using ::ink::rendering::SetPackedMeshUnpackingTransforms;
using ::ink::rendering::SetShaderAntiAliasingOffsets;
using ::ink::rendering::ShaderAntiAliasing;
using ::ink::rendering::StrokeAttributeTypesAndOffsets;
using ::ink::rendering::TextureLayerParams;
using ::ink::rendering::TextureToLayoutParams;
using ::ink::rendering::Uniforms;
using ::ink::rendering::opengl_internal::ConfigureMeshVaoAttributes;
using ::ink::rendering::opengl_internal::CreateStrokeShaderProgram;
using ::ink::rendering::opengl_internal::GlEnum;
using ::ink::rendering::opengl_internal::GlFunctions;
using ::ink::rendering::opengl_internal::GlSizei;
using ::ink::rendering::opengl_internal::GlUint;
using ::ink::rendering::opengl_internal::kWrapModeCount;
using ::ink::rendering::opengl_internal::ScopedGlState;
using ::ink::rendering::opengl_internal::WrapModeIndex;
using ::ink::rendering::opengl_internal::WrapModeToGl;
using ::ink::strokes_internal::StrokeVertex;

static_assert(kMaxTextureLayers == ScopedGlState::kSavedTextureUnitCount);

}  // namespace

OpenGlRenderer::RendererGlResources::RendererGlResources(
    const ScopedGlState& gl_state,
    absl_nullable std::shared_ptr<const OpenGlTextureStore> texture_store)
    : texture_store_(std::move(texture_store)),
      is_desktop_gl_(gl_state.IsDesktopGl()) {}

absl::StatusOr<std::unique_ptr<OpenGlRenderer::RendererGlResources>>
OpenGlRenderer::RendererGlResources::Create(
    ScopedGlState& gl_state,
    absl_nullable std::shared_ptr<const OpenGlTextureStore> texture_store) {
  auto resources = std::unique_ptr<RendererGlResources>(
      new RendererGlResources(gl_state, std::move(texture_store)));
  if (absl::Status status = resources->Acquire(gl_state); !status.ok()) {
    resources->Destroy(gl_state);
    return status;
  }
  return resources;
}

absl::Status OpenGlRenderer::RendererGlResources::Acquire(
    ScopedGlState& gl_state) {
  ABSL_ASSIGN_OR_RETURN(program_, CreateStrokeShaderProgram(gl_state));

  ubo_ = gl_state.GenBuffer();
  if (ubo_ == 0) {
    return absl::InternalError("glGenBuffers returned 0 for UBO.");
  }
  gl_state.AllocateUniformBuffer(ubo_, sizeof(Uniforms),
                                 opengl_internal::kGlDynamicDraw);

  placeholder_texture_ = gl_state.GenTexture();
  if (placeholder_texture_ == 0) {
    return absl::InternalError(
        "glGenTextures returned 0 for placeholder texture.");
  }
  const std::array<uint8_t, 4> white_pixel = {255, 255, 255, 255};
  gl_state.UploadLinearSrgbRgba8Texture(0, placeholder_texture_, 1, 1,
                                        white_pixel.data());

  constexpr std::array<BrushPaint::TextureWrap, kWrapModeCount> kWraps = {
      BrushPaint::TextureWrap::kRepeat,
      BrushPaint::TextureWrap::kMirror,
      BrushPaint::TextureWrap::kClamp,
  };
  for (size_t x = 0; x < kWrapModeCount; ++x) {
    for (size_t y = 0; y < kWrapModeCount; ++y) {
      GlUint sampler = gl_state.CreateLinearSampler(WrapModeToGl(kWraps[x]),
                                                    WrapModeToGl(kWraps[y]));
      if (sampler == 0) {
        return absl::InternalError("glGenSamplers returned 0.");
      }
      samplers_[x][y] = sampler;
    }
  }

  dynamic_vao_ = gl_state.GenVertexArray();
  dynamic_vbo_ = gl_state.GenBuffer();
  dynamic_ebo_ = gl_state.GenBuffer();
  if (dynamic_vao_ == 0 || dynamic_vbo_ == 0 || dynamic_ebo_ == 0) {
    return absl::InternalError(
        "Failed to allocate dynamic VAO/VBO/EBO handles.");
  }
  return absl::OkStatus();
}

OpenGlRenderer::RendererGlResources::~RendererGlResources() {
  if (!destroyed_) {
    ABSL_LOG(WARNING)
        << "OpenGlRenderer destroyed without calling Destroy() on the GL "
           "thread; skipping off-thread GL resource cleanup.";
    mesh_cache_.DetachWithoutGlCleanup();
  }
}

void OpenGlRenderer::RendererGlResources::Destroy(ScopedGlState& gl_state) {
  if (destroyed_) return;
  destroyed_ = true;
  mesh_cache_.DestroyOnGlThread(gl_state);

  gl_state.DeleteVertexArrays({dynamic_vao_});
  gl_state.DeleteBuffers({dynamic_vbo_, dynamic_ebo_, ubo_});
  dynamic_vao_ = 0;
  dynamic_vbo_ = 0;
  dynamic_ebo_ = 0;
  ubo_ = 0;

  std::vector<GlUint> owned_textures;
  owned_textures.reserve(uploaded_textures_.size() + 1);
  for (const auto& [id, tex] : uploaded_textures_) {
    if (tex.owned) owned_textures.push_back(tex.gl_texture_id);
  }
  owned_textures.push_back(placeholder_texture_);
  gl_state.DeleteTextures(owned_textures);
  uploaded_textures_.clear();
  placeholder_texture_ = 0;

  for (auto& row : samplers_) {
    gl_state.DeleteSamplers(row);
    row.fill(0);
  }
  gl_state.DeleteProgram(program_);
  program_ = 0;
}

void OpenGlRenderer::RendererGlResources::FlushPendingMeshDeletions(
    ScopedGlState& gl_state) {
  mesh_cache_.FlushPendingDeletions(gl_state);
}

GlUint OpenGlRenderer::RendererGlResources::UploadDynamicMesh(
    ScopedGlState& gl_state, absl::Span<const std::byte> vertex_data,
    absl::Span<const std::byte> index_data,
    const StrokeAttributeTypesAndOffsets& offsets, GlSizei vertex_stride) {
  gl_state.BindVertexArray(dynamic_vao_);
  gl_state.UploadArrayBuffer(dynamic_vbo_, vertex_data,
                             opengl_internal::kGlStreamDraw);
  gl_state.UploadElementArrayBuffer(dynamic_ebo_, index_data,
                                    opengl_internal::kGlStreamDraw);
  ConfigureMeshVaoAttributes(gl_state, dynamic_vao_, offsets, vertex_stride);
  return dynamic_vao_;
}

GlUint OpenGlRenderer::RendererGlResources::GetOrCreateCachedMeshVao(
    ScopedGlState& gl_state, const Mesh& mesh,
    const StrokeAttributeTypesAndOffsets& offsets, GlSizei vertex_stride) {
  return mesh_cache_.GetOrCreateCachedMeshVao(gl_state, mesh, offsets,
                                              vertex_stride);
}

void OpenGlRenderer::RendererGlResources::BindTexturesAndUploadUniforms(
    ScopedGlState& gl_state, const Uniforms& uniforms, const BrushPaint& paint,
    float brush_size, Point first_input_pos, Point last_input_pos) {
  Uniforms final_uniforms = uniforms;
  std::array<GlUint, kMaxTextureLayers> tex_ids;
  tex_ids.fill(placeholder_texture_);
  std::array<GlUint, kMaxTextureLayers> sampler_ids;
  sampler_ids.fill(samplers_[0][0]);

  uint32_t active_layers = 0;
  if (texture_store_ != nullptr) {
    for (const BrushPaint::TextureLayer& layer : paint.texture_layers) {
      if (active_layers >= kMaxTextureLayers) {
        ABSL_LOG(WARNING) << "Exceeded maximum number of texture layers.";
        break;
      }
      TextureLayerParams params = TextureToLayoutParams(
          layer, brush_size, first_input_pos, last_input_pos);
      if (params.client_id.empty()) continue;
      GlUint tex = GetOrLoadTexture(gl_state, params.client_id);
      if (tex == 0) {
        ABSL_LOG(WARNING) << "Texture not found in OpenGlTextureStore for "
                          << params.client_id;
        continue;
      }
      final_uniforms.layers[active_layers] = params.shader_params;
      tex_ids[active_layers] = tex;
      sampler_ids[active_layers] =
          samplers_[WrapModeIndex(params.wrap_x)][WrapModeIndex(params.wrap_y)];
      ++active_layers;
    }
  }
  final_uniforms.texture_layer_count = active_layers;

  for (uint32_t i = 0; i < kMaxTextureLayers; ++i) {
    gl_state.BindTextureAndSampler(i, tex_ids[i], sampler_ids[i]);
  }

  gl_state.UpdateUniformBuffer(ubo_, 0, sizeof(Uniforms), &final_uniforms);
  gl_state.BindUniformBufferBase0(ubo_);
}

GlUint OpenGlRenderer::RendererGlResources::GetOrLoadTexture(
    ScopedGlState& gl_state, absl::string_view client_id) {
  if (auto it = uploaded_textures_.find(client_id);
      it != uploaded_textures_.end()) {
    return it->second.gl_texture_id;
  }
  if (texture_store_ == nullptr) return 0;
  std::optional<OpenGlTextureData> data = texture_store_->GetTexture(client_id);
  if (!data.has_value()) return 0;

  if (data->gl_texture_id != 0) {
    uploaded_textures_.emplace(
        std::string(client_id),
        CachedTexture{.gl_texture_id = data->gl_texture_id, .owned = false});
    return data->gl_texture_id;
  }

  if (data->width <= 0 || data->height <= 0 ||
      static_cast<uint64_t>(data->rgba8_pixels.size()) <
          static_cast<uint64_t>(data->width) *
              static_cast<uint64_t>(data->height) * 4) {
    ABSL_LOG(WARNING) << "Invalid OpenGlTextureData for " << client_id;
    return 0;
  }

  std::vector<uint8_t> premul_storage;
  const uint8_t* upload_pixels = data->rgba8_pixels.data();
  if (!data->is_premultiplied) {
    premul_storage = PremultiplySrgbRgba8(data->rgba8_pixels);
    upload_pixels = premul_storage.data();
  }

  GlUint tex = gl_state.GenTexture();
  if (tex == 0) {
    ABSL_LOG(WARNING) << "glGenTextures returned 0 for " << client_id;
    return 0;
  }
  gl_state.UploadLinearSrgbRgba8Texture(0, tex, data->width, data->height,
                                        upload_pixels);

  uploaded_textures_.emplace(
      std::string(client_id),
      CachedTexture{.gl_texture_id = tex, .owned = true});
  return tex;
}

OpenGlRenderer::OpenGlRenderer(GlScopeFactory gl_scope, Options options,
                               std::unique_ptr<RendererGlResources> resources)
    : gl_scope_(gl_scope),
      options_(options),
      resources_(std::move(resources)) {}

absl::StatusOr<OpenGlRenderer> OpenGlRenderer::Create(
    absl_nullable std::shared_ptr<const OpenGlTextureStore> texture_store,
    Options options) {
  if (options.sample_count.has_value() && *options.sample_count <= 0) {
    return absl::InvalidArgumentError(
        absl::StrCat("Invalid MSAA sample count: ", *options.sample_count));
  }

  ABSL_ASSIGN_OR_RETURN(GlFunctions gl, opengl_internal::LoadGlFunctions(
                                            options.get_proc_address));
  ABSL_RETURN_IF_ERROR(opengl_internal::ValidateGlEs30Context(gl));

  GlScopeFactory gl_scope(gl);
  ScopedGlState gl_state = gl_scope.Enter();
  ABSL_ASSIGN_OR_RETURN(
      std::unique_ptr<RendererGlResources> resources,
      RendererGlResources::Create(gl_state, std::move(texture_store)));
  return OpenGlRenderer(gl_scope, options, std::move(resources));
}

void OpenGlRenderer::Destroy() {
  if (resources_ != nullptr) {
    ScopedGlState gl_state = gl_scope_.Enter();
    resources_->Destroy(gl_state);
    resources_.reset();
  }
}

std::optional<int> OpenGlRenderer::GetSampleCount() const {
  if (resources_ == nullptr) return std::nullopt;
  return options_.sample_count;
}

absl::Status OpenGlRenderer::Draw(const InProgressStroke& in_progress_stroke,
                                  const AffineTransform& object_to_canvas,
                                  const AffineTransform& canvas_to_ndc,
                                  absl::Duration animator_clock_state) {
  if (resources_ == nullptr) {
    return absl::FailedPreconditionError("OpenGlRenderer has been destroyed.");
  }
  ScopedGlState gl_state = gl_scope_.Enter();
  return Draw(gl_state, in_progress_stroke, object_to_canvas, canvas_to_ndc,
              animator_clock_state);
}

absl::Status OpenGlRenderer::Draw(const Stroke& stroke,
                                  const AffineTransform& object_to_canvas,
                                  const AffineTransform& canvas_to_ndc,
                                  absl::Duration animator_clock_state) {
  if (resources_ == nullptr) {
    return absl::FailedPreconditionError("OpenGlRenderer has been destroyed.");
  }
  ScopedGlState gl_state = gl_scope_.Enter();
  return Draw(gl_state, stroke, object_to_canvas, canvas_to_ndc,
              animator_clock_state);
}

bool OpenGlRenderer::ResolveEncodeOutputAsSrgb(ScopedGlState& gl_state) const {
  const bool is_desktop_gl = resources_->is_desktop_gl();
  switch (options_.framebuffer_color_encoding) {
    case FramebufferColorEncoding::kSrgb:
      if (is_desktop_gl) {
        gl_state.EnsureDesktopFramebufferSrgbEnabled();
      }
      return false;
    case FramebufferColorEncoding::kLinear:
      return true;
    case FramebufferColorEncoding::kAuto:
      if (gl_state.IsDrawFramebufferSrgbEncoded(is_desktop_gl)) {
        if (is_desktop_gl) {
          gl_state.EnsureDesktopFramebufferSrgbEnabled();
        }
        return false;
      }
      return true;
  }
  return false;
}

void OpenGlRenderer::SetupCommonPipelineState(ScopedGlState& gl_state) const {
  gl_state.UseProgram(resources_->program());
  gl_state.SetBlendEnabled(true);
  gl_state.SetBlendEquationSeparate(opengl_internal::kGlFuncAdd,
                                    opengl_internal::kGlFuncAdd);
  gl_state.SetBlendFuncSeparate(
      opengl_internal::kGlOne, opengl_internal::kGlOneMinusSrcAlpha,
      opengl_internal::kGlOne, opengl_internal::kGlOneMinusSrcAlpha);
  gl_state.SetDepthEnabled(false);
  gl_state.SetDepthMask(opengl_internal::kGlFalse);
  gl_state.SetCullFaceEnabled(false);
  gl_state.SetColorMask(opengl_internal::kGlTrue, opengl_internal::kGlTrue,
                        opengl_internal::kGlTrue, opengl_internal::kGlTrue);
}

void OpenGlRenderer::ConfigureStencilForPaint(ScopedGlState& gl_state,
                                              const BrushPaint& paint) const {
  if (paint.self_overlap == BrushPaint::SelfOverlap::kDiscard &&
      options_.has_stencil_buffer) {
    gl_state.SetStencilEnabled(true);
    gl_state.SetStencilWriteMask(0xFF);
    gl_state.SetStencilFunc(opengl_internal::kGlEqual, 0, 0xFF);
    gl_state.SetStencilOp(opengl_internal::kGlKeep, opengl_internal::kGlKeep,
                          opengl_internal::kGlIncr);
  } else {
    gl_state.SetStencilEnabled(false);
  }
}

absl::Status OpenGlRenderer::DrawMesh(
    ScopedGlState& gl_state, const Uniforms& uniforms, const BrushPaint& paint,
    float brush_size, Point first_input_pos, Point last_input_pos, GlUint vao,
    size_t index_stride, uint32_t index_count) {
  if (index_count == 0 || vao == 0) return absl::OkStatus();
  if (index_stride != 2 && index_stride != 4) {
    return absl::InvalidArgumentError(
        absl::StrCat("Unsupported index stride: ", index_stride));
  }
  resources_->BindTexturesAndUploadUniforms(
      gl_state, uniforms, paint, brush_size, first_input_pos, last_input_pos);
  GlEnum index_type = (index_stride == 2) ? opengl_internal::kGlUnsignedShort
                                          : opengl_internal::kGlUnsignedInt;
  gl_state.DrawTriangles(vao, static_cast<GlSizei>(index_count), index_type);
  return absl::OkStatus();
}

absl::Status OpenGlRenderer::Draw(ScopedGlState& gl_state,
                                  const InProgressStroke& in_progress_stroke,
                                  const AffineTransform& object_to_canvas,
                                  const AffineTransform& canvas_to_ndc,
                                  absl::Duration animator_clock_state) {
  resources_->FlushPendingMeshDeletions(gl_state);

  const Brush* brush = in_progress_stroke.GetBrush();
  if (brush == nullptr || in_progress_stroke.InputCount() == 0) {
    return absl::OkStatus();
  }

  SetupCommonPipelineState(gl_state);

  const bool encode_srgb = ResolveEncodeOutputAsSrgb(gl_state);
  const std::array<float, 16> object_to_ndc_mat =
      AffineTransformToMat4(canvas_to_ndc * object_to_canvas);
  const std::array<float, 4> object_to_canvas_linear =
      AffineTransformLinearToVec4(object_to_canvas);
  const bool request_shader_aa = !options_.sample_count.has_value();
  const StrokeInputBatch& inputs = in_progress_stroke.GetInputs();
  Point first_pos = inputs.Get(0).position;
  Point last_pos = inputs.Get(in_progress_stroke.InputCount() - 1).position;

  uint32_t coat_count = in_progress_stroke.BrushCoatCount();
  absl::Span<const BrushCoat> coats = brush->GetCoats();

  for (uint32_t coat_index = 0; coat_index < coat_count; ++coat_index) {
    if (coat_index >= coats.size()) break;
    const MutableMesh& mesh = in_progress_stroke.GetMesh(coat_index);
    if (mesh.TriangleCount() == 0 || mesh.VertexCount() == 0) continue;

    const MeshFormat& format = in_progress_stroke.GetMeshFormat(coat_index);
    StrokeAttributeTypesAndOffsets offsets =
        GetInProgressStrokeAttributeTypesAndOffsets(
            format, StrokeVertex::kFullFormatAttributeIndices);
    std::optional<CoatDrawPlan> plan = CoatDrawPlan::Create(
        coats[coat_index], offsets,
        {.supports_self_overlap_discard = options_.has_stencil_buffer,
         .request_shader_aa = request_shader_aa});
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
        .encode_output_as_srgb = encode_srgb,
    });
    if (!uniforms.has_value()) continue;

    absl::Span<const std::byte> raw_vertex_data = mesh.RawVertexData();
    absl::Span<const std::byte> raw_index_data = mesh.RawIndexData();
    if (raw_vertex_data.empty() || raw_index_data.empty()) continue;

    GlUint vao = resources_->UploadDynamicMesh(
        gl_state, raw_vertex_data, raw_index_data, offsets,
        static_cast<GlSizei>(mesh.VertexStride()));
    uint32_t index_count = static_cast<uint32_t>(mesh.TriangleCount()) * 3;

    ConfigureStencilForPaint(gl_state, plan->Paint());
    if (plan->UseDiscardStencil()) {
      gl_state.ClearStencilBuffer(0);
    }
    for (ShaderAntiAliasing pass_shader_aa : plan->ShaderAaPasses()) {
      SetShaderAntiAliasingOffsets(offsets, pass_shader_aa, *uniforms);
      ABSL_RETURN_IF_ERROR(DrawMesh(gl_state, *uniforms, plan->Paint(),
                                    brush->GetSize(), first_pos, last_pos, vao,
                                    mesh.IndexStride(), index_count));
    }
  }
  return absl::OkStatus();
}

absl::Status OpenGlRenderer::Draw(ScopedGlState& gl_state, const Stroke& stroke,
                                  const AffineTransform& object_to_canvas,
                                  const AffineTransform& canvas_to_ndc,
                                  absl::Duration animator_clock_state) {
  resources_->FlushPendingMeshDeletions(gl_state);

  if (stroke.GetInputs().Size() == 0) {
    return absl::OkStatus();
  }
  const PartitionedMesh& shape = stroke.GetShape();
  uint32_t group_count = shape.RenderGroupCount();
  if (group_count == 0) {
    return absl::OkStatus();
  }

  SetupCommonPipelineState(gl_state);

  const bool encode_srgb = ResolveEncodeOutputAsSrgb(gl_state);
  const std::array<float, 16> object_to_ndc_mat =
      AffineTransformToMat4(canvas_to_ndc * object_to_canvas);
  const std::array<float, 4> object_to_canvas_linear =
      AffineTransformLinearToVec4(object_to_canvas);
  const bool request_shader_aa = !options_.sample_count.has_value();
  const Brush& brush = stroke.GetBrush();
  absl::Span<const BrushCoat> coats = brush.GetCoats();
  const StrokeInputBatch& inputs = stroke.GetInputs();
  Point first_pos = inputs.Get(0).position;
  Point last_pos = inputs.Get(inputs.Size() - 1).position;

  for (uint32_t coat_index = 0; coat_index < group_count; ++coat_index) {
    if (coat_index >= coats.size()) break;
    absl::Span<const Mesh> meshes = shape.RenderGroupMeshes(coat_index);
    if (meshes.empty()) continue;

    const MeshFormat& format = shape.RenderGroupFormat(coat_index);
    StrokeVertex::FormatAttributeIndices attribute_indices =
        StrokeVertex::FindAttributeIndices(format);
    ABSL_ASSIGN_OR_RETURN(
        StrokeAttributeTypesAndOffsets offsets,
        GetValidatedStrokeAttributeTypesAndOffsets(format, attribute_indices));

    std::optional<CoatDrawPlan> plan = CoatDrawPlan::Create(
        coats[coat_index], offsets,
        {.supports_self_overlap_discard = options_.has_stencil_buffer,
         .request_shader_aa = request_shader_aa});
    if (!plan.has_value()) continue;

    int32_t vertex_stride = static_cast<int32_t>(format.PackedVertexStride());
    float paint_animation_progress =
        CalculateCurrentAnimationPhaseForBrushPaint(
            animator_clock_state, brush.GetFamily(), plan->Paint(),
            inputs.GetBasePaintAnimationPhase());
    std::optional<Uniforms> uniforms = MakeCoatUniforms({
        .brush = brush,
        .paint = plan->Paint(),
        .attribute_offsets = offsets,
        .vertex_stride = vertex_stride,
        .object_to_ndc_transform = object_to_ndc_mat,
        .object_to_canvas_linear = object_to_canvas_linear,
        .paint_animation_progress = paint_animation_progress,
        .encode_output_as_srgb = encode_srgb,
    });
    if (!uniforms.has_value()) continue;

    ConfigureStencilForPaint(gl_state, plan->Paint());
    if (plan->UseDiscardStencil()) {
      gl_state.ClearStencilBuffer(0);
    }
    for (ShaderAntiAliasing pass_shader_aa : plan->ShaderAaPasses()) {
      SetShaderAntiAliasingOffsets(offsets, pass_shader_aa, *uniforms);
      for (const Mesh& mesh : meshes) {
        if (mesh.TriangleCount() == 0 || mesh.VertexCount() == 0) continue;
        GlUint vao = resources_->GetOrCreateCachedMeshVao(
            gl_state, mesh, offsets, static_cast<GlSizei>(vertex_stride));
        SetPackedMeshUnpackingTransforms(mesh, attribute_indices,
                                         pass_shader_aa, *uniforms);
        ABSL_RETURN_IF_ERROR(
            DrawMesh(gl_state, *uniforms, plan->Paint(), brush.GetSize(),
                     first_pos, last_pos, vao, mesh.IndexStride(),
                     static_cast<uint32_t>(mesh.TriangleCount()) * 3));
      }
    }
  }
  return absl::OkStatus();
}

}  // namespace ink::rendering::opengl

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

#include "ink/rendering/opengl/gl_pipeline_resources.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/base/thread_annotations.h"
#include "absl/container/flat_hash_map.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/synchronization/mutex.h"
#include "absl/types/span.h"
#include "ink/geometry/mesh.h"
#include "ink/rendering/common/stroke_attribute_helpers.h"
#include "ink/rendering/common/wgsl_shader_helpers.h"
#include "ink/rendering/opengl/embedded_shaders.h"
#include "ink/rendering/opengl/gl_functions.h"
#include "ink/rendering/opengl/scoped_gl_state.h"

namespace ink::rendering::opengl_internal {
namespace {

constexpr GlUint kAttrLocationPositionAndOpacityShift = 0;
constexpr GlUint kAttrLocationHclShift = 1;
constexpr GlUint kAttrLocationSideDerivativeAndLabel = 2;
constexpr GlUint kAttrLocationForwardDerivativeAndLabel = 3;
constexpr GlUint kAttrLocationSurfaceUvAndAnimationOffset = 4;

std::atomic<uint64_t> g_next_renderer_id{1};

void ConfigureAttribute(ScopedGlState& gl_state, GlUint location,
                        std::optional<TypeAndByteOffset> attr, GlSizei stride) {
  if (!attr.has_value() || attr->offset < 0) {
    gl_state.DisableVertexAttribArray(location);
    return;
  }
  const uintptr_t byte_offset = static_cast<uintptr_t>(attr->offset);
  switch (attr->type) {
    case AttributeType::kUByte4:
      gl_state.SetVertexAttribPointer(location, 4, kGlUnsignedByte, kGlFalse,
                                      stride, byte_offset);
      break;
    case AttributeType::kFloat3:
      gl_state.SetVertexAttribPointer(location, 3, kGlFloat, kGlFalse, stride,
                                      byte_offset);
      break;
    case AttributeType::kFloat2:
      gl_state.SetVertexAttribPointer(location, 2, kGlFloat, kGlFalse, stride,
                                      byte_offset);
      break;
  }
}

void DeleteGlMeshObjects(ScopedGlState& gl_state,
                         const std::vector<GlUint>& vaos,
                         const std::vector<GlUint>& vbos,
                         const std::vector<GlUint>& ebos) {
  gl_state.DeleteVertexArrays(vaos);
  gl_state.DeleteBuffers(vbos);
  gl_state.DeleteBuffers(ebos);
}

}  // namespace

absl::StatusOr<GlUint> CreateStrokeShaderProgram(ScopedGlState& gl_state) {
  ABSL_ASSIGN_OR_RETURN(
      GlUint program, gl_state.CreateShaderProgram(kGlslVertexShaderSource,
                                                   kGlslFragmentShaderSource));

  // GLSL ES 3.00 does not support `layout(binding = ...)` on uniform blocks, so
  // bind Naga's per-stage UBO blocks to binding point 0 explicitly.
  for (const char* block_name :
       {"Uniforms_block_0Vertex", "Uniforms_block_0Fragment"}) {
    if (absl::Status status = gl_state.BindUniformBlock(program, block_name, 0);
        !status.ok()) {
      gl_state.DeleteProgram(program);
      return status;
    }
  }

  // Bind Naga's GLSL ES 3.00 combined texture+sampler uniforms
  // (`@group(0) @binding(2..5)` -> `_group_0_binding_{2..5}_fs`) to texture
  // units `0..3`.
  constexpr uint32_t kFirstTextureBindingIndex = 2;
  for (uint32_t i = 0; i < kMaxTextureLayers; ++i) {
    std::string sampler_name =
        absl::StrCat("_group_0_binding_", i + kFirstTextureBindingIndex, "_fs");
    gl_state.SetProgramUniform1i(program, sampler_name.c_str(),
                                 static_cast<GlInt>(i));
  }
  return program;
}

void ConfigureMeshVaoAttributes(ScopedGlState& gl_state, GlUint vao,
                                const StrokeAttributeTypesAndOffsets& offsets,
                                GlSizei stride) {
  gl_state.BindVertexArray(vao);
  ConfigureAttribute(gl_state, kAttrLocationPositionAndOpacityShift,
                     offsets.position_and_opacity_shift, stride);
  ConfigureAttribute(gl_state, kAttrLocationHclShift, offsets.hcl_shift,
                     stride);
  ConfigureAttribute(gl_state, kAttrLocationSideDerivativeAndLabel,
                     offsets.side_derivative_and_label, stride);
  ConfigureAttribute(gl_state, kAttrLocationForwardDerivativeAndLabel,
                     offsets.forward_derivative_and_label, stride);
  ConfigureAttribute(gl_state, kAttrLocationSurfaceUvAndAnimationOffset,
                     offsets.surface_uv_and_paint_animation_offset, stride);
}

struct GlMeshCache::ResourceTracker {
  struct GlHandles {
    GlUint vao = 0;
    GlUint vbo = 0;
    GlUint ebo = 0;
  };

  absl::Mutex mutex;
  bool alive ABSL_GUARDED_BY(mutex) = true;
  absl::flat_hash_map<const CachedMeshResource*, GlHandles> live_resources
      ABSL_GUARDED_BY(mutex);
  std::vector<GlUint> pending_vaos ABSL_GUARDED_BY(mutex);
  std::vector<GlUint> pending_vbos ABSL_GUARDED_BY(mutex);
  std::vector<GlUint> pending_ebos ABSL_GUARDED_BY(mutex);
};

struct GlMeshCache::CachedMeshResource {
  uint64_t renderer_id = 0;
  GlUint vao = 0;
  GlUint vbo = 0;
  GlUint ebo = 0;
  std::weak_ptr<ResourceTracker> tracker;

  ~CachedMeshResource() {
    if (auto locked = tracker.lock()) {
      absl::MutexLock lock(locked->mutex);
      locked->live_resources.erase(this);
      if (locked->alive) {
        locked->pending_vaos.push_back(vao);
        locked->pending_vbos.push_back(vbo);
        locked->pending_ebos.push_back(ebo);
      }
    }
  }
};

// Copyable handle stored in `Mesh::SetCachedRenderingData`.
struct GlMeshCache::CachedGlMeshBuffers {
  std::shared_ptr<CachedMeshResource> resource;
};

GlMeshCache::GlMeshCache()
    : renderer_id_(g_next_renderer_id.fetch_add(1, std::memory_order_relaxed)),
      tracker_(std::make_shared<ResourceTracker>()) {}

GlUint GlMeshCache::GetOrCreateCachedMeshVao(
    ScopedGlState& gl_state, const Mesh& mesh,
    const StrokeAttributeTypesAndOffsets& offsets, GlSizei vertex_stride) {
  if (tracker_ == nullptr) return 0;
  {
    absl::MutexLock lock(tracker_->mutex);
    if (!tracker_->alive) return 0;
  }

  if (mesh.HasCachedRenderingData<CachedGlMeshBuffers>()) {
    const auto& cached = mesh.GetCachedRenderingData<CachedGlMeshBuffers>();
    if (cached.resource != nullptr &&
        cached.resource->renderer_id == renderer_id_ &&
        cached.resource->vao != 0) {
      return cached.resource->vao;
    }
  }

  absl::Span<const std::byte> vertex_data = mesh.RawVertexData();
  absl::Span<const std::byte> index_data = mesh.RawIndexData();
  if (vertex_data.empty() || index_data.empty()) return 0;

  auto resource = std::make_shared<CachedMeshResource>();
  resource->renderer_id = renderer_id_;
  resource->vao = gl_state.GenVertexArray();
  resource->vbo = gl_state.GenBuffer();
  resource->ebo = gl_state.GenBuffer();
  if (resource->vao == 0 || resource->vbo == 0 || resource->ebo == 0) {
    gl_state.DeleteVertexArrays({resource->vao});
    gl_state.DeleteBuffers({resource->vbo, resource->ebo});
    return 0;
  }

  gl_state.BindVertexArray(resource->vao);
  gl_state.UploadArrayBuffer(resource->vbo, vertex_data, kGlStaticDraw);
  gl_state.UploadElementArrayBuffer(resource->ebo, index_data, kGlStaticDraw);

  ConfigureMeshVaoAttributes(gl_state, resource->vao, offsets, vertex_stride);
  resource->tracker = tracker_;
  GlUint vao = resource->vao;
  {
    absl::MutexLock lock(tracker_->mutex);
    tracker_->live_resources.emplace(
        resource.get(),
        ResourceTracker::GlHandles{
            .vao = resource->vao, .vbo = resource->vbo, .ebo = resource->ebo});
  }
  mesh.SetCachedRenderingData(
      CachedGlMeshBuffers{.resource = std::move(resource)});
  return vao;
}

void GlMeshCache::FlushPendingDeletions(ScopedGlState& gl_state) {
  if (tracker_ == nullptr) return;
  std::vector<GlUint> vaos;
  std::vector<GlUint> vbos;
  std::vector<GlUint> ebos;
  {
    absl::MutexLock lock(tracker_->mutex);
    vaos.swap(tracker_->pending_vaos);
    vbos.swap(tracker_->pending_vbos);
    ebos.swap(tracker_->pending_ebos);
  }
  DeleteGlMeshObjects(gl_state, vaos, vbos, ebos);
}

void GlMeshCache::DestroyOnGlThread(ScopedGlState& gl_state) {
  if (tracker_ == nullptr) return;
  std::vector<GlUint> vaos;
  std::vector<GlUint> vbos;
  std::vector<GlUint> ebos;
  {
    absl::MutexLock lock(tracker_->mutex);
    tracker_->alive = false;
    vaos.swap(tracker_->pending_vaos);
    vbos.swap(tracker_->pending_vbos);
    ebos.swap(tracker_->pending_ebos);
    for (const auto& [resource, handles] : tracker_->live_resources) {
      vaos.push_back(handles.vao);
      vbos.push_back(handles.vbo);
      ebos.push_back(handles.ebo);
    }
    tracker_->live_resources.clear();
  }
  DeleteGlMeshObjects(gl_state, vaos, vbos, ebos);
}

void GlMeshCache::DetachWithoutGlCleanup() {
  if (tracker_ == nullptr) return;
  absl::MutexLock lock(tracker_->mutex);
  tracker_->alive = false;
  tracker_->live_resources.clear();
  tracker_->pending_vaos.clear();
  tracker_->pending_vbos.clear();
  tracker_->pending_ebos.clear();
}

}  // namespace ink::rendering::opengl_internal

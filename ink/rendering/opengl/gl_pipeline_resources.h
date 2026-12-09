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

#ifndef INK_RENDERING_OPENGL_GL_PIPELINE_RESOURCES_H_
#define INK_RENDERING_OPENGL_GL_PIPELINE_RESOURCES_H_

#include <cstdint>
#include <memory>

#include "absl/status/statusor.h"
#include "ink/geometry/mesh.h"
#include "ink/rendering/common/stroke_attribute_helpers.h"
#include "ink/rendering/opengl/gl_functions.h"
#include "ink/rendering/opengl/scoped_gl_state.h"

namespace ink::rendering::opengl_internal {

// Compiles and links the embedded GLSL ES 3.00 stroke shader program, binds
// Naga's per-stage UBO blocks (`Uniforms_block_0Vertex` and
// `Uniforms_block_0Fragment`) to UBO binding point 0, and binds combined
// texture+sampler uniforms (`_group_0_binding_{2..5}_fs`) to texture units
// `0..3` via `gl_state`.
absl::StatusOr<GlUint> CreateStrokeShaderProgram(ScopedGlState& gl_state);

// Binds `vao` via `gl_state` and configures stroke vertex attribute locations
// `0..4` to match `offsets` and `stride`.
void ConfigureMeshVaoAttributes(ScopedGlState& gl_state, GlUint vao,
                                const StrokeAttributeTypesAndOffsets& offsets,
                                GlSizei stride);

// Manages per-renderer cached `Mesh` GPU buffers (`VAO`/`VBO`/`EBO`) stored in
// `Mesh::SetCachedRenderingData`, safely deferring GL deletion to the owning GL
// thread when `Mesh` objects are destroyed on arbitrary non-GL threads (e.g.,
// JVM/Kotlin GC threads).
class GlMeshCache {
 public:
  GlMeshCache();
  ~GlMeshCache() = default;

  GlMeshCache(const GlMeshCache&) = delete;
  GlMeshCache& operator=(const GlMeshCache&) = delete;
  GlMeshCache(GlMeshCache&&) noexcept = default;
  GlMeshCache& operator=(GlMeshCache&&) noexcept = default;

  // Returns the cached VAO for `mesh` on this renderer, or uploads its vertex
  // and index buffers into a newly created VAO (mutating VAO/VBO/EBO bindings
  // via `gl_state`) and attaches it to `mesh`. Returns `0` if `mesh` has no
  // vertex or index bytes. Must be called on the owning GL thread.
  GlUint GetOrCreateCachedMeshVao(ScopedGlState& gl_state, const Mesh& mesh,
                                  const StrokeAttributeTypesAndOffsets& offsets,
                                  GlSizei vertex_stride);

  // Deletes any GPU objects queued by off-thread `Mesh` destruction. Must be
  // called on the owning GL thread.
  void FlushPendingDeletions(ScopedGlState& gl_state);

  // Marks the cache dead and deletes all live and pending cached GPU resources
  // on the owning GL thread. Subsequent `Mesh` destructions become no-ops.
  void DestroyOnGlThread(ScopedGlState& gl_state);

  // Marks the cache dead without issuing GL calls (used when the renderer is
  // destroyed off the GL thread without a prior `Destroy()`).
  void DetachWithoutGlCleanup();

 private:
  struct ResourceTracker;
  struct CachedMeshResource;
  struct CachedGlMeshBuffers;

  uint64_t renderer_id_;
  std::shared_ptr<ResourceTracker> tracker_;
};

}  // namespace ink::rendering::opengl_internal

#endif  // INK_RENDERING_OPENGL_GL_PIPELINE_RESOURCES_H_

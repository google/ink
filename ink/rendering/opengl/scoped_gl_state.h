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

#ifndef INK_RENDERING_OPENGL_SCOPED_GL_STATE_H_
#define INK_RENDERING_OPENGL_SCOPED_GL_STATE_H_

#include <array>
#include <cstddef>
#include <cstdint>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/types/span.h"
#include "ink/rendering/opengl/gl_functions.h"

namespace ink::rendering::opengl_internal {

// RAII scope that snapshots OpenGL ES 3.0 state on construction, provides
// typed helpers to mutate that state while in scope, and restores every
// snapshotted field on destruction so the host application's GL context state
// is undisturbed across `OpenGlRenderer` calls.
//
// Each tracked piece of GL state is owned by a dedicated RAII member whose
// constructor saves the state and destructor restores it, keeping mutated state
// in sync with saved/restored state by construction.
class ScopedGlState {
 public:
  // Matches `MAX_TEXTURE_LAYERS` in `StrokeShader.wgsl`.
  // LINT.IfChange(max_texture_layers)
  static constexpr uint32_t kSavedTextureUnitCount = 4;
  // LINT.ThenChange(
  //   ../common/wgsl_shader_helpers.h:max_texture_layers,
  //   ../webgpu/StrokeShader.wgsl:max_texture_layers
  // )

  explicit ScopedGlState(const GlFunctions& gl);
  ScopedGlState(const ScopedGlState&) = delete;
  ScopedGlState& operator=(const ScopedGlState&) = delete;
  ~ScopedGlState() = default;

  // State-mutation helpers delegating to the corresponding RAII sub-objects.
  void UseProgram(GlUint program);
  void BindVertexArray(GlUint vao);
  void BindArrayBuffer(GlUint buffer);
  void BindElementArrayBuffer(GlUint buffer);
  void BindUniformBuffer(GlUint buffer);
  void BindUniformBufferBase0(GlUint buffer);
  // `unit` must be less than `kSavedTextureUnitCount`.
  void BindTexture(uint32_t unit, GlUint texture);
  // `unit` must be less than `kSavedTextureUnitCount`.
  void BindTextureAndSampler(uint32_t unit, GlUint texture, GlUint sampler);

  void SetBlendEnabled(bool enabled);
  void SetBlendEquationSeparate(GlEnum mode_rgb, GlEnum mode_alpha);
  void SetBlendFuncSeparate(GlEnum src_rgb, GlEnum dst_rgb, GlEnum src_alpha,
                            GlEnum dst_alpha);

  void SetStencilEnabled(bool enabled);
  void SetClearStencil(GlInt clear_value);
  void SetStencilFunc(GlEnum func, GlInt ref, GlUint mask);
  void SetStencilOp(GlEnum fail, GlEnum zfail, GlEnum zpass);
  void SetStencilWriteMask(GlUint mask);

  void SetDepthEnabled(bool enabled);
  void SetDepthMask(GlBoolean flag);
  void SetCullFaceEnabled(bool enabled);
  void SetColorMask(GlBoolean r, GlBoolean g, GlBoolean b, GlBoolean a);

  // Resets pixel unpack buffer binding and unpack parameters for tightly packed
  // client-memory `glTexImage2D` uploads.
  void ResetPixelUnpackForUpload();

  // Compiles `vertex_source` and `fragment_source` and links them into a new
  // program object without mutating global GL context bindings.
  absl::StatusOr<GlUint> CreateShaderProgram(const char* vertex_source,
                                             const char* fragment_source);
  void DeleteProgram(GlUint program);
  absl::Status BindUniformBlock(GlUint program, const char* block_name,
                                GlUint binding_point);
  // Binds `program` via `UseProgram` (restored on scope exit) and sets an
  // integer uniform if `uniform_name` is active in `program`.
  void SetProgramUniform1i(GlUint program, const char* uniform_name,
                           GlInt value);

  // Vertex array and buffer lifecycle, upload, and attribute configuration
  // helpers. `UploadElementArrayBuffer`, `DisableVertexAttribArray`, and
  // `SetVertexAttribPointer` operate on the renderer-owned VAO currently bound
  // via `BindVertexArray`.
  GlUint GenVertexArray();
  GlUint GenBuffer();
  void DeleteVertexArrays(absl::Span<const GlUint> vaos);
  void DeleteBuffers(absl::Span<const GlUint> buffers);
  void UploadArrayBuffer(GlUint buffer, absl::Span<const std::byte> data,
                         GlEnum usage);
  void UploadElementArrayBuffer(GlUint buffer, absl::Span<const std::byte> data,
                                GlEnum usage);
  void DisableVertexAttribArray(GlUint location);
  void SetVertexAttribPointer(GlUint location, GlInt size, GlEnum type,
                              GlBoolean normalized, GlSizei stride,
                              uintptr_t byte_offset);

  // Uniform buffer, texture, sampler, framebuffer-query, and draw/clear
  // operations routed through tracked bindings and unpack state.
  bool IsDesktopGl() const;
  void AllocateUniformBuffer(GlUint buffer, GlSizeiptr size, GlEnum usage);
  void UpdateUniformBuffer(GlUint buffer, GlIntptr offset, GlSizeiptr size,
                           const void* data);
  GlUint GenTexture();
  void DeleteTextures(absl::Span<const GlUint> textures);
  // Binds `texture` on `unit` (< `kSavedTextureUnitCount`), resets pixel unpack
  // state, uploads tightly packed RGBA8 pixels as `GL_SRGB8_ALPHA8`, and sets
  // linear min/mag filtering.
  void UploadLinearSrgbRgba8Texture(uint32_t unit, GlUint texture,
                                    GlSizei width, GlSizei height,
                                    const uint8_t* pixels);
  GlUint CreateLinearSampler(GlInt wrap_s, GlInt wrap_t);
  void DeleteSamplers(absl::Span<const GlUint> samplers);
  bool IsDrawFramebufferSrgbEncoded(bool is_desktop_gl) const;
  // Desktop OpenGL only: enables `GL_FRAMEBUFFER_SRGB` if currently disabled
  // and restores `GL_FALSE` on scope exit (no-op when already enabled). Must
  // not be called on OpenGL ES 3.0, where the enum is invalid.
  void EnsureDesktopFramebufferSrgbEnabled();
  void ClearStencilBuffer(GlInt clear_value);
  void DrawTriangles(GlUint vao, GlSizei index_count, GlEnum index_type);

 private:
  class Capability {
   public:
    Capability(const GlFunctions& gl, GlEnum cap);
    ~Capability();
    void SetEnabled(bool enabled);

   private:
    const GlFunctions& gl_;
    GlEnum cap_;
    GlBoolean saved_;
  };

  class Program {
   public:
    explicit Program(const GlFunctions& gl);
    ~Program();
    void Use(GlUint program);

   private:
    const GlFunctions& gl_;
    GlInt saved_ = 0;
  };

  class Vao {
   public:
    explicit Vao(const GlFunctions& gl);
    ~Vao();
    void Bind(GlUint vao);

   private:
    const GlFunctions& gl_;
    GlInt saved_ = 0;
  };

  class BufferBinding {
   public:
    BufferBinding(const GlFunctions& gl, GlEnum target, GlEnum binding_pname);
    ~BufferBinding();
    void Bind(GlUint buffer);

   private:
    const GlFunctions& gl_;
    GlEnum target_;
    GlInt saved_ = 0;
  };

  class UniformBufferSlot {
   public:
    UniformBufferSlot(const GlFunctions& gl, GlUint index);
    ~UniformBufferSlot();
    void BindBase(GlUint buffer);

   private:
    const GlFunctions& gl_;
    GlUint index_;
    GlInt saved_buffer_ = 0;
    GlInt64 saved_start_ = 0;
    GlInt64 saved_size_ = 0;
  };

  class TextureUnits {
   public:
    explicit TextureUnits(const GlFunctions& gl);
    ~TextureUnits();
    void BindTexture(uint32_t unit, GlUint texture);
    void BindTextureAndSampler(uint32_t unit, GlUint texture, GlUint sampler);

   private:
    const GlFunctions& gl_;
    GlInt saved_active_texture_ = static_cast<GlInt>(kGlTexture0);
    std::array<GlInt, kSavedTextureUnitCount> saved_textures_ = {};
    std::array<GlInt, kSavedTextureUnitCount> saved_samplers_ = {};
  };

  class BlendState {
   public:
    explicit BlendState(const GlFunctions& gl);
    ~BlendState();
    void SetEnabled(bool enabled);
    void SetEquationSeparate(GlEnum mode_rgb, GlEnum mode_alpha);
    void SetFuncSeparate(GlEnum src_rgb, GlEnum dst_rgb, GlEnum src_alpha,
                         GlEnum dst_alpha);

   private:
    const GlFunctions& gl_;
    Capability enabled_;
    GlInt src_rgb_ = static_cast<GlInt>(kGlOne);
    GlInt dst_rgb_ = static_cast<GlInt>(kGlZero);
    GlInt src_alpha_ = static_cast<GlInt>(kGlOne);
    GlInt dst_alpha_ = static_cast<GlInt>(kGlZero);
    GlInt eq_rgb_ = static_cast<GlInt>(kGlFuncAdd);
    GlInt eq_alpha_ = static_cast<GlInt>(kGlFuncAdd);
  };

  class StencilFace {
   public:
    StencilFace(const GlFunctions& gl, GlEnum face);
    ~StencilFace();
    void SetFunc(GlEnum func, GlInt ref, GlUint mask);
    void SetOp(GlEnum fail, GlEnum zfail, GlEnum zpass);
    void SetWriteMask(GlUint mask);

   private:
    const GlFunctions& gl_;
    GlEnum face_;
    GlInt func_ = static_cast<GlInt>(kGlAlways);
    GlInt ref_ = 0;
    GlInt value_mask_ = 0xFF;
    GlInt fail_ = static_cast<GlInt>(kGlKeep);
    GlInt zfail_ = static_cast<GlInt>(kGlKeep);
    GlInt zpass_ = static_cast<GlInt>(kGlKeep);
    GlInt writemask_ = 0xFF;
  };

  class ClearStencil {
   public:
    explicit ClearStencil(const GlFunctions& gl);
    ~ClearStencil();
    void Set(GlInt clear_value);

   private:
    const GlFunctions& gl_;
    GlInt saved_ = 0;
  };

  class DepthMask {
   public:
    explicit DepthMask(const GlFunctions& gl);
    ~DepthMask();
    void Set(GlBoolean flag);

   private:
    const GlFunctions& gl_;
    GlBoolean saved_ = kGlTrue;
  };

  class ColorMask {
   public:
    explicit ColorMask(const GlFunctions& gl);
    ~ColorMask();
    void Set(GlBoolean r, GlBoolean g, GlBoolean b, GlBoolean a);

   private:
    const GlFunctions& gl_;
    std::array<GlBoolean, 4> saved_ = {kGlTrue, kGlTrue, kGlTrue, kGlTrue};
  };

  class PixelUnpackParam {
   public:
    PixelUnpackParam(const GlFunctions& gl, GlEnum pname);
    ~PixelUnpackParam();
    void Set(GlInt value);

   private:
    const GlFunctions& gl_;
    GlEnum pname_;
    GlInt saved_ = 0;
  };

  class ScopedFramebufferSrgb {
   public:
    explicit ScopedFramebufferSrgb(const GlFunctions& gl);
    ~ScopedFramebufferSrgb();
    void EnsureEnabled();

   private:
    const GlFunctions& gl_;
    bool restore_disabled_ = false;
  };

  // Retained privately without a public accessor so callers inside a scope
  // cannot bypass tracked state mutations with raw `GlFunctions` calls.
  const GlFunctions& gl_;

  // Member declaration order determines reverse-order destruction:
  // - `element_array_buffer_` is declared before `vao_` so `vao_` is restored
  //   first (binding `GL_ELEMENT_ARRAY_BUFFER` mutates the active VAO).
  // - `uniform_buffer_` is declared before `uniform_buffer_slot_0_` so the
  //   generic `GL_UNIFORM_BUFFER` binding is restored after `glBindBufferBase`
  //   / `glBindBufferRange` (which also overwrites the generic binding).
  Program program_;
  BufferBinding element_array_buffer_;
  Vao vao_;
  BufferBinding array_buffer_;
  BufferBinding uniform_buffer_;
  UniformBufferSlot uniform_buffer_slot_0_;
  BufferBinding pixel_unpack_buffer_;
  TextureUnits texture_units_;

  BlendState blend_;
  Capability stencil_enabled_;
  ClearStencil clear_stencil_;
  StencilFace stencil_front_;
  StencilFace stencil_back_;

  Capability depth_enabled_;
  DepthMask depth_mask_;
  Capability cull_enabled_;
  ColorMask color_mask_;

  PixelUnpackParam unpack_alignment_;
  PixelUnpackParam unpack_row_length_;
  PixelUnpackParam unpack_skip_rows_;
  PixelUnpackParam unpack_skip_pixels_;
  ScopedFramebufferSrgb framebuffer_srgb_;
};

}  // namespace ink::rendering::opengl_internal

#endif  // INK_RENDERING_OPENGL_SCOPED_GL_STATE_H_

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

#include "ink/rendering/opengl/scoped_gl_state.h"

#include <cstdint>

#include "absl/log/absl_check.h"
#include "ink/rendering/opengl/gl_functions.h"

namespace ink::rendering::opengl_internal {

ScopedGlState::Capability::Capability(const GlFunctions& gl, GlEnum cap)
    : gl_(gl), cap_(cap), saved_(gl_.is_enabled(cap_)) {}

ScopedGlState::Capability::~Capability() { SetEnabled(saved_ != kGlFalse); }

void ScopedGlState::Capability::SetEnabled(bool enabled) {
  if (enabled) {
    gl_.enable(cap_);
  } else {
    gl_.disable(cap_);
  }
}

ScopedGlState::Program::Program(const GlFunctions& gl) : gl_(gl) {
  gl_.get_integerv(kGlCurrentProgram, &saved_);
}

ScopedGlState::Program::~Program() {
  gl_.use_program(static_cast<GlUint>(saved_));
}

void ScopedGlState::Program::Use(GlUint program) { gl_.use_program(program); }

ScopedGlState::Vao::Vao(const GlFunctions& gl) : gl_(gl) {
  gl_.get_integerv(kGlVertexArrayBinding, &saved_);
}

ScopedGlState::Vao::~Vao() {
  gl_.bind_vertex_array(static_cast<GlUint>(saved_));
}

void ScopedGlState::Vao::Bind(GlUint vao) { gl_.bind_vertex_array(vao); }

ScopedGlState::BufferBinding::BufferBinding(const GlFunctions& gl,
                                            GlEnum target, GlEnum binding_pname)
    : gl_(gl), target_(target) {
  gl_.get_integerv(binding_pname, &saved_);
}

ScopedGlState::BufferBinding::~BufferBinding() {
  gl_.bind_buffer(target_, static_cast<GlUint>(saved_));
}

void ScopedGlState::BufferBinding::Bind(GlUint buffer) {
  gl_.bind_buffer(target_, buffer);
}

ScopedGlState::UniformBufferSlot::UniformBufferSlot(const GlFunctions& gl,
                                                    GlUint index)
    : gl_(gl), index_(index) {
  gl_.get_integeri_v(kGlUniformBufferBinding, index_, &saved_buffer_);
  gl_.get_integer64i_v(kGlUniformBufferStart, index_, &saved_start_);
  gl_.get_integer64i_v(kGlUniformBufferSize, index_, &saved_size_);
}

ScopedGlState::UniformBufferSlot::~UniformBufferSlot() {
  if (saved_buffer_ != 0 && saved_size_ > 0) {
    gl_.bind_buffer_range(kGlUniformBuffer, index_,
                          static_cast<GlUint>(saved_buffer_),
                          static_cast<GlIntptr>(saved_start_),
                          static_cast<GlSizeiptr>(saved_size_));
  } else {
    gl_.bind_buffer_base(kGlUniformBuffer, index_,
                         static_cast<GlUint>(saved_buffer_));
  }
}

void ScopedGlState::UniformBufferSlot::BindBase(GlUint buffer) {
  gl_.bind_buffer_base(kGlUniformBuffer, index_, buffer);
}

ScopedGlState::TextureUnits::TextureUnits(const GlFunctions& gl) : gl_(gl) {
  gl_.get_integerv(kGlActiveTexture, &saved_active_texture_);
  for (uint32_t i = 0; i < kSavedTextureUnitCount; ++i) {
    gl_.active_texture(kGlTexture0 + i);
    gl_.get_integerv(kGlTextureBinding2D, &saved_textures_[i]);
    gl_.get_integerv(kGlSamplerBinding, &saved_samplers_[i]);
  }
  gl_.active_texture(static_cast<GlEnum>(saved_active_texture_));
}

ScopedGlState::TextureUnits::~TextureUnits() {
  for (uint32_t i = 0; i < kSavedTextureUnitCount; ++i) {
    gl_.active_texture(kGlTexture0 + i);
    gl_.bind_texture(kGlTexture2D, static_cast<GlUint>(saved_textures_[i]));
    gl_.bind_sampler(i, static_cast<GlUint>(saved_samplers_[i]));
  }
  gl_.active_texture(static_cast<GlEnum>(saved_active_texture_));
}

void ScopedGlState::TextureUnits::BindTexture(uint32_t unit, GlUint texture) {
  ABSL_CHECK_LT(unit, kSavedTextureUnitCount);
  gl_.active_texture(kGlTexture0 + unit);
  gl_.bind_texture(kGlTexture2D, texture);
}

void ScopedGlState::TextureUnits::BindTextureAndSampler(uint32_t unit,
                                                        GlUint texture,
                                                        GlUint sampler) {
  BindTexture(unit, texture);
  gl_.bind_sampler(unit, sampler);
}

ScopedGlState::BlendState::BlendState(const GlFunctions& gl)
    : gl_(gl), enabled_(gl, kGlBlend) {
  gl_.get_integerv(kGlBlendSrcRgb, &src_rgb_);
  gl_.get_integerv(kGlBlendDstRgb, &dst_rgb_);
  gl_.get_integerv(kGlBlendSrcAlpha, &src_alpha_);
  gl_.get_integerv(kGlBlendDstAlpha, &dst_alpha_);
  gl_.get_integerv(kGlBlendEquationRgb, &eq_rgb_);
  gl_.get_integerv(kGlBlendEquationAlpha, &eq_alpha_);
}

ScopedGlState::BlendState::~BlendState() {
  gl_.blend_equation_separate(static_cast<GlEnum>(eq_rgb_),
                              static_cast<GlEnum>(eq_alpha_));
  gl_.blend_func_separate(
      static_cast<GlEnum>(src_rgb_), static_cast<GlEnum>(dst_rgb_),
      static_cast<GlEnum>(src_alpha_), static_cast<GlEnum>(dst_alpha_));
}

void ScopedGlState::BlendState::SetEnabled(bool enabled) {
  enabled_.SetEnabled(enabled);
}

void ScopedGlState::BlendState::SetEquationSeparate(GlEnum mode_rgb,
                                                    GlEnum mode_alpha) {
  gl_.blend_equation_separate(mode_rgb, mode_alpha);
}

void ScopedGlState::BlendState::SetFuncSeparate(GlEnum src_rgb, GlEnum dst_rgb,
                                                GlEnum src_alpha,
                                                GlEnum dst_alpha) {
  gl_.blend_func_separate(src_rgb, dst_rgb, src_alpha, dst_alpha);
}

ScopedGlState::StencilFace::StencilFace(const GlFunctions& gl, GlEnum face)
    : gl_(gl), face_(face) {
  const bool is_front = (face_ == kGlFront);
  gl_.get_integerv(is_front ? kGlStencilFunc : kGlStencilBackFunc, &func_);
  gl_.get_integerv(is_front ? kGlStencilRef : kGlStencilBackRef, &ref_);
  gl_.get_integerv(is_front ? kGlStencilValueMask : kGlStencilBackValueMask,
                   &value_mask_);
  gl_.get_integerv(is_front ? kGlStencilFail : kGlStencilBackFail, &fail_);
  gl_.get_integerv(
      is_front ? kGlStencilPassDepthFail : kGlStencilBackPassDepthFail,
      &zfail_);
  gl_.get_integerv(
      is_front ? kGlStencilPassDepthPass : kGlStencilBackPassDepthPass,
      &zpass_);
  gl_.get_integerv(is_front ? kGlStencilWritemask : kGlStencilBackWritemask,
                   &writemask_);
}

ScopedGlState::StencilFace::~StencilFace() {
  gl_.stencil_func_separate(face_, static_cast<GlEnum>(func_), ref_,
                            static_cast<GlUint>(value_mask_));
  gl_.stencil_op_separate(face_, static_cast<GlEnum>(fail_),
                          static_cast<GlEnum>(zfail_),
                          static_cast<GlEnum>(zpass_));
  gl_.stencil_mask_separate(face_, static_cast<GlUint>(writemask_));
}

void ScopedGlState::StencilFace::SetFunc(GlEnum func, GlInt ref, GlUint mask) {
  gl_.stencil_func_separate(face_, func, ref, mask);
}

void ScopedGlState::StencilFace::SetOp(GlEnum fail, GlEnum zfail,
                                       GlEnum zpass) {
  gl_.stencil_op_separate(face_, fail, zfail, zpass);
}

void ScopedGlState::StencilFace::SetWriteMask(GlUint mask) {
  gl_.stencil_mask_separate(face_, mask);
}

ScopedGlState::ClearStencil::ClearStencil(const GlFunctions& gl) : gl_(gl) {
  gl_.get_integerv(kGlStencilClearValue, &saved_);
}

ScopedGlState::ClearStencil::~ClearStencil() { gl_.clear_stencil(saved_); }

void ScopedGlState::ClearStencil::Set(GlInt clear_value) {
  gl_.clear_stencil(clear_value);
}

ScopedGlState::DepthMask::DepthMask(const GlFunctions& gl) : gl_(gl) {
  gl_.get_booleanv(kGlDepthWritemask, &saved_);
}

ScopedGlState::DepthMask::~DepthMask() { gl_.depth_mask(saved_); }

void ScopedGlState::DepthMask::Set(GlBoolean flag) { gl_.depth_mask(flag); }

ScopedGlState::ColorMask::ColorMask(const GlFunctions& gl) : gl_(gl) {
  gl_.get_booleanv(kGlColorWritemask, saved_.data());
}

ScopedGlState::ColorMask::~ColorMask() {
  gl_.color_mask(saved_[0], saved_[1], saved_[2], saved_[3]);
}

void ScopedGlState::ColorMask::Set(GlBoolean r, GlBoolean g, GlBoolean b,
                                   GlBoolean a) {
  gl_.color_mask(r, g, b, a);
}

ScopedGlState::PixelUnpackParam::PixelUnpackParam(const GlFunctions& gl,
                                                  GlEnum pname)
    : gl_(gl), pname_(pname) {
  gl_.get_integerv(pname_, &saved_);
}

ScopedGlState::PixelUnpackParam::~PixelUnpackParam() {
  gl_.pixel_storei(pname_, saved_);
}

void ScopedGlState::PixelUnpackParam::Set(GlInt value) {
  gl_.pixel_storei(pname_, value);
}

ScopedGlState::ScopedGlState(const GlFunctions& gl)
    : program_(gl),
      element_array_buffer_(gl, kGlElementArrayBuffer,
                            kGlElementArrayBufferBinding),
      vao_(gl),
      array_buffer_(gl, kGlArrayBuffer, kGlArrayBufferBinding),
      uniform_buffer_(gl, kGlUniformBuffer, kGlUniformBufferBinding),
      uniform_buffer_slot_0_(gl, 0),
      pixel_unpack_buffer_(gl, kGlPixelUnpackBuffer,
                           kGlPixelUnpackBufferBinding),
      texture_units_(gl),
      blend_(gl),
      stencil_enabled_(gl, kGlStencilTest),
      clear_stencil_(gl),
      stencil_front_(gl, kGlFront),
      stencil_back_(gl, kGlBack),
      depth_enabled_(gl, kGlDepthTest),
      depth_mask_(gl),
      cull_enabled_(gl, kGlCullFace),
      color_mask_(gl),
      unpack_alignment_(gl, kGlUnpackAlignment),
      unpack_row_length_(gl, kGlUnpackRowLength),
      unpack_skip_rows_(gl, kGlUnpackSkipRows),
      unpack_skip_pixels_(gl, kGlUnpackSkipPixels) {}

void ScopedGlState::UseProgram(GlUint program) { program_.Use(program); }

void ScopedGlState::BindVertexArray(GlUint vao) { vao_.Bind(vao); }

void ScopedGlState::BindArrayBuffer(GlUint buffer) {
  array_buffer_.Bind(buffer);
}

void ScopedGlState::BindElementArrayBuffer(GlUint buffer) {
  element_array_buffer_.Bind(buffer);
}

void ScopedGlState::BindUniformBuffer(GlUint buffer) {
  uniform_buffer_.Bind(buffer);
}

void ScopedGlState::BindUniformBufferBase0(GlUint buffer) {
  uniform_buffer_slot_0_.BindBase(buffer);
}

void ScopedGlState::BindTexture(uint32_t unit, GlUint texture) {
  texture_units_.BindTexture(unit, texture);
}

void ScopedGlState::BindTextureAndSampler(uint32_t unit, GlUint texture,
                                          GlUint sampler) {
  texture_units_.BindTextureAndSampler(unit, texture, sampler);
}

void ScopedGlState::SetBlendEnabled(bool enabled) {
  blend_.SetEnabled(enabled);
}

void ScopedGlState::SetBlendEquationSeparate(GlEnum mode_rgb,
                                             GlEnum mode_alpha) {
  blend_.SetEquationSeparate(mode_rgb, mode_alpha);
}

void ScopedGlState::SetBlendFuncSeparate(GlEnum src_rgb, GlEnum dst_rgb,
                                         GlEnum src_alpha, GlEnum dst_alpha) {
  blend_.SetFuncSeparate(src_rgb, dst_rgb, src_alpha, dst_alpha);
}

void ScopedGlState::SetStencilEnabled(bool enabled) {
  stencil_enabled_.SetEnabled(enabled);
}

void ScopedGlState::SetClearStencil(GlInt clear_value) {
  clear_stencil_.Set(clear_value);
}

void ScopedGlState::SetStencilFunc(GlEnum func, GlInt ref, GlUint mask) {
  stencil_front_.SetFunc(func, ref, mask);
  stencil_back_.SetFunc(func, ref, mask);
}

void ScopedGlState::SetStencilOp(GlEnum fail, GlEnum zfail, GlEnum zpass) {
  stencil_front_.SetOp(fail, zfail, zpass);
  stencil_back_.SetOp(fail, zfail, zpass);
}

void ScopedGlState::SetStencilWriteMask(GlUint mask) {
  stencil_front_.SetWriteMask(mask);
  stencil_back_.SetWriteMask(mask);
}

void ScopedGlState::SetDepthEnabled(bool enabled) {
  depth_enabled_.SetEnabled(enabled);
}

void ScopedGlState::SetDepthMask(GlBoolean flag) { depth_mask_.Set(flag); }

void ScopedGlState::SetCullFaceEnabled(bool enabled) {
  cull_enabled_.SetEnabled(enabled);
}

void ScopedGlState::SetColorMask(GlBoolean r, GlBoolean g, GlBoolean b,
                                 GlBoolean a) {
  color_mask_.Set(r, g, b, a);
}

void ScopedGlState::ResetPixelUnpackForUpload() {
  pixel_unpack_buffer_.Bind(0);
  unpack_alignment_.Set(1);
  unpack_row_length_.Set(0);
  unpack_skip_rows_.Set(0);
  unpack_skip_pixels_.Set(0);
}

}  // namespace ink::rendering::opengl_internal

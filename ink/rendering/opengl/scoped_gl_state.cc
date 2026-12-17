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

#include <cstddef>
#include <cstdint>
#include <string>

#include "absl/log/absl_check.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/types/span.h"
#include "ink/rendering/opengl/gl_functions.h"

namespace ink::rendering::opengl_internal {
namespace {

// Desktop OpenGL 4.3+ constants not in OpenGL ES 3.0.
constexpr GlEnum kGlFrontLeft = 0x0400;
constexpr GlEnum kGlBackLeft = 0x0402;
constexpr GlEnum kGlDoublebuffer = 0x0C32;
constexpr GlEnum kGlFramebufferSrgb = 0x8DB9;

absl::StatusOr<GlUint> CompileShader(const GlFunctions& gl, GlEnum type,
                                     const char* source) {
  GlUint shader = gl.create_shader(type);
  if (shader == 0) {
    return absl::InternalError("glCreateShader returned 0.");
  }
  gl.shader_source(shader, 1, &source, nullptr);
  gl.compile_shader(shader);
  GlInt compiled = 0;
  gl.get_shaderiv(shader, kGlCompileStatus, &compiled);
  if (compiled == 0) {
    GlInt log_len = 0;
    gl.get_shaderiv(shader, kGlInfoLogLength, &log_len);
    std::string log(log_len > 0 ? static_cast<size_t>(log_len) : 0, '\0');
    if (log_len > 0) {
      gl.get_shader_info_log(shader, log_len, nullptr, log.data());
    }
    gl.delete_shader(shader);
    return absl::InternalError(
        absl::StrCat("Failed to compile GLSL ES 3.00 shader: ", log));
  }
  return shader;
}

}  // namespace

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

ScopedGlState::ScopedFramebufferSrgb::ScopedFramebufferSrgb(
    const GlFunctions& gl)
    : gl_(gl) {}

ScopedGlState::ScopedFramebufferSrgb::~ScopedFramebufferSrgb() {
  if (restore_disabled_) {
    gl_.disable(kGlFramebufferSrgb);
  }
}

void ScopedGlState::ScopedFramebufferSrgb::EnsureEnabled() {
  if (!restore_disabled_ && gl_.is_enabled(kGlFramebufferSrgb) == kGlFalse) {
    gl_.enable(kGlFramebufferSrgb);
    restore_disabled_ = true;
  }
}

ScopedGlState::ScopedGlState(const GlFunctions& gl)
    : gl_(gl),
      program_(gl),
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
      unpack_skip_pixels_(gl, kGlUnpackSkipPixels),
      framebuffer_srgb_(gl) {}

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

absl::StatusOr<GlUint> ScopedGlState::CreateShaderProgram(
    const char* vertex_source, const char* fragment_source) {
  ABSL_ASSIGN_OR_RETURN(GlUint vert,
                        CompileShader(gl_, kGlVertexShader, vertex_source));
  absl::StatusOr<GlUint> frag =
      CompileShader(gl_, kGlFragmentShader, fragment_source);
  if (!frag.ok()) {
    gl_.delete_shader(vert);
    return frag.status();
  }

  GlUint program = gl_.create_program();
  if (program == 0) {
    gl_.delete_shader(vert);
    gl_.delete_shader(*frag);
    return absl::InternalError("glCreateProgram returned 0.");
  }
  gl_.attach_shader(program, vert);
  gl_.attach_shader(program, *frag);
  gl_.link_program(program);
  gl_.delete_shader(vert);
  gl_.delete_shader(*frag);

  GlInt linked = 0;
  gl_.get_programiv(program, kGlLinkStatus, &linked);
  if (linked == 0) {
    GlInt log_len = 0;
    gl_.get_programiv(program, kGlInfoLogLength, &log_len);
    std::string log(log_len > 0 ? static_cast<size_t>(log_len) : 0, '\0');
    if (log_len > 0) {
      gl_.get_program_info_log(program, log_len, nullptr, log.data());
    }
    gl_.delete_program(program);
    return absl::InternalError(
        absl::StrCat("Failed to link GLSL ES 3.00 program: ", log));
  }
  return program;
}

void ScopedGlState::DeleteProgram(GlUint program) {
  if (program != 0) {
    gl_.delete_program(program);
  }
}

absl::Status ScopedGlState::BindUniformBlock(GlUint program,
                                             const char* block_name,
                                             GlUint binding_point) {
  GlUint block_index = gl_.get_uniform_block_index(program, block_name);
  if (block_index == kGlInvalidIndex) {
    return absl::InternalError(absl::StrCat(
        "GLSL ES 3.00 program is missing uniform block: ", block_name));
  }
  gl_.uniform_block_binding(program, block_index, binding_point);
  return absl::OkStatus();
}

void ScopedGlState::SetProgramUniform1i(GlUint program,
                                        const char* uniform_name, GlInt value) {
  UseProgram(program);
  GlInt loc = gl_.get_uniform_location(program, uniform_name);
  if (loc >= 0) {
    gl_.uniform1i(loc, value);
  }
}

GlUint ScopedGlState::GenVertexArray() {
  GlUint vao = 0;
  gl_.gen_vertex_arrays(1, &vao);
  return vao;
}

GlUint ScopedGlState::GenBuffer() {
  GlUint buffer = 0;
  gl_.gen_buffers(1, &buffer);
  return buffer;
}

void ScopedGlState::DeleteVertexArrays(absl::Span<const GlUint> vaos) {
  if (!vaos.empty()) {
    gl_.delete_vertex_arrays(static_cast<GlSizei>(vaos.size()), vaos.data());
  }
}

void ScopedGlState::DeleteBuffers(absl::Span<const GlUint> buffers) {
  if (!buffers.empty()) {
    gl_.delete_buffers(static_cast<GlSizei>(buffers.size()), buffers.data());
  }
}

void ScopedGlState::UploadArrayBuffer(GlUint buffer,
                                      absl::Span<const std::byte> data,
                                      GlEnum usage) {
  BindArrayBuffer(buffer);
  gl_.buffer_data(kGlArrayBuffer, static_cast<GlSizeiptr>(data.size()),
                  data.data(), usage);
}

void ScopedGlState::UploadElementArrayBuffer(GlUint buffer,
                                             absl::Span<const std::byte> data,
                                             GlEnum usage) {
  BindElementArrayBuffer(buffer);
  gl_.buffer_data(kGlElementArrayBuffer, static_cast<GlSizeiptr>(data.size()),
                  data.data(), usage);
}

void ScopedGlState::DisableVertexAttribArray(GlUint location) {
  gl_.disable_vertex_attrib_array(location);
}

void ScopedGlState::SetVertexAttribPointer(GlUint location, GlInt size,
                                           GlEnum type, GlBoolean normalized,
                                           GlSizei stride,
                                           uintptr_t byte_offset) {
  gl_.enable_vertex_attrib_array(location);
  gl_.vertex_attrib_pointer(location, size, type, normalized, stride,
                            reinterpret_cast<const void*>(byte_offset));
}

bool ScopedGlState::IsDesktopGl() const {
  const char* version_cstr =
      reinterpret_cast<const char*>(gl_.get_string(kGlVersion));
  return version_cstr != nullptr &&
         !absl::StartsWith(version_cstr, "OpenGL ES ");
}

void ScopedGlState::AllocateUniformBuffer(GlUint buffer, GlSizeiptr size,
                                          GlEnum usage) {
  BindUniformBuffer(buffer);
  gl_.buffer_data(kGlUniformBuffer, size, nullptr, usage);
}

void ScopedGlState::UpdateUniformBuffer(GlUint buffer, GlIntptr offset,
                                        GlSizeiptr size, const void* data) {
  BindUniformBuffer(buffer);
  gl_.buffer_sub_data(kGlUniformBuffer, offset, size, data);
}

GlUint ScopedGlState::GenTexture() {
  GlUint texture = 0;
  gl_.gen_textures(1, &texture);
  return texture;
}

void ScopedGlState::DeleteTextures(absl::Span<const GlUint> textures) {
  if (!textures.empty()) {
    gl_.delete_textures(static_cast<GlSizei>(textures.size()), textures.data());
  }
}

void ScopedGlState::UploadLinearSrgbRgba8Texture(uint32_t unit, GlUint texture,
                                                 GlSizei width, GlSizei height,
                                                 const uint8_t* pixels) {
  BindTexture(unit, texture);
  ResetPixelUnpackForUpload();
  gl_.tex_image_2d(kGlTexture2D, 0, static_cast<GlInt>(kGlSrgb8Alpha8), width,
                   height, 0, kGlRgba, kGlUnsignedByte, pixels);
  gl_.tex_parameteri(kGlTexture2D, kGlTextureMinFilter,
                     static_cast<GlInt>(kGlLinear));
  gl_.tex_parameteri(kGlTexture2D, kGlTextureMagFilter,
                     static_cast<GlInt>(kGlLinear));
}

GlUint ScopedGlState::CreateLinearSampler(GlInt wrap_s, GlInt wrap_t) {
  GlUint sampler = 0;
  gl_.gen_samplers(1, &sampler);
  if (sampler == 0) return 0;
  gl_.sampler_parameteri(sampler, kGlTextureMinFilter,
                         static_cast<GlInt>(kGlLinear));
  gl_.sampler_parameteri(sampler, kGlTextureMagFilter,
                         static_cast<GlInt>(kGlLinear));
  gl_.sampler_parameteri(sampler, kGlTextureWrapS, wrap_s);
  gl_.sampler_parameteri(sampler, kGlTextureWrapT, wrap_t);
  return sampler;
}

void ScopedGlState::DeleteSamplers(absl::Span<const GlUint> samplers) {
  if (!samplers.empty()) {
    gl_.delete_samplers(static_cast<GlSizei>(samplers.size()), samplers.data());
  }
}

bool ScopedGlState::IsDrawFramebufferSrgbEncoded(bool is_desktop_gl) const {
  GlInt fbo = 0;
  gl_.get_integerv(kGlDrawFramebufferBinding, &fbo);
  GlEnum attachment = kGlColorAttachment0;
  if (fbo == 0) {
    if (is_desktop_gl) {
      GlBoolean double_buffered = kGlFalse;
      gl_.get_booleanv(kGlDoublebuffer, &double_buffered);
      attachment = (double_buffered != kGlFalse) ? kGlBackLeft : kGlFrontLeft;
    } else {
      attachment = kGlBackBuffer;
    }
  }
  GlInt encoding = 0;
  gl_.get_framebuffer_attachment_parameteriv(
      kGlDrawFramebuffer, attachment, kGlFramebufferAttachmentColorEncoding,
      &encoding);
  // Only query/clear GL error when the driver failed to write `encoding` (both
  // `kGlSrgb` and `kGlLinear` are non-zero), avoiding swallowing or
  // misclassifying due to a pre-existing host GL error.
  if (encoding == 0) {
    (void)gl_.get_error();
    return false;
  }
  return encoding == static_cast<GlInt>(kGlSrgb);
}

void ScopedGlState::EnsureDesktopFramebufferSrgbEnabled() {
  framebuffer_srgb_.EnsureEnabled();
}

void ScopedGlState::ClearStencilBuffer(GlInt clear_value) {
  SetStencilWriteMask(0xFF);
  SetClearStencil(clear_value);
  gl_.clear(kGlStencilBufferBit);
}

void ScopedGlState::DrawTriangles(GlUint vao, GlSizei index_count,
                                  GlEnum index_type) {
  BindVertexArray(vao);
  gl_.draw_elements(kGlTriangles, index_count, index_type, nullptr);
}

}  // namespace ink::rendering::opengl_internal

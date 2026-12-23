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

#ifndef INK_RENDERING_OPENGL_GL_FUNCTIONS_H_
#define INK_RENDERING_OPENGL_GL_FUNCTIONS_H_

#include <cstddef>
#include <cstdint>

#include "absl/base/nullability.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"

namespace ink::rendering::opengl {

// Callback signature for resolving OpenGL ES 3.0 entry points by name
// (matching `eglGetProcAddress` / `wglGetProcAddress` / `glXGetProcAddress`).
using GlGetProcAddressFn = void* absl_nullable (*)(const char* absl_nonnull);

}  // namespace ink::rendering::opengl

namespace ink::rendering::opengl_internal {

// Khronos OpenGL ES 3.0 ABI types (defined locally so the renderer compiles on
// hosts without system GLES3 headers and never collides with user GL headers).
using GlEnum = uint32_t;
using GlBoolean = uint8_t;
using GlBitfield = uint32_t;
using GlInt = int32_t;
using GlInt64 = int64_t;
using GlSizei = int32_t;
using GlUbyte = uint8_t;
using GlUint = uint32_t;
using GlFloat = float;
using GlChar = char;
using GlIntptr = std::ptrdiff_t;
using GlSizeiptr = std::ptrdiff_t;

// OpenGL ES 3.0 constants (Khronos GLES2/gl2.h & GLES3/gl3.h).
inline constexpr GlBoolean kGlFalse = 0;
inline constexpr GlBoolean kGlTrue = 1;

inline constexpr GlEnum kGlNoError = 0x0000;
inline constexpr GlEnum kGlZero = 0x0000;
inline constexpr GlEnum kGlOne = 0x0001;
inline constexpr GlEnum kGlOneMinusSrcAlpha = 0x0303;

inline constexpr GlEnum kGlTriangles = 0x0004;
inline constexpr GlEnum kGlEqual = 0x0202;
inline constexpr GlEnum kGlAlways = 0x0207;
inline constexpr GlEnum kGlKeep = 0x1E00;
inline constexpr GlEnum kGlIncr = 0x1E02;

inline constexpr GlBitfield kGlStencilBufferBit = 0x00000400;

inline constexpr GlEnum kGlCullFace = 0x0B44;
inline constexpr GlEnum kGlDepthTest = 0x0B71;
inline constexpr GlEnum kGlDepthWritemask = 0x0B72;
inline constexpr GlEnum kGlStencilTest = 0x0B90;
inline constexpr GlEnum kGlStencilClearValue = 0x0B91;
inline constexpr GlEnum kGlStencilFunc = 0x0B92;
inline constexpr GlEnum kGlStencilValueMask = 0x0B93;
inline constexpr GlEnum kGlStencilFail = 0x0B94;
inline constexpr GlEnum kGlStencilPassDepthFail = 0x0B95;
inline constexpr GlEnum kGlStencilPassDepthPass = 0x0B96;
inline constexpr GlEnum kGlStencilRef = 0x0B97;
inline constexpr GlEnum kGlStencilWritemask = 0x0B98;
inline constexpr GlEnum kGlBlend = 0x0BE2;
inline constexpr GlEnum kGlColorWritemask = 0x0C23;

inline constexpr GlEnum kGlUnpackAlignment = 0x0CF5;
inline constexpr GlEnum kGlUnpackRowLength = 0x0CF2;
inline constexpr GlEnum kGlUnpackSkipRows = 0x0CF3;
inline constexpr GlEnum kGlUnpackSkipPixels = 0x0CF4;

inline constexpr GlEnum kGlFront = 0x0404;
inline constexpr GlEnum kGlBack = 0x0405;
inline constexpr GlEnum kGlFrontAndBack = 0x0408;

inline constexpr GlEnum kGlUnsignedByte = 0x1401;
inline constexpr GlEnum kGlUnsignedShort = 0x1403;
inline constexpr GlEnum kGlUnsignedInt = 0x1405;
inline constexpr GlEnum kGlFloat = 0x1406;

inline constexpr GlEnum kGlRgba = 0x1908;
inline constexpr GlEnum kGlRgba8 = 0x8058;
inline constexpr GlEnum kGlSrgb8Alpha8 = 0x8C43;
inline constexpr GlEnum kGlSrgb = 0x8C40;
inline constexpr GlEnum kGlLinear = 0x2601;

inline constexpr GlEnum kGlTexture2D = 0x0DE1;
inline constexpr GlEnum kGlTextureMagFilter = 0x2800;
inline constexpr GlEnum kGlTextureMinFilter = 0x2801;
inline constexpr GlEnum kGlTextureWrapS = 0x2802;
inline constexpr GlEnum kGlTextureWrapT = 0x2803;
inline constexpr GlEnum kGlRepeat = 0x2901;
inline constexpr GlEnum kGlClampToEdge = 0x812F;
inline constexpr GlEnum kGlMirroredRepeat = 0x8370;

inline constexpr GlEnum kGlTexture0 = 0x84C0;
inline constexpr GlEnum kGlActiveTexture = 0x84E0;
inline constexpr GlEnum kGlTextureBinding2D = 0x8069;
inline constexpr GlEnum kGlSamplerBinding = 0x8919;

inline constexpr GlEnum kGlFuncAdd = 0x8006;
inline constexpr GlEnum kGlBlendEquationRgb = 0x8009;
inline constexpr GlEnum kGlBlendDstRgb = 0x80C8;
inline constexpr GlEnum kGlBlendSrcRgb = 0x80C9;
inline constexpr GlEnum kGlBlendDstAlpha = 0x80CA;
inline constexpr GlEnum kGlBlendSrcAlpha = 0x80CB;
inline constexpr GlEnum kGlBlendEquationAlpha = 0x883D;

inline constexpr GlEnum kGlStencilBackFunc = 0x8800;
inline constexpr GlEnum kGlStencilBackFail = 0x8801;
inline constexpr GlEnum kGlStencilBackPassDepthFail = 0x8802;
inline constexpr GlEnum kGlStencilBackPassDepthPass = 0x8803;
inline constexpr GlEnum kGlStencilBackRef = 0x8CA3;
inline constexpr GlEnum kGlStencilBackValueMask = 0x8CA4;
inline constexpr GlEnum kGlStencilBackWritemask = 0x8CA5;

inline constexpr GlEnum kGlArrayBuffer = 0x8892;
inline constexpr GlEnum kGlElementArrayBuffer = 0x8893;
inline constexpr GlEnum kGlArrayBufferBinding = 0x8894;
inline constexpr GlEnum kGlElementArrayBufferBinding = 0x8895;
inline constexpr GlEnum kGlStreamDraw = 0x88E0;
inline constexpr GlEnum kGlStaticDraw = 0x88E4;
inline constexpr GlEnum kGlDynamicDraw = 0x88E8;

inline constexpr GlEnum kGlUniformBuffer = 0x8A11;
inline constexpr GlEnum kGlUniformBufferBinding = 0x8A28;
inline constexpr GlEnum kGlUniformBufferStart = 0x8A29;
inline constexpr GlEnum kGlUniformBufferSize = 0x8A2A;
inline constexpr GlEnum kGlPixelUnpackBuffer = 0x88EC;
inline constexpr GlEnum kGlPixelUnpackBufferBinding = 0x88EF;
inline constexpr GlUint kGlInvalidIndex = 0xFFFFFFFFu;

inline constexpr GlEnum kGlVertexArrayBinding = 0x85B5;
inline constexpr GlEnum kGlCurrentProgram = 0x8B8D;
inline constexpr GlEnum kGlFragmentShader = 0x8B30;
inline constexpr GlEnum kGlVertexShader = 0x8B31;
inline constexpr GlEnum kGlCompileStatus = 0x8B81;
inline constexpr GlEnum kGlLinkStatus = 0x8B82;
inline constexpr GlEnum kGlInfoLogLength = 0x8B84;

inline constexpr GlEnum kGlVersion = 0x1F02;
inline constexpr GlEnum kGlExtensions = 0x1F03;
inline constexpr GlEnum kGlMajorVersion = 0x821B;
inline constexpr GlEnum kGlMinorVersion = 0x821C;

inline constexpr GlEnum kGlDrawFramebuffer = 0x8CA9;
inline constexpr GlEnum kGlDrawFramebufferBinding = 0x8CA6;
inline constexpr GlEnum kGlBackBuffer = 0x0405;
inline constexpr GlEnum kGlColorAttachment0 = 0x8CE0;
inline constexpr GlEnum kGlStencilAttachment = 0x8D20;
inline constexpr GlEnum kGlStencil = 0x1802;
inline constexpr GlEnum kGlFramebufferAttachmentColorEncoding = 0x8210;
inline constexpr GlEnum kGlFramebufferAttachmentObjectType = 0x8CD0;
inline constexpr GlEnum kGlNone = 0x0000;

// Runtime-loaded table of OpenGL ES 3.0 entry points used by `OpenGlRenderer`.
struct GlFunctions {
  // State / queries
  GlEnum (*absl_nullable get_error)() = nullptr;
  const GlUbyte* absl_nullable (*absl_nullable get_string)(GlEnum name) =
      nullptr;
  void (*absl_nullable get_integerv)(GlEnum pname,
                                     GlInt* absl_nonnull data) = nullptr;
  void (*absl_nullable get_integeri_v)(GlEnum target, GlUint index,
                                       GlInt* absl_nonnull data) = nullptr;
  void (*absl_nullable get_integer64i_v)(GlEnum target, GlUint index,
                                         GlInt64* absl_nonnull data) = nullptr;
  void (*absl_nullable get_booleanv)(GlEnum pname,
                                     GlBoolean* absl_nonnull data) = nullptr;
  GlBoolean (*absl_nullable is_enabled)(GlEnum cap) = nullptr;
  void (*absl_nullable enable)(GlEnum cap) = nullptr;
  void (*absl_nullable disable)(GlEnum cap) = nullptr;

  // Shaders & programs
  GlUint (*absl_nullable create_shader)(GlEnum type) = nullptr;
  void (*absl_nullable shader_source)(
      GlUint shader, GlSizei count,
      const GlChar* absl_nonnull const* absl_nonnull string,
      const GlInt* absl_nullable length) = nullptr;
  void (*absl_nullable compile_shader)(GlUint shader) = nullptr;
  void (*absl_nullable get_shaderiv)(GlUint shader, GlEnum pname,
                                     GlInt* absl_nonnull params) = nullptr;
  void (*absl_nullable get_shader_info_log)(
      GlUint shader, GlSizei buf_size, GlSizei* absl_nullable length,
      GlChar* absl_nonnull info_log) = nullptr;
  void (*absl_nullable delete_shader)(GlUint shader) = nullptr;
  GlUint (*absl_nullable create_program)() = nullptr;
  void (*absl_nullable attach_shader)(GlUint program, GlUint shader) = nullptr;
  void (*absl_nullable link_program)(GlUint program) = nullptr;
  void (*absl_nullable get_programiv)(GlUint program, GlEnum pname,
                                      GlInt* absl_nonnull params) = nullptr;
  void (*absl_nullable get_program_info_log)(
      GlUint program, GlSizei buf_size, GlSizei* absl_nullable length,
      GlChar* absl_nonnull info_log) = nullptr;
  void (*absl_nullable delete_program)(GlUint program) = nullptr;
  void (*absl_nullable use_program)(GlUint program) = nullptr;
  GlInt (*absl_nullable get_uniform_location)(
      GlUint program, const GlChar* absl_nonnull name) = nullptr;
  void (*absl_nullable uniform1i)(GlInt location, GlInt v0) = nullptr;
  GlUint (*absl_nullable get_uniform_block_index)(
      GlUint program, const GlChar* absl_nonnull uniform_block_name) = nullptr;
  void (*absl_nullable uniform_block_binding)(
      GlUint program, GlUint uniform_block_index,
      GlUint uniform_block_binding) = nullptr;

  // Buffers & VAOs
  void (*absl_nullable gen_buffers)(GlSizei n,
                                    GlUint* absl_nonnull buffers) = nullptr;
  void (*absl_nullable delete_buffers)(
      GlSizei n, const GlUint* absl_nonnull buffers) = nullptr;
  void (*absl_nullable bind_buffer)(GlEnum target, GlUint buffer) = nullptr;
  void (*absl_nullable buffer_data)(GlEnum target, GlSizeiptr size,
                                    const void* absl_nullable data,
                                    GlEnum usage) = nullptr;
  void (*absl_nullable buffer_sub_data)(
      GlEnum target, GlIntptr offset, GlSizeiptr size,
      const void* absl_nonnull data) = nullptr;
  void (*absl_nullable bind_buffer_base)(GlEnum target, GlUint index,
                                         GlUint buffer) = nullptr;
  void (*absl_nullable bind_buffer_range)(GlEnum target, GlUint index,
                                          GlUint buffer, GlIntptr offset,
                                          GlSizeiptr size) = nullptr;
  void (*absl_nullable gen_vertex_arrays)(
      GlSizei n, GlUint* absl_nonnull arrays) = nullptr;
  void (*absl_nullable delete_vertex_arrays)(
      GlSizei n, const GlUint* absl_nonnull arrays) = nullptr;
  void (*absl_nullable bind_vertex_array)(GlUint array) = nullptr;
  void (*absl_nullable enable_vertex_attrib_array)(GlUint index) = nullptr;
  void (*absl_nullable disable_vertex_attrib_array)(GlUint index) = nullptr;
  void (*absl_nullable vertex_attrib_pointer)(
      GlUint index, GlInt size, GlEnum type, GlBoolean normalized,
      GlSizei stride, const void* absl_nullable pointer) = nullptr;
  void (*absl_nullable vertex_attrib4f)(GlUint index, GlFloat x, GlFloat y,
                                        GlFloat z, GlFloat w) = nullptr;

  // Textures & samplers
  void (*absl_nullable active_texture)(GlEnum texture) = nullptr;
  void (*absl_nullable gen_textures)(GlSizei n,
                                     GlUint* absl_nonnull textures) = nullptr;
  void (*absl_nullable delete_textures)(
      GlSizei n, const GlUint* absl_nonnull textures) = nullptr;
  void (*absl_nullable bind_texture)(GlEnum target, GlUint texture) = nullptr;
  void (*absl_nullable tex_image_2d)(
      GlEnum target, GlInt level, GlInt internalformat, GlSizei width,
      GlSizei height, GlInt border, GlEnum format, GlEnum type,
      const void* absl_nullable pixels) = nullptr;
  void (*absl_nullable tex_parameteri)(GlEnum target, GlEnum pname,
                                       GlInt param) = nullptr;
  void (*absl_nullable pixel_storei)(GlEnum pname, GlInt param) = nullptr;
  void (*absl_nullable gen_samplers)(GlSizei count,
                                     GlUint* absl_nonnull samplers) = nullptr;
  void (*absl_nullable delete_samplers)(
      GlSizei count, const GlUint* absl_nonnull samplers) = nullptr;
  void (*absl_nullable bind_sampler)(GlUint unit, GlUint sampler) = nullptr;
  void (*absl_nullable sampler_parameteri)(GlUint sampler, GlEnum pname,
                                           GlInt param) = nullptr;

  // Blend, stencil, depth, color mask, framebuffer
  void (*absl_nullable blend_func_separate)(GlEnum sfactor_rgb,
                                            GlEnum dfactor_rgb,
                                            GlEnum sfactor_alpha,
                                            GlEnum dfactor_alpha) = nullptr;
  void (*absl_nullable blend_equation_separate)(GlEnum mode_rgb,
                                                GlEnum mode_alpha) = nullptr;
  void (*absl_nullable stencil_func_separate)(GlEnum face, GlEnum func,
                                              GlInt ref, GlUint mask) = nullptr;
  void (*absl_nullable stencil_op_separate)(GlEnum face, GlEnum sfail,
                                            GlEnum dpfail,
                                            GlEnum dppass) = nullptr;
  void (*absl_nullable stencil_mask_separate)(GlEnum face,
                                              GlUint mask) = nullptr;
  void (*absl_nullable clear_stencil)(GlInt s) = nullptr;
  void (*absl_nullable clear)(GlBitfield mask) = nullptr;
  void (*absl_nullable depth_mask)(GlBoolean flag) = nullptr;
  void (*absl_nullable color_mask)(GlBoolean r, GlBoolean g, GlBoolean b,
                                   GlBoolean a) = nullptr;
  void (*absl_nullable get_framebuffer_attachment_parameteriv)(
      GlEnum target, GlEnum attachment, GlEnum pname,
      GlInt* absl_nonnull params) = nullptr;

  // Drawing
  void (*absl_nullable draw_elements)(GlEnum mode, GlSizei count, GlEnum type,
                                      const void* absl_nullable indices) =
      nullptr;
};

// Registers a fallback proc resolver used when `LoadGlFunctions(nullptr)` is
// called (for example, `OSMesaGetProcAddress` in headless JVM/C++ tests where
// symbols are linked with hidden visibility). Pass `nullptr` to clear.
void SetDefaultGlProcResolverForTesting(
    absl_nullable opengl::GlGetProcAddressFn resolver);

// Populates `GlFunctions` using `get_proc_address` (if provided) and/or dynamic
// symbol lookup (`eglGetProcAddress`, `dlsym`). Returns
// `FailedPreconditionError` if any required OpenGL ES 3.0 entry point cannot be
// resolved.
absl::StatusOr<GlFunctions> LoadGlFunctions(
    absl_nullable opengl::GlGetProcAddressFn get_proc_address = nullptr);

// Validates that an OpenGL ES 3.0+ (or compatible Desktop OpenGL 4.3+) context
// is current and reports a valid version.
absl::Status ValidateGlEs30Context(const GlFunctions& gl);

}  // namespace ink::rendering::opengl_internal

#endif  // INK_RENDERING_OPENGL_GL_FUNCTIONS_H_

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

#include "ink/rendering/opengl/gl_functions.h"

#include <atomic>
#include <cstddef>
#include <optional>

#if !defined(_WIN32)
#include <dlfcn.h>
#endif

#include "absl/base/nullability.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/strings/strip.h"

namespace ink::rendering::opengl_internal {
namespace {

using EglGetProcAddressFn = void* (*)(const char*);

std::atomic<opengl::GlGetProcAddressFn> g_test_default_gl_proc_resolver{
    nullptr};

struct GlVersion {
  int major = 0;
  int minor = 0;
};

// Resolves a GL symbol using platform dynamic lookup without creating a
// link-time dependency on any GL or EGL shared library.
void* DefaultResolveGlProc(const char* name) {
  if (opengl::GlGetProcAddressFn test_resolver =
          g_test_default_gl_proc_resolver.load(std::memory_order_acquire);
      test_resolver != nullptr) {
    if (void* sym = test_resolver(name); sym != nullptr) {
      return sym;
    }
  }
#if !defined(_WIN32)
  // 1. Prefer symbols already loaded in the process (e.g., app-linked GLES3 or
  //    ANGLE).
  if (void* sym = dlsym(RTLD_DEFAULT, name); sym != nullptr) {
    return sym;
  }

  // 2. Try `eglGetProcAddress` if EGL is already loaded in the process.
  static EglGetProcAddressFn egl_get_proc = []() -> EglGetProcAddressFn {
    if (void* sym = dlsym(RTLD_DEFAULT, "eglGetProcAddress"); sym != nullptr) {
      return reinterpret_cast<EglGetProcAddressFn>(sym);
    }
    constexpr const char* kEglLibs[] = {"libEGL.so", "libEGL.so.1"};
    for (const char* lib : kEglLibs) {
      void* handle = dlopen(lib, RTLD_LAZY | RTLD_LOCAL | RTLD_NOLOAD);
      if (handle != nullptr) {
        if (void* sym = dlsym(handle, "eglGetProcAddress"); sym != nullptr) {
          return reinterpret_cast<EglGetProcAddressFn>(sym);
        }
      }
    }
    return nullptr;
  }();
  if (egl_get_proc != nullptr) {
    if (void* sym = egl_get_proc(name); sym != nullptr) {
      return sym;
    }
  }

  // 3. Fallback to opening standard GLES 3 libraries dynamically.
  static void* gles_handle = []() -> void* {
#if defined(__APPLE__)
    constexpr const char* kGlesLibs[] = {
        "/System/Library/Frameworks/OpenGLES.framework/OpenGLES",
        "libGLESv2.dylib",
    };
#else
    constexpr const char* kGlesLibs[] = {
        "libGLESv3.so",
        "libGLESv2.so.2",
        "libGLESv2.so",
    };
#endif
    // First prefer already-loaded libraries (`RTLD_NOLOAD`).
    for (const char* lib : kGlesLibs) {
      if (void* h = dlopen(lib, RTLD_LAZY | RTLD_LOCAL | RTLD_NOLOAD);
          h != nullptr) {
        return h;
      }
    }
    for (const char* lib : kGlesLibs) {
      if (void* h = dlopen(lib, RTLD_LAZY | RTLD_LOCAL); h != nullptr) {
        return h;
      }
    }
    return nullptr;
  }();
  if (gles_handle != nullptr) {
    return dlsym(gles_handle, name);
  }
#endif
  return nullptr;
}

template <typename FnPtr>
absl::Status LoadProc(absl_nullable opengl::GlGetProcAddressFn custom_loader,
                      const char* name, FnPtr* out) {
  void* ptr = nullptr;
  if (custom_loader != nullptr) {
    ptr = custom_loader(name);
  } else {
    ptr = DefaultResolveGlProc(name);
  }
  if (ptr == nullptr) {
    return absl::FailedPreconditionError(
        absl::StrCat("Failed to load required OpenGL ES 3.0 function: ", name));
  }
  *out = reinterpret_cast<FnPtr>(ptr);
  return absl::OkStatus();
}

// Parses `<major>.<minor>` from the beginning of `version_suffix`.
std::optional<GlVersion> ParseMajorMinor(absl::string_view version_suffix) {
  size_t major_end = 0;
  while (major_end < version_suffix.size() &&
         absl::ascii_isdigit(version_suffix[major_end])) {
    ++major_end;
  }
  int major = 0;
  if (major_end == 0 ||
      !absl::SimpleAtoi(version_suffix.substr(0, major_end), &major)) {
    return std::nullopt;
  }
  if (major_end >= version_suffix.size() || version_suffix[major_end] != '.') {
    return std::nullopt;
  }
  size_t minor_start = major_end + 1;
  size_t minor_end = minor_start;
  while (minor_end < version_suffix.size() &&
         absl::ascii_isdigit(version_suffix[minor_end])) {
    ++minor_end;
  }
  int minor = 0;
  if (minor_end == minor_start ||
      !absl::SimpleAtoi(
          version_suffix.substr(minor_start, minor_end - minor_start),
          &minor)) {
    return std::nullopt;
  }
  return GlVersion{.major = major, .minor = minor};
}

}  // namespace

void SetDefaultGlProcResolverForTesting(
    absl_nullable opengl::GlGetProcAddressFn resolver) {
  g_test_default_gl_proc_resolver.store(resolver, std::memory_order_release);
}

absl::StatusOr<GlFunctions> LoadGlFunctions(
    absl_nullable opengl::GlGetProcAddressFn get_proc_address) {
  GlFunctions gl;

#define INK_LOAD_GL_PROC(field, symbol)                                   \
  do {                                                                    \
    absl::Status status = LoadProc(get_proc_address, #symbol, &gl.field); \
    if (!status.ok()) return status;                                      \
  } while (false)

  INK_LOAD_GL_PROC(get_error, glGetError);
  INK_LOAD_GL_PROC(get_string, glGetString);
  INK_LOAD_GL_PROC(get_integerv, glGetIntegerv);
  INK_LOAD_GL_PROC(get_integeri_v, glGetIntegeri_v);
  INK_LOAD_GL_PROC(get_integer64i_v, glGetInteger64i_v);
  INK_LOAD_GL_PROC(get_booleanv, glGetBooleanv);
  INK_LOAD_GL_PROC(is_enabled, glIsEnabled);
  INK_LOAD_GL_PROC(enable, glEnable);
  INK_LOAD_GL_PROC(disable, glDisable);

  INK_LOAD_GL_PROC(create_shader, glCreateShader);
  INK_LOAD_GL_PROC(shader_source, glShaderSource);
  INK_LOAD_GL_PROC(compile_shader, glCompileShader);
  INK_LOAD_GL_PROC(get_shaderiv, glGetShaderiv);
  INK_LOAD_GL_PROC(get_shader_info_log, glGetShaderInfoLog);
  INK_LOAD_GL_PROC(delete_shader, glDeleteShader);
  INK_LOAD_GL_PROC(create_program, glCreateProgram);
  INK_LOAD_GL_PROC(attach_shader, glAttachShader);
  INK_LOAD_GL_PROC(link_program, glLinkProgram);
  INK_LOAD_GL_PROC(get_programiv, glGetProgramiv);
  INK_LOAD_GL_PROC(get_program_info_log, glGetProgramInfoLog);
  INK_LOAD_GL_PROC(delete_program, glDeleteProgram);
  INK_LOAD_GL_PROC(use_program, glUseProgram);
  INK_LOAD_GL_PROC(get_uniform_location, glGetUniformLocation);
  INK_LOAD_GL_PROC(uniform1i, glUniform1i);
  INK_LOAD_GL_PROC(get_uniform_block_index, glGetUniformBlockIndex);
  INK_LOAD_GL_PROC(uniform_block_binding, glUniformBlockBinding);

  INK_LOAD_GL_PROC(gen_buffers, glGenBuffers);
  INK_LOAD_GL_PROC(delete_buffers, glDeleteBuffers);
  INK_LOAD_GL_PROC(bind_buffer, glBindBuffer);
  INK_LOAD_GL_PROC(buffer_data, glBufferData);
  INK_LOAD_GL_PROC(buffer_sub_data, glBufferSubData);
  INK_LOAD_GL_PROC(bind_buffer_base, glBindBufferBase);
  INK_LOAD_GL_PROC(bind_buffer_range, glBindBufferRange);
  INK_LOAD_GL_PROC(gen_vertex_arrays, glGenVertexArrays);
  INK_LOAD_GL_PROC(delete_vertex_arrays, glDeleteVertexArrays);
  INK_LOAD_GL_PROC(bind_vertex_array, glBindVertexArray);
  INK_LOAD_GL_PROC(enable_vertex_attrib_array, glEnableVertexAttribArray);
  INK_LOAD_GL_PROC(disable_vertex_attrib_array, glDisableVertexAttribArray);
  INK_LOAD_GL_PROC(vertex_attrib_pointer, glVertexAttribPointer);
  INK_LOAD_GL_PROC(vertex_attrib4f, glVertexAttrib4f);

  INK_LOAD_GL_PROC(active_texture, glActiveTexture);
  INK_LOAD_GL_PROC(gen_textures, glGenTextures);
  INK_LOAD_GL_PROC(delete_textures, glDeleteTextures);
  INK_LOAD_GL_PROC(bind_texture, glBindTexture);
  INK_LOAD_GL_PROC(tex_image_2d, glTexImage2D);
  INK_LOAD_GL_PROC(tex_parameteri, glTexParameteri);
  INK_LOAD_GL_PROC(pixel_storei, glPixelStorei);
  INK_LOAD_GL_PROC(gen_samplers, glGenSamplers);
  INK_LOAD_GL_PROC(delete_samplers, glDeleteSamplers);
  INK_LOAD_GL_PROC(bind_sampler, glBindSampler);
  INK_LOAD_GL_PROC(sampler_parameteri, glSamplerParameteri);

  INK_LOAD_GL_PROC(blend_func_separate, glBlendFuncSeparate);
  INK_LOAD_GL_PROC(blend_equation_separate, glBlendEquationSeparate);
  INK_LOAD_GL_PROC(stencil_func_separate, glStencilFuncSeparate);
  INK_LOAD_GL_PROC(stencil_op_separate, glStencilOpSeparate);
  INK_LOAD_GL_PROC(stencil_mask_separate, glStencilMaskSeparate);
  INK_LOAD_GL_PROC(clear_stencil, glClearStencil);
  INK_LOAD_GL_PROC(clear, glClear);
  INK_LOAD_GL_PROC(depth_mask, glDepthMask);
  INK_LOAD_GL_PROC(color_mask, glColorMask);
  INK_LOAD_GL_PROC(get_framebuffer_attachment_parameteriv,
                   glGetFramebufferAttachmentParameteriv);

  INK_LOAD_GL_PROC(draw_elements, glDrawElements);

#undef INK_LOAD_GL_PROC

  return gl;
}

absl::Status ValidateGlEs30Context(const GlFunctions& gl) {
  if (gl.get_string == nullptr) {
    return absl::FailedPreconditionError("GL functions are not loaded.");
  }
  const GlUbyte* version_cstr = gl.get_string(kGlVersion);
  if (version_cstr == nullptr) {
    return absl::FailedPreconditionError(
        "No current OpenGL ES context (glGetString(GL_VERSION) returned "
        "null).");
  }
  absl::string_view full_version(reinterpret_cast<const char*>(version_cstr));
  if (full_version.empty()) {
    return absl::FailedPreconditionError(
        "No current OpenGL ES context (empty GL_VERSION string).");
  }

  absl::string_view suffix = full_version;
  if (absl::ConsumePrefix(&suffix, "OpenGL ES ")) {
    // Some implementations return a static GL_VERSION string even when no
    // context is current, while returning nullptr from
    // glGetString(GL_EXTENSIONS) unless a context is bound.
    if (gl.get_string(kGlExtensions) == nullptr) {
      return absl::FailedPreconditionError(
          "No current OpenGL ES context (glGetString(GL_EXTENSIONS) returned "
          "null).");
    }
    std::optional<GlVersion> version = ParseMajorMinor(suffix);
    if (!version.has_value()) {
      return absl::FailedPreconditionError(absl::StrCat(
          "Unrecognized OpenGL ES version string: ", full_version));
    }
    if (version->major < 3) {
      return absl::FailedPreconditionError(absl::StrCat(
          "OpenGL ES 3.0 or higher is required; found: ", full_version));
    }
    return absl::OkStatus();
  }

  // Also accept Desktop OpenGL 4.3+ (where GL_ARB_ES3_compatibility for
  // GLSL ES 3.00 is core, and deprecated glGetString(GL_EXTENSIONS) returns
  // nullptr in core profiles).
  std::optional<GlVersion> version = ParseMajorMinor(full_version);
  if (version.has_value() &&
      (version->major > 4 || (version->major == 4 && version->minor >= 3))) {
    return absl::OkStatus();
  }
  return absl::FailedPreconditionError(absl::StrCat(
      "OpenGL ES 3.0 or Desktop OpenGL 4.3+ is required; unsupported "
      "GL_VERSION: ",
      full_version));
}

}  // namespace ink::rendering::opengl_internal

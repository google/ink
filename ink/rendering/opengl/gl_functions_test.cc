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

#include <cstring>
#include <string>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "ink/rendering/opengl/embedded_shaders.h"

namespace ink::rendering::opengl_internal {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::StatusIs;
using ::testing::HasSubstr;
using ::testing::Not;

void DummyGlFunction() {}

void* StubGetProcAllPresent(const char* /*name*/) {
  return reinterpret_cast<void*>(&DummyGlFunction);
}

void* StubGetProcMissingOne(const char* name) {
  if (std::strcmp(name, "glGenVertexArrays") == 0) {
    return nullptr;
  }
  return reinterpret_cast<void*>(&DummyGlFunction);
}

const char* g_stub_version = nullptr;
const char* g_stub_extensions = "";

const GlUbyte* StubGetString(GlEnum name) {
  if (name == kGlVersion) {
    return reinterpret_cast<const GlUbyte*>(g_stub_version);
  }
  if (name == kGlExtensions) {
    return reinterpret_cast<const GlUbyte*>(g_stub_extensions);
  }
  return nullptr;
}

TEST(GlFunctionsTest, LoadAllSucceedsWithCustomLoader) {
  absl::StatusOr<GlFunctions> gl = LoadGlFunctions(&StubGetProcAllPresent);
  ASSERT_THAT(gl, IsOk());
  EXPECT_NE(gl->get_error, nullptr);
  EXPECT_NE(gl->get_integer64i_v, nullptr);
  EXPECT_NE(gl->bind_buffer_range, nullptr);
  EXPECT_NE(gl->get_uniform_block_index, nullptr);
  EXPECT_NE(gl->uniform_block_binding, nullptr);
  EXPECT_NE(gl->gen_vertex_arrays, nullptr);
  EXPECT_NE(gl->draw_elements, nullptr);
}

TEST(GlFunctionsTest, LoadAllSucceedsWithDefaultTestResolver) {
  SetDefaultGlProcResolverForTesting(&StubGetProcAllPresent);
  absl::StatusOr<GlFunctions> gl =
      LoadGlFunctions(/*get_proc_address=*/nullptr);
  SetDefaultGlProcResolverForTesting(nullptr);
  ASSERT_THAT(gl, IsOk());
  EXPECT_NE(gl->get_error, nullptr);
  EXPECT_NE(gl->draw_elements, nullptr);
}

TEST(GlFunctionsTest, LoadFailsWhenRequiredSymbolMissing) {
  absl::StatusOr<GlFunctions> gl = LoadGlFunctions(&StubGetProcMissingOne);
  EXPECT_THAT(gl, StatusIs(absl::StatusCode::kFailedPrecondition,
                           HasSubstr("glGenVertexArrays")));
}

TEST(GlFunctionsTest, ValidateGlEs30ContextAcceptsEs30AndHigher) {
  GlFunctions gl;
  gl.get_string = &StubGetString;
  g_stub_extensions = "";

  g_stub_version = "OpenGL ES 3.0 SwiftShader 4.1.0";
  EXPECT_THAT(ValidateGlEs30Context(gl), IsOk());

  g_stub_version = "OpenGL ES 3.1 V@0530.0";
  EXPECT_THAT(ValidateGlEs30Context(gl), IsOk());

  g_stub_version = "OpenGL ES 3.2 NVIDIA 535.0";
  EXPECT_THAT(ValidateGlEs30Context(gl), IsOk());

  g_stub_version = "OpenGL ES 4.0 Future";
  EXPECT_THAT(ValidateGlEs30Context(gl), IsOk());
}

TEST(GlFunctionsTest, ValidateGlEs30ContextAcceptsDesktopGl43AndHigher) {
  GlFunctions gl;
  gl.get_string = &StubGetString;
  // Core desktop GL profiles return nullptr for deprecated GL_EXTENSIONS.
  g_stub_extensions = nullptr;

  g_stub_version = "4.3.0";
  EXPECT_THAT(ValidateGlEs30Context(gl), IsOk());

  g_stub_version = "4.3 (Core Profile) Mesa 24.0.0";
  EXPECT_THAT(ValidateGlEs30Context(gl), IsOk());

  g_stub_version = "4.5.0";
  EXPECT_THAT(ValidateGlEs30Context(gl), IsOk());

  g_stub_version = "5.0.0";
  EXPECT_THAT(ValidateGlEs30Context(gl), IsOk());

  g_stub_extensions = "";
}

TEST(GlFunctionsTest, ValidateGlEs30ContextRejectsMissingOrUnsupportedVersion) {
  GlFunctions uninitialized_gl;
  EXPECT_THAT(ValidateGlEs30Context(uninitialized_gl),
              StatusIs(absl::StatusCode::kFailedPrecondition));

  GlFunctions gl;
  gl.get_string = &StubGetString;
  g_stub_extensions = "";

  g_stub_version = nullptr;
  EXPECT_THAT(ValidateGlEs30Context(gl),
              StatusIs(absl::StatusCode::kFailedPrecondition));

  g_stub_version = "";
  EXPECT_THAT(ValidateGlEs30Context(gl),
              StatusIs(absl::StatusCode::kFailedPrecondition));

  g_stub_version = "OpenGL ES foo";
  EXPECT_THAT(ValidateGlEs30Context(gl),
              StatusIs(absl::StatusCode::kFailedPrecondition));

  g_stub_version = "OpenGL ES 2.0 ANGLE";
  EXPECT_THAT(ValidateGlEs30Context(gl),
              StatusIs(absl::StatusCode::kFailedPrecondition));

  g_stub_version = "OpenGL ES 3.0 SwiftShader 4.1.0";
  g_stub_extensions = nullptr;
  EXPECT_THAT(ValidateGlEs30Context(gl),
              StatusIs(absl::StatusCode::kFailedPrecondition));
  g_stub_extensions = "";

  g_stub_version = "OpenGL ES-CM 1.1";
  EXPECT_THAT(ValidateGlEs30Context(gl),
              StatusIs(absl::StatusCode::kFailedPrecondition));

  g_stub_version = "4.2.0";
  EXPECT_THAT(ValidateGlEs30Context(gl),
              StatusIs(absl::StatusCode::kFailedPrecondition));

  g_stub_version = "OpenGL ES 99999999999999999999.0";
  EXPECT_THAT(ValidateGlEs30Context(gl),
              StatusIs(absl::StatusCode::kFailedPrecondition));

  g_stub_version = "OpenGL ES 3.99999999999999999999";
  EXPECT_THAT(ValidateGlEs30Context(gl),
              StatusIs(absl::StatusCode::kFailedPrecondition));
}

TEST(EmbeddedShadersTest, ShadersAreValidGlslEs300HeadersWithoutSsbos) {
  std::string vert(kGlslVertexShaderSource);
  std::string frag(kGlslFragmentShaderSource);

  EXPECT_TRUE(vert.starts_with("#version 300 es\n"));
  EXPECT_TRUE(frag.starts_with("#version 300 es\n"));
  EXPECT_THAT(vert, Not(HasSubstr("std430")));
  EXPECT_THAT(vert, Not(HasSubstr("layout(binding")));
  EXPECT_THAT(frag, Not(HasSubstr("layout(binding")));
  EXPECT_THAT(vert, HasSubstr("layout(std140) uniform Uniforms_block_0Vertex"));
  EXPECT_THAT(frag,
              HasSubstr("layout(std140) uniform Uniforms_block_0Fragment"));
  EXPECT_THAT(frag,
              HasSubstr("uniform highp sampler2D _group_0_binding_2_fs;"));
}

}  // namespace
}  // namespace ink::rendering::opengl_internal

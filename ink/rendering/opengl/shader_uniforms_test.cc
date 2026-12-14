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

#include "ink/rendering/opengl/shader_uniforms.h"

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "ink/brush/brush_paint.h"
#include "ink/rendering/opengl/gl_functions.h"

namespace ink::rendering::opengl_internal {
namespace {

using ::testing::Lt;

TEST(ShaderUniformsTest, WrapModeMappingCoversAllModes) {
  EXPECT_EQ(WrapModeIndex(BrushPaint::TextureWrap::kRepeat), 0u);
  EXPECT_EQ(WrapModeIndex(BrushPaint::TextureWrap::kMirror), 1u);
  EXPECT_EQ(WrapModeIndex(BrushPaint::TextureWrap::kClamp), 2u);
  EXPECT_THAT(WrapModeIndex(BrushPaint::TextureWrap::kClamp),
              Lt(kWrapModeCount));

  EXPECT_EQ(WrapModeToGl(BrushPaint::TextureWrap::kRepeat),
            static_cast<GlInt>(kGlRepeat));
  EXPECT_EQ(WrapModeToGl(BrushPaint::TextureWrap::kMirror),
            static_cast<GlInt>(kGlMirroredRepeat));
  EXPECT_EQ(WrapModeToGl(BrushPaint::TextureWrap::kClamp),
            static_cast<GlInt>(kGlClampToEdge));
}

}  // namespace
}  // namespace ink::rendering::opengl_internal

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

#include "ink/rendering/opengl/opengl_texture_store.h"

#include <optional>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/strings/string_view.h"

namespace ink::rendering::opengl {
namespace {

using ::testing::ElementsAre;

TEST(OpenGlTextureStoreTest, ReturnsNulloptWhenEmptyOrMissing) {
  OpenGlTextureStore store;
  EXPECT_EQ(store.GetTexture("missing"), std::nullopt);
}

TEST(OpenGlTextureStoreTest, SetTextureIdAndOverwrite) {
  OpenGlTextureStore store;
  store.SetTextureId("tex-a", 42);
  std::optional<OpenGlTextureData> result = store.GetTexture("tex-a");
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->gl_texture_id, 42);

  store.SetTextureId("tex-a", 99);
  result = store.GetTexture("tex-a");
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->gl_texture_id, 99);
}

TEST(OpenGlTextureStoreTest, SetTextureDataStoresPixelsAndMetadata) {
  OpenGlTextureStore store;
  store.SetTextureData("tex-pixels", OpenGlTextureData{
                                         .width = 1,
                                         .height = 1,
                                         .rgba8_pixels = {10, 20, 30, 200},
                                         .is_premultiplied = true,
                                     });

  std::optional<OpenGlTextureData> result = store.GetTexture("tex-pixels");
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->gl_texture_id, 0);
  EXPECT_EQ(result->width, 1);
  EXPECT_EQ(result->height, 1);
  EXPECT_THAT(result->rgba8_pixels, ElementsAre(10, 20, 30, 200));
  EXPECT_TRUE(result->is_premultiplied);
}

TEST(OpenGlTextureStoreTest, FallsBackToProviderAndAllowsExplicitOverride) {
  OpenGlTextureStore store(
      [](absl::string_view id) -> std::optional<OpenGlTextureData> {
        if (id == "lazy") {
          return OpenGlTextureData{.gl_texture_id = 7};
        }
        return std::nullopt;
      });

  std::optional<OpenGlTextureData> lazy = store.GetTexture("lazy");
  ASSERT_TRUE(lazy.has_value());
  EXPECT_EQ(lazy->gl_texture_id, 7);
  EXPECT_EQ(store.GetTexture("other"), std::nullopt);

  // Explicitly registered entry takes precedence over provider.
  store.SetTextureId("lazy", 123);
  lazy = store.GetTexture("lazy");
  ASSERT_TRUE(lazy.has_value());
  EXPECT_EQ(lazy->gl_texture_id, 123);
}

}  // namespace
}  // namespace ink::rendering::opengl

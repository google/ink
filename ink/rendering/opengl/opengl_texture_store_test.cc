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

#include <cstdint>
#include <optional>
#include <vector>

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

TEST(PremultiplySrgbRgba8Test, TransparentZeroesRgbAndOpaquePreservesExact) {
  std::vector<uint8_t> pixels = {
      200, 100, 50, 0,    // Fully transparent -> all zeroes
      200, 100, 50, 255,  // Fully opaque -> exact bytes preserved
  };
  EXPECT_THAT(opengl_internal::PremultiplySrgbRgba8(pixels),
              ElementsAre(0, 0, 0, 0, 200, 100, 50, 255));
}

TEST(PremultiplySrgbRgba8Test, PremultipliesInLinearSpaceNotSrgbSpace) {
  // Straight white (sRGB 255 => linear 1.0) at ~50% alpha (128 / 255 = 0.50196)
  // produces linear 0.50196, which re-encodes to sRGB ~188 (whereas naive
  // sRGB-space premultiplication would produce 128).
  std::vector<uint8_t> pixels = {255, 255, 255, 128};
  std::vector<uint8_t> premul = opengl_internal::PremultiplySrgbRgba8(pixels);
  ASSERT_EQ(premul.size(), 4);
  EXPECT_EQ(premul[0], 188);
  EXPECT_EQ(premul[1], 188);
  EXPECT_EQ(premul[2], 188);
  EXPECT_EQ(premul[3], 128);
}

TEST(PremultiplySrgbRgba8Test, HandlesDarkLowLinearBranch) {
  // Low sRGB values fall on the linear-slope segment (<= 0.04045).
  std::vector<uint8_t> pixels = {8, 128, 0, 128};
  std::vector<uint8_t> premul = opengl_internal::PremultiplySrgbRgba8(pixels);
  ASSERT_EQ(premul.size(), 4);
  EXPECT_EQ(premul[0], 4);
  // sRGB 128 -> linear ~0.21586; * (128/255) = ~0.10835 -> sRGB ~92.74 -> 93.
  EXPECT_EQ(premul[1], 93);
  EXPECT_EQ(premul[2], 0);
  EXPECT_EQ(premul[3], 128);
}

}  // namespace
}  // namespace ink::rendering::opengl

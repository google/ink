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

#include "ink/rendering/common/tiling_texture_transform.h"

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "ink/brush/brush_paint.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/point.h"
#include "ink/geometry/type_matchers.h"

namespace ink::rendering {
namespace {

TEST(TilingTextureTransformTest, StrokeSpaceOriginAndStrokeCoordinates) {
  BrushPaint::TilingTexture tiling{
      .origin = BrushPaint::TextureOrigin::kStrokeSpaceOrigin,
      .size_unit = BrushPaint::TextureSizeUnit::kStrokeCoordinates,
      .size = {4.0f, 8.0f},
      .offset = {0.25f, -0.5f},
  };

  AffineTransform transform = ComputeTilingStrokeToUvTransform(
      tiling, /*brush_size=*/10.0f, /*first_input_pos=*/{12.0f, 34.0f},
      /*last_input_pos=*/{56.0f, 78.0f});

  EXPECT_THAT(
      transform,
      AffineTransformNear(
          AffineTransform(0.25f, 0.0f, -0.25f, 0.0f, 0.125f, 0.5f), 1e-5f));
  EXPECT_THAT(transform.Apply(Point{2.0f, 4.0f}),
              PointNear(Point{0.25f, 1.0f}, 1e-5f));
}

TEST(TilingTextureTransformTest, FirstStrokeInputAndBrushSizeUnits) {
  BrushPaint::TilingTexture tiling{
      .origin = BrushPaint::TextureOrigin::kFirstStrokeInput,
      .size_unit = BrushPaint::TextureSizeUnit::kBrushSize,
      .size = {2.0f, 4.0f},
  };

  AffineTransform transform = ComputeTilingStrokeToUvTransform(
      tiling, /*brush_size=*/5.0f, /*first_input_pos=*/{10.0f, 20.0f},
      /*last_input_pos=*/{99.0f, 99.0f});

  EXPECT_THAT(transform.Apply(Point{10.0f, 20.0f}),
              PointNear(Point{0.0f, 0.0f}, 1e-5f));
  EXPECT_THAT(transform.Apply(Point{20.0f, 40.0f}),
              PointNear(Point{1.0f, 1.0f}, 1e-5f));
}

TEST(TilingTextureTransformTest, LastStrokeInputWithRotationAndOffset) {
  BrushPaint::TilingTexture tiling{
      .origin = BrushPaint::TextureOrigin::kLastStrokeInput,
      .size_unit = BrushPaint::TextureSizeUnit::kStrokeCoordinates,
      .size = {4.0f, 2.0f},
      .offset = {0.1f, 0.2f},
      .rotation = kHalfTurn / 2.0f,
  };

  AffineTransform transform = ComputeTilingStrokeToUvTransform(
      tiling, /*brush_size=*/8.0f, /*first_input_pos=*/{1.0f, 2.0f},
      /*last_input_pos=*/{10.0f, 20.0f});

  // Inverse of T(last) * S(4, 2) * T(0.5, 0.5) * R(pi/2) * T(-0.5, -0.5) *
  // T(0.1, 0.2). At stroke point (12, 21), scaled offset from last input is
  // the pivot (0.5, 0.5), which is fixed under rotation.
  EXPECT_THAT(transform.Apply(Point{12.0f, 21.0f}),
              PointNear(Point{0.4f, 0.3f}, 1e-5f));
  // Scaled offset (1.0, 0.5) rotates by -pi/2 around (0.5, 0.5) to (0.5, 0.0).
  EXPECT_THAT(transform.Apply(Point{14.0f, 21.0f}),
              PointNear(Point{0.4f, -0.2f}, 1e-5f));
}

TEST(TilingTextureTransformTest, ZeroEffectiveScaleReturnsZeroTransform) {
  const AffineTransform zero(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
  BrushPaint::TilingTexture zero_width{
      .size_unit = BrushPaint::TextureSizeUnit::kStrokeCoordinates,
      .size = {0.0f, 4.0f},
  };
  BrushPaint::TilingTexture zero_height{
      .size_unit = BrushPaint::TextureSizeUnit::kStrokeCoordinates,
      .size = {4.0f, 0.0f},
  };
  BrushPaint::TilingTexture brush_sized{
      .size_unit = BrushPaint::TextureSizeUnit::kBrushSize,
      .size = {2.0f, 2.0f},
  };

  EXPECT_THAT(ComputeTilingStrokeToUvTransform(zero_width, 5.0f, {1.0f, 2.0f},
                                               {3.0f, 4.0f}),
              AffineTransformEq(zero));
  EXPECT_THAT(ComputeTilingStrokeToUvTransform(zero_height, 5.0f, {1.0f, 2.0f},
                                               {3.0f, 4.0f}),
              AffineTransformEq(zero));
  EXPECT_THAT(ComputeTilingStrokeToUvTransform(brush_sized, 0.0f, {1.0f, 2.0f},
                                               {3.0f, 4.0f}),
              AffineTransformEq(zero));
}

}  // namespace
}  // namespace ink::rendering

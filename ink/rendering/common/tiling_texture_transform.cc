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

#include <cmath>

#include "ink/brush/brush_paint.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/point.h"
#include "ink/geometry/vec.h"

namespace ink::rendering {

AffineTransform ComputeTilingStrokeToUvTransform(
    const BrushPaint::TilingTexture& tiling, float brush_size,
    Point first_input_pos, Point last_input_pos) {
  Vec origin_offset = {0.0f, 0.0f};
  switch (tiling.origin) {
    case BrushPaint::TextureOrigin::kStrokeSpaceOrigin:
      break;
    case BrushPaint::TextureOrigin::kFirstStrokeInput:
      origin_offset = -first_input_pos.Offset();
      break;
    case BrushPaint::TextureOrigin::kLastStrokeInput:
      origin_offset = -last_input_pos.Offset();
      break;
  }
  float size_unit_scale =
      tiling.size_unit == BrushPaint::TextureSizeUnit::kBrushSize ? brush_size
                                                                  : 1.0f;
  float scale_x = tiling.size.x * size_unit_scale;
  float scale_y = tiling.size.y * size_unit_scale;
  if (scale_x == 0.0f || scale_y == 0.0f) {
    return AffineTransform(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
  }
  // Invert the UV -> stroke transform:
  //   T(origin) * S(scale) * T(pivot) * R(rotation) * T(-pivot) * T(offset)
  // to map stroke coordinates to normalized texture UV coordinates:
  //   T(-offset) * T(pivot) * R(-rotation) * T(-pivot) * S(1 / scale) *
  //   T(-origin)
  float inv_scale_x = 1.0f / scale_x;
  float inv_scale_y = 1.0f / scale_y;
  float rotation_radians = tiling.rotation.ValueInRadians();
  float s = std::sin(rotation_radians);
  float c = std::cos(rotation_radians);
  float shifted_x = origin_offset.x * inv_scale_x - 0.5f;
  float shifted_y = origin_offset.y * inv_scale_y - 0.5f;
  return AffineTransform(
      /*m00=*/c * inv_scale_x,
      /*m10=*/s * inv_scale_y,
      /*m20=*/c * shifted_x + s * shifted_y + 0.5f - tiling.offset.x,
      /*m01=*/-s * inv_scale_x,
      /*m11=*/c * inv_scale_y,
      /*m21=*/-s * shifted_x + c * shifted_y + 0.5f - tiling.offset.y);
}

}  // namespace ink::rendering

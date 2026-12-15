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

#ifndef INK_RENDERING_COMMON_TILING_TEXTURE_TRANSFORM_H_
#define INK_RENDERING_COMMON_TILING_TEXTURE_TRANSFORM_H_

#include "ink/brush/brush_paint.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/point.h"

namespace ink::rendering {

// Computes the affine transform mapping stroke-space coordinates directly to
// normalized texture UV coordinates for a tiling texture layer.
//
// Returns the zero transform if the effective scale along either axis is zero.
AffineTransform ComputeTilingStrokeToUvTransform(
    const BrushPaint::TilingTexture& tiling, float brush_size,
    Point first_input_pos, Point last_input_pos);

}  // namespace ink::rendering

#endif  // INK_RENDERING_COMMON_TILING_TEXTURE_TRANSFORM_H_

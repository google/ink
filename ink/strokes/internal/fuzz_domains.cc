// Copyright 2025 Google LLC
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

#include "ink/strokes/internal/fuzz_domains.h"

#include "fuzztest/fuzztest.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/fuzz_domains.h"
#include "ink/geometry/rect.h"
#include "ink/geometry/vec.h"
#include "ink/strokes/internal/brush_tip_state.h"
#include "ink/strokes/internal/stroke_vertex.h"

namespace ink::strokes_internal {

fuzztest::Domain<BrushTipState> ValidBrushTipState() {
  return fuzztest::StructOf<BrushTipState>(
      /*position=*/ArbitraryPoint(),
      /*width=*/fuzztest::NonNegative<float>(),
      /*height=*/fuzztest::NonNegative<float>(),
      /*corner_rounding=*/fuzztest::InRange<float>(0, 1),
      /*rotation=*/AngleInRange(-kHalfTurn, kHalfTurn),
      /*slant=*/AngleInRange(-kQuarterTurn, kQuarterTurn),
      /*pinch=*/fuzztest::InRange<float>(0, 1),
      /*paint_animation_progress_offset=*/fuzztest::InRange<float>(0, 1),
      /*hue_offset_in_full_turns=*/fuzztest::InRange<float>(0, 1),
      /*chroma_multiplier=*/fuzztest::InRange<float>(0, 2),
      /*lightness_offset=*/fuzztest::InRange<float>(-1, 1),
      /*opacity_multiplier=*/fuzztest::InRange<float>(0, 2));
}

fuzztest::Domain<StrokeVertex::NonPositionAttributes>
ValidNonPositionAttributes() {
  auto unit = fuzztest::InRange(-1.f, 1.f);
  auto vec = fuzztest::StructOf<Vec>(fuzztest::InRange(-1e18f, 1e18f),
                                     fuzztest::InRange(-1e18f, 1e18f));
  auto label = fuzztest::ElementOf({StrokeVertex::kExteriorLeftLabel,
                                    StrokeVertex::kInteriorLabel,
                                    StrokeVertex::kExteriorRightLabel});
  return fuzztest::StructOf<StrokeVertex::NonPositionAttributes>(
      /*opacity_shift=*/unit, /*hcl_shift=*/fuzztest::ArrayOf<3>(unit),
      /*side_derivative=*/vec, /*side_label=*/label,
      /*forward_derivative=*/vec, /*forward_label=*/label,
      /*surface_uv=*/PointInRect(Rect::FromTwoPoints({0, 0}, {1, 1})),
      /*paint_animation_offset=*/fuzztest::InRange(0.f, 1.f));
}

}  // namespace ink::strokes_internal

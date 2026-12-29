// Copyright 2024 Google LLC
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

#ifndef INK_STROKES_INPUT_RECORDED_TEST_INPUTS_H_
#define INK_STROKES_INPUT_RECORDED_TEST_INPUTS_H_

#include <array>
#include <optional>
#include <utility>
#include <vector>

#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "ink/geometry/box.h"
#include "ink/strokes/input/stroke_input_batch.h"

namespace ink {

// The test inputs were recorded with the Stylus Showcase App. The inputs use
// pixels as stroke-space units. They have a typical scale of O(100) pixels, and
// typical durations of O(.1) seconds.
constexpr std::array<absl::string_view, 2> kSmallRecordedTestInputFiles = {
    "spring_shape.binarypb",
    "straight_line.binarypb",
};

// A longer list than `kSmallRecordedTestInputFiles` that also includes some
// much larger/longer strokes, some of them multiple MB in size.
constexpr std::array<absl::string_view, 4> kAllRecordedTestInputFiles = {
    "spring_shape.binarypb",
    "straight_line.binarypb",
    "very_long.binarypb",
    "extremely_long.binarypb",
};

// Pairs of (target, mask) recorded test input files in a shared coordinate
// space for subtraction/split benchmarks.
constexpr std::array<std::pair<absl::string_view, absl::string_view>, 1>
    kRecordedSubtractionTestInputFiles = {{
        {"cursive_hello.binarypb", "squiggle.binarypb"},
    }};

// The typical brush epsilon used by Stylus Showcase to render the inputs.
constexpr float kTestBrushEpsilon = 0.1;

// Returns incremental inputs loaded from the given `IncrementalStrokeInputs`
// binary proto test file, rescaled to fit to `bounds` if provided. Each
// incremental input consists of a a pair of real and predicted
// `StrokeInputBatch`.
absl::StatusOr<std::vector<std::pair<StrokeInputBatch, StrokeInputBatch>>>
LoadIncrementalStrokeInputs(absl::string_view filename,
                            std::optional<Box> bounds = std::nullopt);

// Returns a complete `StrokeInputBatch` loaded from the given
// `IncrementalStrokeInputs` binary proto test file, obtained by coalescing the
// incremental real inputs and rescaled to fit to `bounds` if provided.
absl::StatusOr<StrokeInputBatch> LoadCompleteStrokeInputs(
    absl::string_view filename, std::optional<Box> bounds = std::nullopt);
}  // namespace ink

#endif  // INK_STROKES_INPUT_RECORDED_TEST_INPUTS_H_

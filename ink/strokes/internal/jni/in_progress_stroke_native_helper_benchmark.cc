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

#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "benchmark/benchmark.h"
#include "absl/log/absl_check.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_format.h"
#include "absl/strings/string_view.h"
#include "ink/brush/brush.h"
#include "ink/brush/stock_brushes.h"
#include "ink/color/color.h"
#include "ink/strokes/in_progress_stroke.h"
#include "ink/strokes/input/recorded_test_inputs.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/internal/jni/in_progress_stroke_native_helper.h"
#include "ink/types/duration.h"

namespace ink::native {
namespace {

using ::ink::native::internal::PartitionedCoatIndices;
using ::ink::native::internal::UpdatePartitionedCoatIndices;

struct StrokeInputCase {
  absl::string_view label;
  std::optional<absl::string_view> filename;
};

constexpr float kBrushSize = 8.0f;

constexpr std::array<StrokeInputCase, 4> kStrokeInputCases = {{
    {.label = "single_point", .filename = std::nullopt},
    {.label = "straight_line.binarypb", .filename = "straight_line.binarypb"},
    {.label = "spring_shape.binarypb", .filename = "spring_shape.binarypb"},
    {.label = "very_long.binarypb", .filename = "very_long.binarypb"},
}};

std::vector<uint32_t> MakeTriangleStripIndices(uint32_t triangle_count) {
  std::vector<uint32_t> indices;
  indices.reserve(triangle_count * 3);
  for (uint32_t t = 0; t < triangle_count; ++t) {
    indices.push_back(t);
    indices.push_back(t + 1);
    indices.push_back(t + 2);
  }
  return indices;
}

std::vector<std::pair<StrokeInputBatch, StrokeInputBatch>> LoadIncrementalCase(
    const StrokeInputCase& input_case) {
  if (!input_case.filename.has_value()) {
    StrokeInputBatch single_point;
    ABSL_CHECK_OK(single_point.Append(StrokeInput{
        .tool_type = StrokeInput::ToolType::kStylus,
        .position = {0.0f, 0.0f},
        .elapsed_time = Duration32::Zero(),
    }));
    return {{std::move(single_point), StrokeInputBatch()}};
  }
  absl::StatusOr<std::vector<std::pair<StrokeInputBatch, StrokeInputBatch>>>
      inputs = LoadIncrementalStrokeInputs(*input_case.filename);
  ABSL_CHECK_OK(inputs);
  return *std::move(inputs);
}

void RunWrapperIncrementalStroke(
    InProgressStrokeWrapper& wrapper, const Brush& brush,
    const std::vector<std::pair<StrokeInputBatch, StrokeInputBatch>>& inputs) {
  wrapper.Start(brush, /*noise_seed=*/0, /*base_animation_phase=*/0.0f);
  for (const auto& [real, predicted] : inputs) {
    ABSL_CHECK_OK(wrapper.Stroke().EnqueueInputs(real, predicted));
    if (!real.IsEmpty()) {
      ABSL_CHECK_OK(wrapper.UpdateShape(real.Last().elapsed_time));
    }
    benchmark::DoNotOptimize(wrapper);
  }
  wrapper.Stroke().FinishInputs();
  ABSL_CHECK_OK(wrapper.UpdateShape(Duration32::Infinite()));
  benchmark::DoNotOptimize(wrapper);
}

void BM_UpdatePartitionedCoatIndices(benchmark::State& state) {
  const uint32_t triangle_count = static_cast<uint32_t>(state.range(0));
  const std::vector<uint32_t> indices =
      MakeTriangleStripIndices(triangle_count);
  PartitionedCoatIndices cache;
  // Warm once so timed iterations reuse capacity like InProgressStrokeWrapper.
  UpdatePartitionedCoatIndices(indices, cache);
  state.SetLabel(absl::StrFormat("triangles: %u, partitions: %zu",
                                 triangle_count, cache.partitions.size()));

  for (auto s : state) {
    UpdatePartitionedCoatIndices(indices, cache);
    benchmark::DoNotOptimize(cache.converted_index_buffer.data());
    benchmark::DoNotOptimize(cache.partitions.size());
  }
}
BENCHMARK(BM_UpdatePartitionedCoatIndices)
    ->Arg(10)
    ->Arg(1000)
    ->Arg(10000)
    ->Arg(80000);

void BM_InProgressStrokeWrapperUpdateShape(benchmark::State& state) {
  const StrokeInputCase& input_case = kStrokeInputCases[state.range(0)];
  absl::StatusOr<Brush> brush =
      Brush::Create(stock_brushes::Marker(stock_brushes::MarkerVersion::kV1),
                    Color::Black(), kBrushSize, kTestBrushEpsilon);
  ABSL_CHECK_OK(brush);
  const auto inputs = LoadIncrementalCase(input_case);
  InProgressStrokeWrapper wrapper;
  RunWrapperIncrementalStroke(wrapper, *brush, inputs);
  state.SetLabel(absl::StrFormat("stroke: %s, brush size: %f, brush: marker_1",
                                 input_case.label, kBrushSize));

  for (auto s : state) {
    RunWrapperIncrementalStroke(wrapper, *brush, inputs);
  }
}
BENCHMARK(BM_InProgressStrokeWrapperUpdateShape)
    ->DenseRange(0, kStrokeInputCases.size() - 1);

}  // namespace
}  // namespace ink::native

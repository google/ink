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

#include <array>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "benchmark/benchmark.h"
#include "absl/log/absl_check.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_format.h"
#include "absl/strings/string_view.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_family.h"
#include "ink/brush/stock_brushes.h"
#include "ink/brush/stock_brushes_test_params.h"
#include "ink/color/color.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/partitioned_mesh.h"
#include "ink/strokes/in_progress_stroke.h"
#include "ink/strokes/input/recorded_test_inputs.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/stroke.h"
#include "ink/types/duration.h"

namespace ink {
namespace {

using ::benchmark::internal::Benchmark;

Brush MakeBrush(const BrushFamily& family, float brush_size,
                float brush_epsilon) {
  absl::StatusOr<Brush> brush =
      Brush::Create(family, Color::Black(), brush_size, brush_epsilon);
  ABSL_CHECK_OK(brush);
  return *std::move(brush);
}

void BenchmarkTestCases(Benchmark* b) {
  int num_test_files = kSmallRecordedTestInputFiles.size();
  std::vector<stock_brushes::StockBrushesTestParam> stock_brushes_test_params =
      stock_brushes::GetParams();
  // TODO(b/374775850)) Add test cases for unique brushes that test individual
  // parts of the family structure.
  for (int test_file = 0; test_file < num_test_files; ++test_file) {
    for (int brush_size = 1; brush_size <= 32; brush_size *= 2) {
      for (size_t brush = 0; brush < stock_brushes_test_params.size();
           brush++) {
        b->Args({brush_size, test_file, static_cast<int>(brush)});
      }
    }
  }
}

void BM_Stroke(benchmark::State& state) {
  const float brush_size = state.range(0);
  const BrushFamily brush_family =
      stock_brushes::GetParams()[state.range(2)].second;
  auto brush = MakeBrush(brush_family, brush_size, kTestBrushEpsilon);

  absl::string_view test_inputs_name =
      kSmallRecordedTestInputFiles[state.range(1)];
  auto inputs = LoadCompleteStrokeInputs(test_inputs_name);
  ABSL_CHECK_OK(inputs);

  state.SetLabel(absl::StrFormat(
      "stroke: %s, brush size: %f, brush: %s", test_inputs_name, brush_size,
      stock_brushes::GetParams()[state.range(2)].first));

  for (auto s : state) {
    Stroke stroke(brush, *inputs);
    benchmark::DoNotOptimize(stroke);
  }
}
BENCHMARK(BM_Stroke)->Apply(BenchmarkTestCases);

void BM_InProgressStroke(benchmark::State& state) {
  const float brush_size = state.range(0);
  const BrushFamily brush_family =
      stock_brushes::GetParams()[state.range(2)].second;
  auto brush = MakeBrush(brush_family, brush_size, kTestBrushEpsilon);

  absl::string_view test_inputs_name =
      kSmallRecordedTestInputFiles[state.range(1)];
  auto inputs = LoadIncrementalStrokeInputs(test_inputs_name);
  ABSL_CHECK_OK(inputs);

  state.SetLabel(absl::StrFormat(
      "stroke: %s, brush size: %f, brush: %s", test_inputs_name, brush_size,
      stock_brushes::GetParams()[state.range(2)].first));

  for (auto s : state) {
    InProgressStroke stroke;
    stroke.Start(brush);
    for (const auto& [real, predicted] : *inputs) {
      ABSL_CHECK_OK(stroke.EnqueueInputs(real, predicted));
      if (!real.IsEmpty()) {
        ABSL_CHECK_OK(stroke.UpdateShape(real.Last().elapsed_time));
      }
      benchmark::DoNotOptimize(stroke);
    }
  }
}
BENCHMARK(BM_InProgressStroke)->Apply(BenchmarkTestCases);

struct ScaleInputCase {
  absl::string_view label;
  std::optional<absl::string_view> filename;
};

constexpr float kScaleBenchmarkBrushSize = 8.0f;

constexpr std::array<ScaleInputCase, 5> kScaleInputCases = {{
    {.label = "single_point", .filename = std::nullopt},
    {.label = "straight_line.binarypb", .filename = "straight_line.binarypb"},
    {.label = "spring_shape.binarypb", .filename = "spring_shape.binarypb"},
    {.label = "very_long.binarypb", .filename = "very_long.binarypb"},
    {.label = "extremely_long.binarypb", .filename = "extremely_long.binarypb"},
}};

// Incremental scale cases omit `extremely_long.binarypb` (~49k inputs) so the
// synchronous label-generation build step and nightly Borg runs stay bounded.
constexpr int kMaxIncrementalScaleInputIndex = 3;

StrokeInputBatch MakeSinglePointStrokeInputs() {
  StrokeInputBatch batch;
  ABSL_CHECK_OK(batch.Append(StrokeInput{
      .tool_type = StrokeInput::ToolType::kStylus,
      .position = {0.0f, 0.0f},
      .elapsed_time = Duration32::Zero(),
  }));
  return batch;
}

StrokeInputBatch LoadCompleteScaleInputs(const ScaleInputCase& input_case) {
  if (!input_case.filename.has_value()) {
    return MakeSinglePointStrokeInputs();
  }
  absl::StatusOr<StrokeInputBatch> inputs =
      LoadCompleteStrokeInputs(*input_case.filename);
  ABSL_CHECK_OK(inputs);
  return *std::move(inputs);
}

std::vector<std::pair<StrokeInputBatch, StrokeInputBatch>>
LoadIncrementalScaleInputs(const ScaleInputCase& input_case) {
  if (!input_case.filename.has_value()) {
    return {{MakeSinglePointStrokeInputs(), StrokeInputBatch()}};
  }
  absl::StatusOr<std::vector<std::pair<StrokeInputBatch, StrokeInputBatch>>>
      inputs = LoadIncrementalStrokeInputs(*input_case.filename);
  ABSL_CHECK_OK(inputs);
  return *std::move(inputs);
}

Brush MakeScaleMarkerBrush() {
  return MakeBrush(stock_brushes::Marker(stock_brushes::MarkerVersion::kV1),
                   kScaleBenchmarkBrushSize, kTestBrushEpsilon);
}

void RunIncrementalStroke(
    InProgressStroke& stroke, const Brush& brush,
    const std::vector<std::pair<StrokeInputBatch, StrokeInputBatch>>& inputs) {
  stroke.Start(brush);
  for (const auto& [real, predicted] : inputs) {
    ABSL_CHECK_OK(stroke.EnqueueInputs(real, predicted));
    if (!real.IsEmpty()) {
      ABSL_CHECK_OK(stroke.UpdateShape(real.Last().elapsed_time));
    }
    benchmark::DoNotOptimize(stroke);
  }
  stroke.FinishInputs();
  ABSL_CHECK_OK(stroke.UpdateShape(Duration32::Infinite()));
  benchmark::DoNotOptimize(stroke);
}

void BM_StrokeScale(benchmark::State& state) {
  const ScaleInputCase& input_case = kScaleInputCases[state.range(0)];
  const Brush brush = MakeScaleMarkerBrush();
  const StrokeInputBatch inputs = LoadCompleteScaleInputs(input_case);
  state.SetLabel(absl::StrFormat("stroke: %s, brush size: %f, brush: marker_1",
                                 input_case.label, kScaleBenchmarkBrushSize));

  for (auto s : state) {
    Stroke stroke(brush, inputs);
    benchmark::DoNotOptimize(stroke);
  }
}

void BM_InProgressStrokeScale(benchmark::State& state) {
  const ScaleInputCase& input_case = kScaleInputCases[state.range(0)];
  const Brush brush = MakeScaleMarkerBrush();
  const auto inputs = LoadIncrementalScaleInputs(input_case);
  state.SetLabel(absl::StrFormat("stroke: %s, brush size: %f, brush: marker_1",
                                 input_case.label, kScaleBenchmarkBrushSize));

  for (auto s : state) {
    InProgressStroke stroke;
    RunIncrementalStroke(stroke, brush, inputs);
  }
}

void BM_InProgressStrokeReused(benchmark::State& state) {
  const ScaleInputCase& input_case = kScaleInputCases[state.range(0)];
  const Brush brush = MakeScaleMarkerBrush();
  const auto inputs = LoadIncrementalScaleInputs(input_case);
  state.SetLabel(absl::StrFormat("stroke: %s, brush size: %f, brush: marker_1",
                                 input_case.label, kScaleBenchmarkBrushSize));

  // Warm up one stroke outside the timed loop so internal mesh and input
  // buffers stay allocated across iterations, matching recommended reuse.
  InProgressStroke stroke;
  RunIncrementalStroke(stroke, brush, inputs);

  for (auto s : state) {
    RunIncrementalStroke(stroke, brush, inputs);
  }
}

template <InProgressStroke::RetainAttributes kRetainAttributes>
void BenchmarkCopyToStroke(benchmark::State& state) {
  const ScaleInputCase& input_case = kScaleInputCases[state.range(0)];
  const Brush brush = MakeScaleMarkerBrush();
  const StrokeInputBatch inputs = LoadCompleteScaleInputs(input_case);
  InProgressStroke in_progress;
  in_progress.Start(brush);
  ABSL_CHECK_OK(in_progress.EnqueueInputs(inputs, StrokeInputBatch()));
  in_progress.FinishInputs();
  ABSL_CHECK_OK(in_progress.UpdateShape(Duration32::Infinite()));
  state.SetLabel(absl::StrFormat("stroke: %s, brush size: %f, brush: marker_1",
                                 input_case.label, kScaleBenchmarkBrushSize));

  for (auto s : state) {
    Stroke stroke = in_progress.CopyToStroke(kRetainAttributes);
    benchmark::DoNotOptimize(stroke);
  }
}

void BM_InProgressStrokeCopyToStroke(benchmark::State& state) {
  BenchmarkCopyToStroke<InProgressStroke::RetainAttributes::kAll>(state);
}

void BM_InProgressStrokeCopyToStrokePruned(benchmark::State& state) {
  BenchmarkCopyToStroke<InProgressStroke::RetainAttributes::kUsedByThisBrush>(
      state);
}

void BM_StrokeSubtract(benchmark::State& state) {
  constexpr float kStrokeBrushSize = 10.0f;
  constexpr float kEraserBrushSize = 16.0f;
  const auto& [target_file, mask_file] =
      kRecordedSubtractionTestInputFiles[state.range(0)];

  absl::StatusOr<StrokeInputBatch> target_inputs =
      LoadCompleteStrokeInputs(target_file);
  ABSL_CHECK_OK(target_inputs);
  absl::StatusOr<StrokeInputBatch> mask_inputs =
      LoadCompleteStrokeInputs(mask_file);
  ABSL_CHECK_OK(mask_inputs);

  BrushFamily marker = stock_brushes::Marker(stock_brushes::MarkerVersion::kV1);
  Stroke target_stroke(MakeBrush(marker, kStrokeBrushSize, kTestBrushEpsilon),
                       *target_inputs);
  Stroke mask_stroke(MakeBrush(marker, kEraserBrushSize, kTestBrushEpsilon),
                     *mask_inputs);
  const PartitionedMesh& mask_shape = mask_stroke.GetShape();
  const AffineTransform identity = AffineTransform::Identity();

  state.SetLabel(absl::StrFormat("target: %s, mask: %s, brush: marker_1",
                                 target_file, mask_file));

  for (auto s : state) {
    Stroke result = target_stroke.Subtract(mask_shape, identity, identity);
    benchmark::DoNotOptimize(result);
  }
}

void BM_StrokeSplit(benchmark::State& state) {
  constexpr float kStrokeBrushSize = 10.0f;
  constexpr float kEraserBrushSize = 16.0f;
  constexpr float kTolerance = 1.0f;
  const auto& [target_file, mask_file] =
      kRecordedSubtractionTestInputFiles[state.range(0)];

  absl::StatusOr<StrokeInputBatch> target_inputs =
      LoadCompleteStrokeInputs(target_file);
  ABSL_CHECK_OK(target_inputs);
  absl::StatusOr<StrokeInputBatch> mask_inputs =
      LoadCompleteStrokeInputs(mask_file);
  ABSL_CHECK_OK(mask_inputs);

  BrushFamily marker = stock_brushes::Marker(stock_brushes::MarkerVersion::kV1);
  Stroke target_stroke(MakeBrush(marker, kStrokeBrushSize, kTestBrushEpsilon),
                       *target_inputs);
  Stroke mask_stroke(MakeBrush(marker, kEraserBrushSize, kTestBrushEpsilon),
                     *mask_inputs);
  const AffineTransform identity = AffineTransform::Identity();
  Stroke subtracted =
      target_stroke.Subtract(mask_stroke.GetShape(), identity, identity);

  state.SetLabel(
      absl::StrFormat("target: %s, mask: %s, brush: marker_1, tol: %.1f",
                      target_file, mask_file, kTolerance));

  for (auto s : state) {
    std::vector<Stroke> result = subtracted.Split(identity, kTolerance);
    benchmark::DoNotOptimize(result);
  }
}

BENCHMARK(BM_StrokeScale)->DenseRange(0, kScaleInputCases.size() - 1);
BENCHMARK(BM_InProgressStrokeScale)
    ->DenseRange(0, kMaxIncrementalScaleInputIndex);
BENCHMARK(BM_InProgressStrokeReused)
    ->DenseRange(0, kMaxIncrementalScaleInputIndex);
BENCHMARK(BM_InProgressStrokeCopyToStroke)
    ->DenseRange(0, kScaleInputCases.size() - 1);
BENCHMARK(BM_InProgressStrokeCopyToStrokePruned)
    ->DenseRange(0, kScaleInputCases.size() - 1);
BENCHMARK(BM_StrokeSubtract)
    ->DenseRange(0, kRecordedSubtractionTestInputFiles.size() - 1);
BENCHMARK(BM_StrokeSplit)
    ->DenseRange(0, kRecordedSubtractionTestInputFiles.size() - 1);

}  // namespace
}  // namespace ink

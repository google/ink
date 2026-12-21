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

#include <random>
#include <vector>

#include "benchmark/benchmark.h"
#include "absl/types/span.h"
#include "ink/geometry/box.h"
#include "ink/geometry/internal/static_rtree.h"

namespace ink::geometry_internal {
namespace {

// Bounds computation functor for a `StaticRTree` of `Box`es
auto box_bounds = [](const Box& box) { return box; };

// Returns a vector of `n_elements` pseudo-randomly generated `Box`es, with
// centers uniformly distributed in the box from {-100, -100} to {100, 100},
// and widths and heights uniformly distributed in the interval [.1, 10].
std::vector<Box> MakeVectorOfRandomBoxes(int n_elements) {
  std::mt19937_64 rng_(0);
  auto rand_between = [&rng_](float a, float b) {
    return std::uniform_real_distribution<float>(a, b)(rng_);
  };
  std::vector<Box> boxes(n_elements);
  for (Box& box : boxes) {
    box = Box::FromCenterAndDimensions(
        {rand_between(-100, 100), rand_between(-100, 100)},
        rand_between(.1, 10), rand_between(.1, 10));
  }
  return boxes;
}

void BM_ConstructFromRandomBoxes(benchmark::State& state) {
  std::vector<Box> boxes = MakeVectorOfRandomBoxes(state.range(0));
  for (auto s : state) {
    StaticRTree<Box> rtree(boxes, box_bounds);
  }
}
BENCHMARK(BM_ConstructFromRandomBoxes)->Range(8, 16384);

void BM_VisitFirstIntersectingBox(benchmark::State& state) {
  std::vector<Box> boxes = MakeVectorOfRandomBoxes(state.range(0));
  StaticRTree<Box> rtree(boxes, box_bounds);
  for (auto s : state) {
    rtree.VisitIntersectedElements(Box::FromTwoPoints({-25, -25}, {75, 75}),
                                   [](const Box&) { return true; });
  }
}
BENCHMARK(BM_VisitFirstIntersectingBox)->Range(8, 16384);

void BM_VisitAllIntersectingBoxes(benchmark::State& state) {
  std::vector<Box> boxes = MakeVectorOfRandomBoxes(state.range(0));
  StaticRTree<Box> rtree(boxes, box_bounds);
  std::vector<Box> output;
  output.reserve(boxes.size());
  for (auto s : state) {
    state.PauseTiming();
    output.clear();
    state.ResumeTiming();
    rtree.VisitIntersectedElements(Box::FromTwoPoints({-25, -25}, {75, 75}),
                                   [&output](const Box& box) {
                                     output.push_back(box);
                                     return true;
                                   });
  }
}
BENCHMARK(BM_VisitAllIntersectingBoxes)->Range(8, 16384);

}  // namespace
}  // namespace ink::geometry_internal

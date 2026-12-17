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

#include "ink/geometry/segment.h"

#include <cmath>
#include <limits>
#include <optional>
#include <string>

#include "absl/strings/str_cat.h"
#include "ink/geometry/point.h"
#include "ink/geometry/vec.h"

namespace ink {

std::optional<float> Segment::Project(Point point) const {
  if (start == end) {
    return std::nullopt;
  }
  Vec segment_vector = Vector();
  float magnitude_squared = segment_vector.MagnitudeSquared();
  if (std::isnormal(magnitude_squared)) {
    float dot = Vec::DotProduct(point - start, segment_vector);
    if (std::isnormal(dot)) {
      return dot / magnitude_squared;
    }
  }
  // Recompute in double when intermediate float arithmetic is zero, subnormal,
  // or non-finite so finite inputs with distinct endpoints do not fail, lose
  // precision (or sign on dot-product underflow to zero), or yield NaN (from
  // inf / inf or inf - inf) or spurious zero/infinity results. Every pair of
  // distinct finite floats has `dx * dx + dy * dy` strictly positive and normal
  // in double (at least 2^-298), and products remain far below `double` max.
  double dx = static_cast<double>(end.x) - static_cast<double>(start.x);
  double dy = static_cast<double>(end.y) - static_cast<double>(start.y);
  double px = static_cast<double>(point.x) - static_cast<double>(start.x);
  double py = static_cast<double>(point.y) - static_cast<double>(start.y);
  double projection = (px * dx + py * dy) / (dx * dx + dy * dy);
  if (projection > std::numeric_limits<float>::max()) {
    return std::numeric_limits<float>::infinity();
  }
  if (projection < std::numeric_limits<float>::lowest()) {
    return -std::numeric_limits<float>::infinity();
  }
  return static_cast<float>(projection);
}

namespace segment_internal {

std::string ToFormattedString(Segment segment) {
  return absl::StrCat("Segment[", segment.start, " -> ", segment.end, "]");
}

}  // namespace segment_internal
}  // namespace ink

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

#include "ink/geometry/internal/convex_hull_helper.h"

#include <cmath>
#include <limits>

#include "absl/base/nullability.h"

namespace ink::geometry_internal::convex_hull_internal {

namespace {

// Knuth's error-free TwoSum: computes `*sum` and `*err` such that
// `*sum + *err == a + b` exactly with non-overlapping floating-point values.
void TwoSum(double a, double b, double* absl_nonnull sum,
            double* absl_nonnull err) {
  *sum = a + b;
  double b_virtual = *sum - a;
  double a_virtual = *sum - b_virtual;
  double b_roundoff = b - b_virtual;
  double a_roundoff = a - a_virtual;
  *err = a_roundoff + b_roundoff;
}

}  // namespace

double ExactOrientationFallback(double ax, double ay, double bx, double by,
                                double cx, double cy) {
  if (!std::isfinite(ax) || !std::isfinite(ay) || !std::isfinite(bx) ||
      !std::isfinite(by) || !std::isfinite(cx) || !std::isfinite(cy)) {
    return std::numeric_limits<double>::quiet_NaN();
  }
  const double terms[6] = {
      ax * by, -ay * bx, bx * cy, -by * cx, cx * ay, -cy * ax,
  };
  double expansion[6];
  int len = 0;
  for (double term : terms) {
    double q = term;
    int out = 0;
    for (int i = 0; i < len; ++i) {
      double sum;
      double err;
      TwoSum(q, expansion[i], &sum, &err);
      q = sum;
      if (err != 0.0) {
        expansion[out++] = err;
      }
    }
    if (q != 0.0) {
      expansion[out++] = q;
    }
    len = out;
  }
  return len == 0 ? 0.0 : expansion[len - 1];
}

}  // namespace ink::geometry_internal::convex_hull_internal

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

#include "ink/geometry/internal/predicates.h"

#include <cmath>

#include "absl/base/nullability.h"
#include "ink/geometry/point.h"

namespace ink::geometry_internal {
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

// Exact sign of `(b - a) × (c - a)` via Shewchuk expansion summation over the
// six expanded products. Each product of two finite float32 values is exact in
// IEEE-754 double (48-bit significand <= 53, exponent in [-298, +254]), so the
// sum of six terms cannot overflow or underflow, and the final nonzero element
// of the non-overlapping expansion has the exact sign of the mathematical sum.
int ExactOrientationFallback(Point a, Point b, Point c) {
  if (!std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(b.x) ||
      !std::isfinite(b.y) || !std::isfinite(c.x) || !std::isfinite(c.y)) {
    return 0;
  }
  const double ax = a.x;
  const double ay = a.y;
  const double bx = b.x;
  const double by = b.y;
  const double cx = c.x;
  const double cy = c.y;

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
      if (err != 0.0) expansion[out++] = err;
    }
    if (q != 0.0) expansion[out++] = q;
    len = out;
  }
  if (len == 0) return 0;
  return expansion[len - 1] > 0.0 ? 1 : -1;
}

}  // namespace

int ExactOrientation(Point a, Point b, Point c) {
  // Implements Shewchuk's robust `orient2d` predicate specialized for `float`
  // inputs:
  //   1. Fast path: compute `(b - a) × (c - a)` in `double` and return its sign
  //      if `|det|` exceeds a conservative rounding-error bound.
  //   2. Fallback: if cancellation could affect the sign (or any input is
  //      non-finite, producing Inf/NaN here), compute the exact sign via
  //      Shewchuk expansion summation in `ExactOrientationFallback`.
  const double ax = a.x;
  const double ay = a.y;
  const double bx = b.x;
  const double by = b.y;
  const double cx = c.x;
  const double cy = c.y;

  const double det_left = (bx - ax) * (cy - ay);
  const double det_right = (by - ay) * (cx - ax);
  const double det = det_left - det_right;

  const double err_bound = 1e-12 * (std::abs(det_left) + std::abs(det_right));

  if (std::abs(det) > err_bound) return det > 0.0 ? 1 : -1;

  return ExactOrientationFallback(a, b, c);
}

}  // namespace ink::geometry_internal

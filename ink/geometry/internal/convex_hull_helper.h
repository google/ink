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

#ifndef INK_GEOMETRY_INTERNAL_CONVEX_HULL_HELPER_H_
#define INK_GEOMETRY_INTERNAL_CONVEX_HULL_HELPER_H_

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/types/span.h"

namespace ink::geometry_internal {

namespace convex_hull_internal {

// Cold out-of-line fallback for ExactOrientation: returns NaN if any coordinate
// is non-finite; otherwise every product of two finite float32 values is exact
// in IEEE-754 double (48-bit significand <= 53, exponent in [-298, +254]), and
// the sum of six such products cannot overflow or underflow double. Shewchuk
// expansion summation yields a non-overlapping expansion whose final nonzero
// element has the exact sign of the mathematical sum.
double ExactOrientationFallback(double ax, double ay, double bx, double by,
                                double cx, double cy);

// Returns a value with the exact sign of the 2D cross product
// `(b - a) x (c - a)` for finite float coordinates (or NaN if any coordinate is
// non-finite). Uses a fast double-precision path certified via Sterbenz's
// lemma and falls back to exact expansion summation when cancellation could
// affect the sign.
inline double ExactOrientation(float ax_f, float ay_f, float bx_f, float by_f,
                               float cx_f, float cy_f) {
  const double ax = ax_f;
  const double ay = ay_f;
  const double bx = bx_f;
  const double by = by_f;
  const double cx = cx_f;
  const double cy = cy_f;

  const double det_left = (bx - ax) * (cy - ay);
  const double det_right = (by - ay) * (cx - ax);
  const double det = det_left - det_right;
  const double err_bound = 1e-12 * (std::abs(det_left) + std::abs(det_right));
  // If any input is non-finite, `det` or `err_bound` is Inf/NaN so this
  // comparison is always false and falls through to the cold path.
  if (std::abs(det) > err_bound) {
    return det;
  }
  return ExactOrientationFallback(ax, ay, bx, by, cx, cy);
}

}  // namespace convex_hull_internal

// Prunes interior points from the input using the Akl-Toussaint heuristic
// (see
// https://en.wikipedia.org/wiki/Convex_hull_algorithms#Akl%E2%80%93Toussaint_heuristic),
// preserving all extreme and boundary points.
template <typename VertexTessellationHelper>
std::vector<typename VertexTessellationHelper::VertexType>
PruneUsingAkiToussaint(
    absl::Span<const typename VertexTessellationHelper::VertexType> points);

template <typename VertexTessellationHelper>
std::vector<typename VertexTessellationHelper::VertexType> ConvexHull(
    absl::Span<const typename VertexTessellationHelper::VertexType> points);

// ---------------------------------------------------------------------------
//                     Implementation details below
template <typename VertexTessellationHelper>
std::vector<typename VertexTessellationHelper::VertexType>
PruneUsingAkiToussaint(
    absl::Span<const typename VertexTessellationHelper::VertexType> points) {
  constexpr auto GetX = &VertexTessellationHelper::GetX;
  constexpr auto GetY = &VertexTessellationHelper::GetY;
  using VertexType = typename VertexTessellationHelper::VertexType;

  if (points.empty()) return {};

  VertexType max_x_point = points.front();
  VertexType max_y_point = points.front();
  VertexType min_x_point = points.front();
  VertexType min_y_point = points.front();
  for (size_t i = 1; i < points.size(); ++i) {
    float x = GetX(points[i]);
    float y = GetY(points[i]);
    if (x > GetX(max_x_point)) {
      max_x_point = points[i];
    } else if (x < GetX(min_x_point)) {
      min_x_point = points[i];
    }

    if (y > GetY(max_y_point)) {
      max_y_point = points[i];
    } else if (y < GetY(min_y_point)) {
      min_y_point = points[i];
    }
  }

  // The four extrema form a (possibly degenerate) CCW quadrilateral
  // (min_y -> max_x -> max_y -> min_x). Points strictly inside all four
  // directed edges cannot lie on the convex hull and can be pruned, while the
  // extrema themselves and any boundary points are preserved.
  const float min_x_x = GetX(min_x_point);
  const float min_x_y = GetY(min_x_point);
  const float max_x_x = GetX(max_x_point);
  const float max_x_y = GetY(max_x_point);
  const float min_y_x = GetX(min_y_point);
  const float min_y_y = GetY(min_y_point);
  const float max_y_x = GetX(max_y_point);
  const float max_y_y = GetY(max_y_point);

  std::vector<VertexType> pruned_points;
  pruned_points.reserve(points.size());
  for (const VertexType& point : points) {
    const float px = GetX(point);
    const float py = GetY(point);
    const bool strictly_inside_quad =
        convex_hull_internal::ExactOrientation(min_y_x, min_y_y, max_x_x,
                                               max_x_y, px, py) > 0 &&
        convex_hull_internal::ExactOrientation(max_x_x, max_x_y, max_y_x,
                                               max_y_y, px, py) > 0 &&
        convex_hull_internal::ExactOrientation(max_y_x, max_y_y, min_x_x,
                                               min_x_y, px, py) > 0 &&
        convex_hull_internal::ExactOrientation(min_x_x, min_x_y, min_y_x,
                                               min_y_y, px, py) > 0;
    if (!strictly_inside_quad) {
      pruned_points.push_back(point);
    }
  }

  return pruned_points;
}

template <typename VertexTessellationHelper>
std::vector<typename VertexTessellationHelper::VertexType> ConvexHull(
    absl::Span<const typename VertexTessellationHelper::VertexType> points) {
  constexpr auto GetX = &VertexTessellationHelper::GetX;
  constexpr auto GetY = &VertexTessellationHelper::GetY;
  using VertexType = typename VertexTessellationHelper::VertexType;

  if (points.size() < 2) {
    return std::vector<VertexType>(points.begin(), points.end());
  }

  std::vector<VertexType> sorted_points =
      points.size() > 500
          ? PruneUsingAkiToussaint<VertexTessellationHelper>(points)
          : std::vector<VertexType>(points.begin(), points.end());

  // Sort by (y, x) ascending and deduplicate consecutive identical coordinates.
  // Check for NaN once up front so the common finite path avoids per-comparison
  // NaN checks while still maintaining a strict weak ordering if NaNs appear.
  auto sort_and_dedup = [&](auto coord_lt, auto coord_eq) {
    absl::c_sort(sorted_points,
                 [&](const VertexType& lhs, const VertexType& rhs) {
                   float ly = GetY(lhs);
                   float ry = GetY(rhs);
                   if (coord_lt(ly, ry)) return true;
                   if (coord_lt(ry, ly)) return false;
                   return coord_lt(GetX(lhs), GetX(rhs));
                 });
    sorted_points.erase(
        std::unique(sorted_points.begin(), sorted_points.end(),
                    [&](const VertexType& lhs, const VertexType& rhs) {
                      return coord_eq(GetX(lhs), GetX(rhs)) &&
                             coord_eq(GetY(lhs), GetY(rhs));
                    }),
        sorted_points.end());
  };
  const bool has_nan = absl::c_any_of(sorted_points, [](const VertexType& p) {
    return std::isnan(GetX(p)) || std::isnan(GetY(p));
  });
  if (!has_nan) {
    sort_and_dedup([](float a, float b) { return a < b; },
                   [](float a, float b) { return a == b; });
  } else {
    sort_and_dedup(
        [](float a, float b) {
          if (std::isnan(a) || std::isnan(b)) {
            return !std::isnan(a) && std::isnan(b);
          }
          return a < b;
        },
        [](float a, float b) {
          return (a == b) || (std::isnan(a) && std::isnan(b));
        });
  }

  if (sorted_points.size() < 2) {
    return sorted_points;
  }

  auto cross = [&](const VertexType& o, const VertexType& a,
                   const VertexType& b) {
    return convex_hull_internal::ExactOrientation(GetX(o), GetY(o), GetX(a),
                                                  GetY(a), GetX(b), GetY(b));
  };

  // Build the convex hull via Andrew's monotone chain sweeping by (y, x), so
  // the returned hull starts at the lowest-y (then lowest-x) vertex in
  // counter-clockwise order.
  std::vector<VertexType> hull;
  constexpr size_t kHullSizeEstimate = 64;  // From real-world experimentation.
  hull.reserve(std::min(kHullSizeEstimate, sorted_points.size()));

  // Build right chain (bottom-most to top-most, CCW).
  for (const VertexType& point : sorted_points) {
    while (hull.size() >= 2 &&
           !(cross(hull[hull.size() - 2], hull.back(), point) > 0)) {
      hull.pop_back();
    }
    hull.push_back(point);
  }

  // Build left chain (top-most back to bottom-most, CCW).
  const size_t right_chain_size = hull.size();
  for (size_t i = sorted_points.size() - 1; i-- > 0;) {
    const VertexType& point = sorted_points[i];
    while (hull.size() > right_chain_size &&
           !(cross(hull[hull.size() - 2], hull.back(), point) > 0)) {
      hull.pop_back();
    }
    hull.push_back(point);
  }

  // Remove the duplicated starting vertex at the end of the left chain.
  hull.pop_back();
  return hull;
}

}  // namespace ink::geometry_internal

#endif  // INK_GEOMETRY_INTERNAL_CONVEX_HULL_HELPER_H_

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

#ifndef INK_GEOMETRY_INTERNAL_PREDICATES_H_
#define INK_GEOMETRY_INTERNAL_PREDICATES_H_

#include "ink/geometry/point.h"

namespace ink::geometry_internal {

// Returns the exact orientation of (`a`, `b`, `c`), i.e. the sign of
// `(b - a) × (c - a)`: +1 if counter-clockwise, -1 if clockwise, and 0 if
// collinear or if any coordinate is non-finite.
//
// Implements Shewchuk's robust `orient2d` predicate specialized for `float`
// inputs.
int ExactOrientation(Point a, Point b, Point c);

}  // namespace ink::geometry_internal

#endif  // INK_GEOMETRY_INTERNAL_PREDICATES_H_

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

#include "ink/geometry/distance.h"

#include <algorithm>

#include "ink/geometry/box.h"
#include "ink/geometry/intersects.h"
#include "ink/geometry/parallelogram.h"
#include "ink/geometry/point.h"
#include "ink/geometry/segment.h"
#include "ink/geometry/triangle.h"

namespace ink {

float Distance(Point point, const Triangle& triangle) {
  // NOMUTANTS -- Reroute to a simpler function when the triangle is point-like.
  if (triangle.p0 == triangle.p1 && triangle.p1 == triangle.p2) {
    return Distance(triangle.p0, point);
  }

  // If the point and the triangle intersect, the distance between them is 0.
  if (Intersects(point, triangle)) {
    return 0.0f;
  }

  // If the point and triangle do not intersect then the minimum distance will
  // be the shortest distance from the point to one of the triangle's edges.
  return std::min({Distance(point, triangle.GetEdge(0)),
                   Distance(point, triangle.GetEdge(1)),
                   Distance(point, triangle.GetEdge(2))});
}

float Distance(Point point, const Box& box) {
  // NOMUTANTS -- Reroute to a simpler function when the box is point-like.
  if (box.Width() == 0 && box.Height() == 0) {
    return Distance(box.Center(), point);
  }

  // If the point and the box intersect then the distance between them is 0.
  if (Intersects(point, box)) {
    return 0.0f;
  }

  // If the point and box do not intersect then the minimum distance will be
  // the shortest distance from the point to one of the box's edges.
  return std::min(
      {Distance(point, box.GetEdge(0)), Distance(point, box.GetEdge(1)),
       Distance(point, box.GetEdge(2)), Distance(point, box.GetEdge(3))});
}

float Distance(Point point, const Parallelogram& parallelogram) {
  // NOMUTANTS -- Reroute to a simpler function when the parallelogram is
  // point-like.
  if (parallelogram.Width() == 0 && parallelogram.Height() == 0)
    return Distance(parallelogram.Center(), point);

  // If the point and the parallelogram intersect then the distance between them
  // is 0.
  if (Intersects(point, parallelogram)) {
    return 0.0f;
  }

  // If the point and parallelogram do not intersect then the minimum distance
  // will be the shortest distance from the point to one of the parallelogram's
  // edges.
  return std::min({Distance(point, parallelogram.GetEdge(0)),
                   Distance(point, parallelogram.GetEdge(1)),
                   Distance(point, parallelogram.GetEdge(2)),
                   Distance(point, parallelogram.GetEdge(3))});
}

float Distance(const Segment& segment, const Triangle& triangle) {
  // If the Segment is point-like, defer to Point-to-Triangle distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (segment.start == segment.end) return Distance(segment.start, triangle);

  // If the Triangle is point-like, defer to Point-to-Segment distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (triangle.p0 == triangle.p1 && triangle.p1 == triangle.p2) {
    return Distance(triangle.p0, segment);
  }

  // If the Segment and Triangle intersect then the distance between them is 0.
  if (Intersects(segment, triangle)) {
    return 0.0f;
  }

  // If the Segment and Triangle do not intersect then the distance will be the
  // minimum distance from the Segment to any of the Triangle's edges.
  return std::min({Distance(segment, triangle.GetEdge(0)),
                   Distance(segment, triangle.GetEdge(1)),
                   Distance(segment, triangle.GetEdge(2))});
}

float Distance(const Segment& segment, const Box& box) {
  // If the Segment is point-like, defer to Point-to-Box distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (segment.start == segment.end) return Distance(segment.start, box);

  // If the Box is point-like, defer to Point-to-Segment distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (box.Width() == 0 && box.Height() == 0) {
    return Distance(box.Center(), segment);
  }

  // If the Segment and Box intersect then the distance between them is 0.
  if (Intersects(segment, box)) {
    return 0.0f;
  }

  // If the Segment and Box do not intersect then the distance will be the
  // minimum distance from the Segment to any of the Box's edges.
  return std::min(
      {Distance(segment, box.GetEdge(0)), Distance(segment, box.GetEdge(1)),
       Distance(segment, box.GetEdge(2)), Distance(segment, box.GetEdge(3))});
}

float Distance(const Segment& segment, const Parallelogram& parallelogram) {
  // If the Segment is point-like, defer to Point-to-Parallelogram distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (segment.start == segment.end)
    return Distance(segment.start, parallelogram);

  // If the Parallelogram is point-like, defer to Point-to-Segment distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (parallelogram.Width() == 0 && parallelogram.Height() == 0) {
    return Distance(parallelogram.Center(), segment);
  }

  // If the Segment and Parallelogram intersect then the distance between them
  // is 0.
  if (Intersects(segment, parallelogram)) {
    return 0.0f;
  }

  // If the Segment and Parallelogram do not intersect then the distance will be
  // the minimum distance from the Segment to any of the Parallelogram's edges.
  return std::min({Distance(segment, parallelogram.GetEdge(0)),
                   Distance(segment, parallelogram.GetEdge(1)),
                   Distance(segment, parallelogram.GetEdge(2)),
                   Distance(segment, parallelogram.GetEdge(3))});
}

float Distance(const Triangle& a, const Triangle& b) {
  // If either Triangle is point-like, defer to Point-to-Triangle distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (a.p0 == a.p1 && a.p1 == a.p2) {
    return Distance(a.p0, b);
  }
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (b.p0 == b.p1 && b.p1 == b.p2) {
    return Distance(b.p0, a);
  }

  // If the Triangles intersect then the distance between them is 0.
  if (Intersects(a, b)) {
    return 0.0f;
  }

  // If the Triangles do not intersect then the distance will be the minimum
  // distance from one of the edges of one Triangle to the other Triangle.
  return std::min({Distance(a, b.GetEdge(0)), Distance(a, b.GetEdge(1)),
                   Distance(a, b.GetEdge(2))});
}

float Distance(const Triangle& triangle, const Box& box) {
  // If the Triangle is point-like, defer to Point-to-Box distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (triangle.p0 == triangle.p1 && triangle.p1 == triangle.p2) {
    return Distance(triangle.p0, box);
  }

  // If the Box is point-like, defer to Point-to-Triangle distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (box.Width() == 0 && box.Height() == 0) {
    return Distance(box.Center(), triangle);
  }

  // If the Triangle and Box intersect then the distance between them is 0.
  if (Intersects(triangle, box)) {
    return 0.0f;
  }

  // If the Triangle and Box do not intersect then the distance will be the
  // minimum distance from one of the edges of the Triangle to the Box.
  return std::min({Distance(triangle.GetEdge(0), box),
                   Distance(triangle.GetEdge(1), box),
                   Distance(triangle.GetEdge(2), box)});
}

float Distance(const Triangle& triangle, const Parallelogram& parallelogram) {
  // If the Triangle is point-like, defer to Point-to-Parallelogram distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (triangle.p0 == triangle.p1 && triangle.p1 == triangle.p2) {
    return Distance(triangle.p0, parallelogram);
  }

  // If the Parallelogram is point-like, defer to Point-to-Triangle distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (parallelogram.Width() == 0 && parallelogram.Height() == 0) {
    return Distance(parallelogram.Center(), triangle);
  }

  // If the Triangle and Parallelogram intersect then the distance between them
  // is 0.
  if (Intersects(triangle, parallelogram)) {
    return 0.0f;
  }

  // If the Triangle and Parallelogram do not intersect then the distance will
  // be the minimum distance from one of the edges of the Triangle to the
  // Parallelogram.
  return std::min({Distance(triangle.GetEdge(0), parallelogram),
                   Distance(triangle.GetEdge(1), parallelogram),
                   Distance(triangle.GetEdge(2), parallelogram)});
}

float Distance(const Box& a, const Box& b) {
  // If either Box is point-like, defer to Point-to-Box distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (a.Width() == 0 && a.Height() == 0) {
    return Distance(a.Center(), b);
  }
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (b.Width() == 0 && b.Height() == 0) {
    return Distance(b.Center(), a);
  }

  // If the Boxes intersect then the distance between them is 0.
  if (Intersects(a, b)) {
    return 0.0f;
  }

  // If the Boxes do not intersect then the distance will be the minimum
  // distance from one of the edges of one Box to the other Box.
  return std::min({Distance(a.GetEdge(0), b), Distance(a.GetEdge(1), b),
                   Distance(a.GetEdge(2), b), Distance(a.GetEdge(3), b)});
}

float Distance(const Box& box, const Parallelogram& parallelogram) {
  // If the Box is point-like, defer to Point-to-Parallelogram distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (box.Width() == 0 && box.Height() == 0) {
    return Distance(box.Center(), parallelogram);
  }

  // If the Parallelogram is point-like, defer to Point-to-Box distance.
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (parallelogram.Width() == 0 && parallelogram.Height() == 0) {
    return Distance(parallelogram.Center(), box);
  }

  // If the Box and Parallelogram intersect then the distance between them is
  // 0.
  if (Intersects(box, parallelogram)) {
    return 0.0f;
  }

  // If the Box and Parallelogram do not intersect then the distance will be
  // the minimum distance from one of the edges of the Box to the
  // Parallelogram.
  return std::min({Distance(box.GetEdge(0), parallelogram),
                   Distance(box.GetEdge(1), parallelogram),
                   Distance(box.GetEdge(2), parallelogram),
                   Distance(box.GetEdge(3), parallelogram)});
}

float Distance(const Parallelogram& a, const Parallelogram& b) {
  // If either Parallelogram is point-like, defer to Point-to-Parallelogram
  // distance. NOMUTANTS -- This produces the same result, but is slightly
  // faster.
  if (a.Width() == 0 && a.Height() == 0) {
    return Distance(a.Center(), b);
  }
  // NOMUTANTS -- This produces the same result, but is slightly faster.
  if (b.Width() == 0 && b.Height() == 0) {
    return Distance(b.Center(), a);
  }

  // If the Parallelograms intersect then the distance between them is 0.
  if (Intersects(a, b)) {
    return 0.0f;
  }

  // If the Parallelograms do not intersect then the distance will be the
  // minimum distance from one of the edges of one Parallelogram to the other
  // Parallelogram.
  return std::min({Distance(a.GetEdge(0), b), Distance(a.GetEdge(1), b),
                   Distance(a.GetEdge(2), b), Distance(a.GetEdge(3), b)});
}

}  // namespace ink

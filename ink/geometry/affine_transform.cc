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

#include "ink/geometry/affine_transform.h"

#include <optional>
#include <string>
#include <tuple>
#include <utility>

#include "absl/strings/str_cat.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/parallelogram.h"
#include "ink/geometry/point.h"
#include "ink/geometry/rect.h"
#include "ink/geometry/segment.h"
#include "ink/geometry/triangle.h"
#include "ink/geometry/vec.h"

namespace ink {

AffineTransform AffineTransform::ScaleAboutPoint(float scale_factor,
                                                 Point center) {
  return AffineTransform(scale_factor, 0, center.x - (scale_factor * center.x),
                         0, scale_factor, center.y - (scale_factor * center.y));
}

AffineTransform AffineTransform::ScaleAboutPoint(float x_scale_factor,
                                                 float y_scale_factor,
                                                 Point center) {
  return AffineTransform(
      x_scale_factor, 0, center.x - (x_scale_factor * center.x), 0,
      y_scale_factor, center.y - (y_scale_factor * center.y));
}

AffineTransform AffineTransform::RotateAboutPoint(Angle angle, Point center) {
  float sin = Sin(angle);
  float cos = Cos(angle);
  return AffineTransform(cos, -sin, center.x - center.x * cos + center.y * sin,
                         sin, cos, center.y - center.x * sin - center.y * cos);
}

Point AffineTransform::Apply(Point p) const {
  return Point{M00() * p.x + M10() * p.y + M20(),
               M01() * p.x + M11() * p.y + M21()};
}

Segment AffineTransform::Apply(const Segment& s) const {
  return Segment{Apply(s.start), Apply(s.end)};
}

Triangle AffineTransform::Apply(const Triangle& t) const {
  return Triangle{Apply(t.p0), Apply(t.p1), Apply(t.p2)};
}

namespace {

Vec ApplyAffineTransformToVec(const AffineTransform& t, Vec v) {
  return Vec{t.M00() * v.x + t.M10() * v.y, t.M01() * v.x + t.M11() * v.y};
}

}  // namespace

Parallelogram AffineTransform::Apply(const Parallelogram& p) const {
  Point new_center = Apply(p.Center());
  std::pair<Vec, Vec> semi_axes = p.SemiAxes();
  Vec u = p.Width() == 0 ? Vec::FromDirectionAndMagnitude(p.Rotation(), 1)
                         : semi_axes.first;
  Vec v = p.Height() == 0 ? p.Skew() * u + u.Orthogonal() : semi_axes.second;
  u = ApplyAffineTransformToVec(*this, u);
  v = ApplyAffineTransformToVec(*this, v);

  float u_cross_v = Vec::Determinant(u, v);
  // Handle singular transforms (or underflow) where the axes are collinear.
  if (u_cross_v == 0) {
    // Discard the synthetic unit/orthogonal axes used above for zero-width or
    // zero-height parallelograms.
    Vec u_axis = p.Width() == 0 ? Vec{0, 0} : u;
    Vec v_axis = p.Height() == 0 ? Vec{0, 0} : v;
    if (u_axis == Vec{0, 0}) {
      if (v_axis == Vec{0, 0}) {
        return Parallelogram::FromCenterAndDimensions(new_center, 0, 0);
      }
      // Rotate by -kQuarterTurn so the height axis aligns with `v_axis` and
      // preserves the exact 4-corner order.
      return Parallelogram::FromCenterDimensionsAndRotation(
          new_center, 0, 2 * v_axis.Magnitude(),
          v_axis.Direction() - kQuarterTurn);
    }
    // `u_axis` and `v_axis` are collinear, so the transformed parallelogram
    // spans the segment `new_center ± (|u_axis| + |v_axis|) * unit(u_axis)`.
    return Parallelogram::FromCenterDimensionsAndRotation(
        new_center, 2 * (u_axis.Magnitude() + v_axis.Magnitude()), 0,
        u_axis.Direction());
  }

  float u_magnitude = u.Magnitude();
  float u_dot_v = Vec::DotProduct(u, v);

  float new_width = p.Width() == 0 ? 0 : 2 * u_magnitude;
  float new_height = p.Height() == 0 ? 0 : 2 * u_cross_v / u_magnitude;

  Angle new_rotation = u.Direction();
  float new_shear = u_dot_v / u_cross_v;

  return Parallelogram::FromCenterDimensionsRotationAndSkew(
      new_center, new_width, new_height, new_rotation, new_shear);
}

Parallelogram AffineTransform::Apply(const Rect& r) const {
  return Apply(Parallelogram::FromRect(r));
}

std::optional<AffineTransform> AffineTransform::Find(const Segment& from,
                                                     const Segment& to) {
  float from_length = from.Length();
  float to_length = to.Length();
  if (from_length == 0) {
    if (to_length == 0) {
      return Translate(to.start - from.start);
    }
    return std::nullopt;
  }

  float scale = to_length / from_length;
  Angle rotation = Vec::SignedAngleBetween(from.Vector(), to.Vector());
  float scaled_sin = scale * Sin(rotation);
  float scaled_cos = scale * Cos(rotation);
  Vec v1 = -from.start.Offset();
  Vec v2 = to.start.Offset();

  // Equivalent to:
  //   Translate(p2) * Scale(scale) * Rotate(rotation) * Translate(p1)
  return AffineTransform(
      scaled_cos, -scaled_sin, scaled_cos * v1.x - scaled_sin * v1.y + v2.x,
      scaled_sin, scaled_cos, scaled_sin * v1.x + scaled_cos * v1.y + v2.y);
}

std::optional<AffineTransform> AffineTransform::Find(const Triangle& from,
                                                     const Triangle& to) {
  auto [a0, a1, a2] =
      std::tuple<Point, Point, Point>(from.p0, from.p1, from.p2);
  auto [b0, b1, b2] = std::tuple<Point, Point, Point>(to.p0, to.p1, to.p2);

  // This is the denominator (either positive or negative) of each term in the
  // AffineTransform. The denominator is 0 if and only if the starting triangle
  // has an area of 0.
  float d = (a1.x * a0.y) - (a2.x * a0.y) - (a0.x * a1.y) + (a2.x * a1.y) +
            (a0.x * a2.y) - (a1.x * a2.y);

  // We check that d is nonzero to ensure we will not divide by 0. We
  // additionally check that from.SignedArea is nonzero because, with large
  // enough points, its possible to get a very small but technically nonzero
  // value for d due to floating point math.
  if (d == 0 || from.SignedArea() == 0) return std::nullopt;

  float n0 = (b1.x * a0.y) - (b2.x * a0.y) - (b0.x * a1.y) + (b2.x * a1.y) +
             (b0.x * a2.y) - (b1.x * a2.y);
  float n1 = (b1.x * a0.x) - (b2.x * a0.x) - (b0.x * a1.x) + (b2.x * a1.x) +
             (b0.x * a2.x) - (b1.x * a2.x);
  float n2 = (b2.x * a1.x * a0.y) - (b1.x * a2.x * a0.y) -
             (b2.x * a0.x * a1.y) + (b0.x * a2.x * a1.y) +
             (b1.x * a0.x * a2.y) - (b0.x * a1.x * a2.y);
  float n3 = (b1.y * a0.y) - (b2.y * a0.y) - (b0.y * a1.y) + (b2.y * a1.y) +
             (b0.y * a2.y) - (b1.y * a2.y);
  float n4 = (b1.y * a0.x) - (b2.y * a0.x) - (b0.y * a1.x) + (b2.y * a1.x) +
             (b0.y * a2.x) - (b1.y * a2.x);
  float n5 = (b2.y * a1.x * a0.y) - (b1.y * a2.x * a0.y) -
             (b2.y * a0.x * a1.y) + (b0.y * a2.x * a1.y) +
             (b1.y * a0.x * a2.y) - (b0.y * a1.x * a2.y);

  return AffineTransform(n0 / d, n1 / -d, n2 / d, n3 / d, n4 / -d, n5 / d);
}

std::optional<AffineTransform> AffineTransform::Find(const Rect& from,
                                                     const Rect& to) {
  auto [a0, a1, a2, a3] = from.Corners();
  auto [b0, b1, b2, b3] = to.Corners();
  return AffineTransform::Find(Triangle{a0, a1, a2}, Triangle{b0, b1, b2});
}

std::optional<AffineTransform> AffineTransform::Find(const Parallelogram& from,
                                                     const Parallelogram& to) {
  auto [a0, a1, a2, a3] = from.Corners();
  auto [b0, b1, b2, b3] = to.Corners();
  return AffineTransform::Find(Triangle{a0, a1, a2}, Triangle{b0, b1, b2});
}

AffineTransform operator*(const AffineTransform& lhs,
                          const AffineTransform& rhs) {
  return AffineTransform(
      lhs.M00() * rhs.M00() + lhs.M10() * rhs.M01(),
      lhs.M00() * rhs.M10() + lhs.M10() * rhs.M11(),
      lhs.M00() * rhs.M20() + lhs.M10() * rhs.M21() + lhs.M20(),
      lhs.M01() * rhs.M00() + lhs.M11() * rhs.M01(),
      lhs.M01() * rhs.M10() + lhs.M11() * rhs.M11(),
      lhs.M01() * rhs.M20() + lhs.M11() * rhs.M21() + lhs.M21());
}

std::string AffineTransform::ToFormattedString() const {
  return absl::StrCat("AffineTransform(", m00_, ", ", m10_, ", ", m20_, ", ",
                      m01_, ", ", m11_, ", ", m21_, ")");
}

}  // namespace ink

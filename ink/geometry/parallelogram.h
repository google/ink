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

#ifndef INK_GEOMETRY_PARALLELOGRAM_H_
#define INK_GEOMETRY_PARALLELOGRAM_H_

#include <array>
#include <optional>
#include <utility>

#include "absl/log/absl_check.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/point.h"
#include "ink/geometry/rect.h"
#include "ink/geometry/segment.h"
#include "ink/geometry/vec.h"

namespace ink {

// This class represents a parallelogram (a quadrilateral with parallel sides),
// defined by its center, width, height, rotation, and skew.
//
// The shape of the Parallelogram with width `w`, height `h`, and skew `s` is
// this before rotation:
//
//        s*h
//      |------|__________  Displaced horizontal edge
//     ⎡       /         /
//     ⎢      /         /
//     ⎢     /         /
//   h ⎢    /         /
//     ⎢   /         /
//     ⎢  /         /
//     ⎣ /_________/  Undisplaced horizontal edge
//       |---------|
//            w
//
// The parallelogram is then translated so that its center is in the correct
// position and rotated by rotation `θ`.
//
// A Parallelogram's parameters are used to define a pair of vector semi-axes:
//   u = {.5 * w * cos(θ), .5 * w * sin(θ)}
//   v = {.5 * h * (s * cos(θ) - sin(θ)),
//        .5 * h * (s * sin(θ) + cos(θ))}
// where `w` is the width, `h` is the height, `s` is the skew and `θ` is
// the angle of rotation. From the semi-axes, we define the shape of the
// Parallelogram as the set of all points c + 𝛼 * u + 𝛽 * v, where `c` is the
// center, and `𝛼` and `𝛽` are real numbers in the interval [-1, 1].
//
// A Parallelogram may have a positive or negative height. One of the two
// horizontal edges before rotation is vertically displaced by height from the
// other. The sign of the height corresponds to the sign of the angle between
// the two semi-axes.
//
// A Parallelogram may have a positive or negative skew (aka shear). The
// horizontal edge before rotation that is displaced vertically by height is
// also displaced horizontally by skew times height. The skew can be positive or
// negative, a positive skew corresponds to a smaller absolute angle between the
// two semi-axes. The skew is equal to the cotangent of the absolute angle
// between the two semi-axes.
//
// A Parallelogram may *not* have a negative width. If an operation on a
// Parallelogram would result in a negative width, it is instead normalized, by
// negating both the width and the height, adding π to the angle of rotation,
// and normalizing rotation to the range [0, 2π).
//
// A Parallelogram may also be degenerate; that is, its width or height, or
// both, may be zero. Degenerate `Parallelogram`s may still have a non-zero
// rotation and/or skew. A `Parallelogram` that has both width and height of
// zero is effectively a point, and so rotation and skew do not affect the
// values of the axes or corners. A `Parallelogram` that has height of zero is
// effectively a horizontal line, and so is unaffected by skew.
//
// Note that rectangles and axis-aligned bounding boxes may be represented as
// special cases of Parallelograms; a rectangle is a Parallelogram with a skew
// of zero, and an axis-aligned bounding box is a Parallelogram with both a skew
// and a rotation of zero.
class Parallelogram {
 public:
  // Constructs a Parallelogram centered on the origin, with zero width, height,
  // rotation, and skew.
  Parallelogram();

  // Constructs a Parallelogram with the specified parameters, setting
  // unspecified parameters to zero. If the given width is less than zero, the
  // Parallelogram will be normalized. Rotation is normalized to the range [0,
  // 2π).
  static Parallelogram FromCenterAndDimensions(Point center, float width,
                                               float height) {
    return Parallelogram(center, width, height, Angle::Radians(0), 0);
  }
  static Parallelogram FromCenterDimensionsAndRotation(Point center,
                                                       float width,
                                                       float height,
                                                       Angle rotation) {
    return Parallelogram(center, width, height, rotation, 0);
  }
  static Parallelogram FromCenterDimensionsRotationAndSkew(
      Point center, float width, float height, Angle rotation, float skew) {
    return Parallelogram(center, width, height, rotation, skew);
  }

  // Constructs a Parallelogram that is equivalent to the given Rect.
  static Parallelogram FromRect(const Rect& r) {
    return Parallelogram::FromCenterAndDimensions(r.Center(), r.Width(),
                                                  r.Height());
  }

  Parallelogram(const Parallelogram&) = default;
  Parallelogram(Parallelogram&&) = default;
  Parallelogram& operator=(const Parallelogram&) = default;
  Parallelogram& operator=(Parallelogram&&) = default;

  // Accessors for the center of the Parallelogram.
  Point Center() const;
  void SetCenter(Point center);

  // Accessors for the width of the base of the Parallelogram.
  // If the width is set to a value less than zero, the Parallelogram will be
  // normalized.
  float Width() const;
  void SetWidth(float width);

  // Accessors for the height of the Parallelogram.
  float Height() const;
  void SetHeight(float height);

  // Accessors for the rotation of the Parallelogram.
  // Rotation is normalized to the range [0, 2π).
  Angle Rotation() const;
  void SetRotation(Angle rotation);

  // Accessors for the skew of the Parallelogram.
  float Skew() const;
  void SetSkew(float skew);

  // Returns the semi-axes of the Parallelogram.
  std::pair<Vec, Vec> SemiAxes() const;

  // Returns true if the Parallelogram is a rectangle, i.e. if its corners form
  // right angles. This is equivalent to:
  //   p.Skew() == 0;
  // Note that only the skew determines the return value, even for
  // degenerate Parallelograms.
  bool IsRectangular() const { return skew_ == 0; }

  // Returns true if the Parallelogram is an axis-aligned rectangle, i.e. if its
  // corners form right angles and its sides are parallel to the x- and y-axes.
  // Due to floating point precision loss, this takes a tolerance value for
  // checking the rotation of Parallelogram. Note that only the skew and
  // rotation angle determine the return value, even for degenerate
  // Parallelograms.
  bool IsAxisAligned(Angle tolerance = Angle::Radians(1e-5)) const {
    return IsRectangular() &&
           (Abs(Mod(rotation_, kQuarterTurn)) <= tolerance ||
            Abs(Mod(rotation_, kQuarterTurn) - kQuarterTurn) <= tolerance);
  }

  // Returns the signed area of the Parallelogram. The area will be negative if
  // and only if the height is negative and the width is non-zero.
  float SignedArea() const { return width_ * height_; }

  // Returns the aspect ratio of the Parallelogram, i.e. the width divided by
  // the height. This CHECK-fails if the height is zero.
  float AspectRatio() const {
    ABSL_CHECK(Height() != 0)
        << "Cannot determine the aspect ratio when the height is 0";
    return Width() / Height();
  }

  // Returns the corners of the Parallelogram. The order of the corners is:
  //   C - u - v, C + u - v, C + u + v, C - u + v
  // where C is the center, u is the first semi-axis, and v is the second
  // semi-axis.
  std::array<Point, 4> Corners() const;

  // Returns the Segment of the Parallelogram between the corner at `index` and
  // the Point at `index` + 1 modulo 4. This CHECK-fails if `index` is not 0, 1,
  // 2, or 3.
  Segment GetEdge(int index) const;

  // Expands the Parallelogram such that it contains the given Point, without
  // altering the rotation or skew.
  void Join(Point point);

  // Returns whether the given Point is contained within the Parallelogram.
  bool Contains(Point point) const;

 private:
  constexpr Parallelogram(Point center, float width, float height,
                          Angle rotation, float skew) {
    center_ = center;
    skew_ = skew;
    width_ = width;
    height_ = height;
    rotation_ = rotation.Normalized();
    Normalize();
  }

  void Normalize() {
    if (width_ < 0) {
      width_ = -width_;
      height_ = -height_;
      rotation_ = (rotation_ + kHalfTurn).Normalized();
    }
  }

  Point center_ = Point{0, 0};
  float width_ = 0;
  float height_ = 0;
  Angle rotation_ = Angle::Radians(0);
  float skew_ = 0;
  mutable std::optional<std::pair<Vec, Vec>> semi_axes_;
};

// Not default because this ignores semi_axes_, which are recomputed lazily.
bool operator==(const Parallelogram& lhs, const Parallelogram& rhs);

////////////////////////////////////////////////////////////////////////////////
// Inline function definitions
////////////////////////////////////////////////////////////////////////////////

inline Point Parallelogram::Center() const { return center_; }
inline float Parallelogram::Width() const { return width_; }
inline float Parallelogram::Height() const { return height_; }
inline Angle Parallelogram::Rotation() const { return rotation_; }
inline float Parallelogram::Skew() const { return skew_; }

inline void Parallelogram::SetCenter(Point center) { center_ = center; }
inline void Parallelogram::SetHeight(float height) {
  if (height == height_) {
    return;
  }
  semi_axes_.reset();
  height_ = height;
}
inline void Parallelogram::SetRotation(Angle rotation) {
  if (rotation == rotation_) {
    return;
  }
  semi_axes_.reset();
  rotation_ = rotation.Normalized();
}
inline void Parallelogram::SetSkew(float skew) {
  if (skew == skew_) {
    return;
  }
  semi_axes_.reset();
  skew_ = skew;
}
inline void Parallelogram::SetWidth(float width) {
  if (width == width_) {
    return;
  }
  semi_axes_.reset();
  width_ = width;
  Normalize();
}

inline bool operator==(const Parallelogram& lhs, const Parallelogram& rhs) {
  return lhs.Center() == rhs.Center() && lhs.Width() == rhs.Width() &&
         lhs.Height() == rhs.Height() && lhs.Rotation() == rhs.Rotation() &&
         lhs.Skew() == rhs.Skew();
}

}  // namespace ink

#endif  // INK_GEOMETRY_PARALLELOGRAM_H_

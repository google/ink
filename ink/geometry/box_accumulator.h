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

#ifndef INK_GEOMETRY_BOX_ACCUMULATOR_H_
#define INK_GEOMETRY_BOX_ACCUMULATOR_H_

#include <array>
#include <optional>
#include <string>

#include "ink/geometry/box.h"
#include "ink/geometry/parallelogram.h"
#include "ink/geometry/point.h"
#include "ink/geometry/segment.h"
#include "ink/geometry/triangle.h"

namespace ink {

// This class represents the minimum axis-aligned bounding box of zero or more
// objects. It is effectively a wrapper around a std::optional<Box>, with
// convenience functions for expanding to include other objects.
class BoxAccumulator {
 public:
  // Constructs an empty BoxAccumulator.
  BoxAccumulator() = default;

  // Constructs a BoxAccumulator from the bounds of the given object.
  explicit BoxAccumulator(Point p) { Add(p); }
  explicit BoxAccumulator(const Segment& s) { Add(s); }
  explicit BoxAccumulator(const Triangle& t) { Add(t); }
  explicit BoxAccumulator(const Box& r) { Add(r); }
  explicit BoxAccumulator(const Parallelogram& p) { Add(p); }

  // Constructs a BoxAccumulator from the bounds of the objects in the
  // iterator range [begin, end).
  // `Iterator` must be an input iterator over one of the types for
  // which `Add` is defined.
  template <typename Iterator>
  explicit BoxAccumulator(Iterator begin, Iterator end) {
    Add(begin, end);
  }

  // Constructs a BoxAccumulator from the bounds of the objects in the
  // container.
  // `Container` must a container that holds objects of one of the types
  // for which `Add` is defined.
  // This is equivalent to:
  //   BoxAccumulator(container.begin(), container.end());
  template <typename Container>
  explicit BoxAccumulator(const Container& container) {
    Add(container);
  }

  BoxAccumulator(const BoxAccumulator&) = default;
  BoxAccumulator(BoxAccumulator&&) = default;
  BoxAccumulator& operator=(const BoxAccumulator&) = default;
  BoxAccumulator& operator=(BoxAccumulator&&) = default;

  // Returns the accumulated bounding box of the objects that have been
  // added to the BoxAccumulator since it was constructed or reset, or
  // std::nullopt if no objects have been added.
  const std::optional<Box>& AsBox() const { return box_; }

  // Returns true if the BoxAccumulator is empty. This is equivalent to:
  //   !box_accumulator.AsBox().has_value();
  bool IsEmpty() const { return !box_.has_value(); }

  // Clears the accumulated bounding box.
  void Reset() { box_ = std::nullopt; }

  // Expands the accumulated bounding box (if necessary) such that it also
  // contains the given object.
  void Add(Point p);
  void Add(const Box& r);
  void Add(const Segment& s);
  void Add(const Triangle& t);
  void Add(const Parallelogram& p);
  void Add(const BoxAccumulator& other);

  // Adds the objects in the iterator range [begin, end) to the BoxAccumulator.
  // `Iterator` must be an input iterator over one of the types for which `Add`
  // is defined.
  template <typename Iterator>
  void Add(Iterator begin, Iterator end) {
    for (auto it = begin; it != end; ++it) Add(*it);
  }

  // Adds the objects in the container to the BoxAccumulator.
  // `Container` must a container that holds objects of one of the types for
  // which `Add` is defined. This is equivalent to:
  //   box_accumulator.Add(container.begin(), container.end());
  template <typename Container>
  void Add(const Container& container) {
    Add(container.begin(), container.end());
  }

  template <typename Sink>
  friend void AbslStringify(Sink& sink, const BoxAccumulator& box_accumulator) {
    sink.Append(box_accumulator.ToFormattedString());
  }

 private:
  std::string ToFormattedString() const;

  std::optional<Box> box_ = std::nullopt;
};

////////////////////////////////////////////////////////////////////////////////
// Inline function definitions
////////////////////////////////////////////////////////////////////////////////

inline void BoxAccumulator::Add(Point p) {
  if (IsEmpty()) {
    box_ = Box::FromCenterAndDimensions(p, 0, 0);
  } else {
    box_->Join(p);
  }
}

inline void BoxAccumulator::Add(const Segment& s) {
  if (IsEmpty()) {
    box_ = Box::FromTwoPoints(s.start, s.end);
  } else {
    box_->Join(s.start);
    box_->Join(s.end);
  }
}

inline void BoxAccumulator::Add(const Triangle& t) {
  if (IsEmpty()) {
    box_ = Box::FromTwoPoints(t.p0, t.p1);
    box_->Join(t.p2);
  } else {
    box_->Join(t.p0);
    box_->Join(t.p1);
    box_->Join(t.p2);
  }
}

inline void BoxAccumulator::Add(const Box& r) {
  if (IsEmpty()) {
    box_ = r;
  } else {
    box_->Join(r);
  }
}

inline void BoxAccumulator::Add(const Parallelogram& p) {
  std::array<Point, 4> corners = p.Corners();
  if (IsEmpty()) {
    box_ = Box::FromTwoPoints(corners[0], corners[1]);
    box_->Join(corners[2]);
    box_->Join(corners[3]);
  } else {
    for (Point corner : corners) {
      box_->Join(corner);
    }
  }
}

inline void BoxAccumulator::Add(const BoxAccumulator& other) {
  if (other.IsEmpty()) {
    return;
  }
  if (IsEmpty()) {
    box_ = other.AsBox();
  } else {
    box_->Join(other.AsBox().value());
  }
}

}  // namespace ink

#endif  // INK_GEOMETRY_BOX_ACCUMULATOR_H_

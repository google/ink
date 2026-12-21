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

#ifndef INK_GEOMETRY_ENVELOPE_H_
#define INK_GEOMETRY_ENVELOPE_H_

#include <array>
#include <optional>
#include <string>

#include "ink/geometry/box.h"
#include "ink/geometry/parallelogram.h"
#include "ink/geometry/point.h"
#include "ink/geometry/segment.h"
#include "ink/geometry/triangle.h"

namespace ink {

// This class represents the minimum bounding rectangle of zero or more objects.
// It is effectively a wrapper around a std::optional<Box>, with convenience
// functions for expanding to include other objects.
class Envelope {
 public:
  // Constructs an empty envelope.
  Envelope() = default;

  // Constructs an envelope from the bounds of the given object.
  explicit Envelope(Point p) { Add(p); }
  explicit Envelope(const Segment& s) { Add(s); }
  explicit Envelope(const Triangle& t) { Add(t); }
  explicit Envelope(const Box& r) { Add(r); }
  explicit Envelope(const Parallelogram& p) { Add(p); }

  // Constructs an envelope from the bounds of the objects in the
  // iterator range [begin, end).
  // `Iterator` must be an input iterator over one of the types for
  // which `Add` is defined.
  template <typename Iterator>
  explicit Envelope(Iterator begin, Iterator end) {
    Add(begin, end);
  }

  // Constructs an envelope from the bounds of the objects in the
  // container.
  // `Container` must a container that holds objects of one of the types
  // for which `Add` is defined.
  // This is equivalent to:
  //   Envelope(container.begin(), container.end());
  template <typename Container>
  explicit Envelope(const Container& container) {
    Add(container);
  }

  Envelope(const Envelope&) = default;
  Envelope(Envelope&&) = default;
  Envelope& operator=(const Envelope&) = default;
  Envelope& operator=(Envelope&&) = default;

  // Returns the accumulated bounding rectangle of the objects that have been
  // added to the envelope since it was constructed or reset, or std::nullopt
  // if no objects have been added.
  const std::optional<Box>& AsBox() const { return box_; }

  // Returns true if the envelope is empty. This is equivalent to:
  //   !envelope.Bounds().has_value();
  bool IsEmpty() const { return !box_.has_value(); }

  // Clears the accumulated bounding rectangle.
  void Reset() { box_ = std::nullopt; }

  // Expands the accumulated bounding rectangle (if necessary) such that it also
  // contains the given object.
  void Add(Point p);
  void Add(const Box& r);
  void Add(const Segment& s);
  void Add(const Triangle& t);
  void Add(const Parallelogram& p);
  void Add(const Envelope& e);

  // Adds the objects in the iterator range [begin, end) to the envelope.
  // `Iterator` must be an input iterator over one of the types for which `Add`
  // is defined.
  template <typename Iterator>
  void Add(Iterator begin, Iterator end) {
    for (auto it = begin; it != end; ++it) Add(*it);
  }

  // Adds the objects in the container to the envelope.
  // `Container` must a container that holds objects of one of the types for
  // which `Add` is defined. This is equivalent to:
  //   envelope.Add(container.begin(), container.end());
  template <typename Container>
  void Add(const Container& container) {
    Add(container.begin(), container.end());
  }

  template <typename Sink>
  friend void AbslStringify(Sink& sink, const Envelope& envelope) {
    sink.Append(envelope.ToFormattedString());
  }

 private:
  std::string ToFormattedString() const;

  std::optional<Box> box_ = std::nullopt;
};

////////////////////////////////////////////////////////////////////////////////
// Inline function definitions
////////////////////////////////////////////////////////////////////////////////

inline void Envelope::Add(Point p) {
  if (IsEmpty()) {
    box_ = Box::FromCenterAndDimensions(p, 0, 0);
  } else {
    box_->Join(p);
  }
}

inline void Envelope::Add(const Segment& s) {
  if (IsEmpty()) {
    box_ = Box::FromTwoPoints(s.start, s.end);
  } else {
    box_->Join(s.start);
    box_->Join(s.end);
  }
}

inline void Envelope::Add(const Triangle& t) {
  if (IsEmpty()) {
    box_ = Box::FromTwoPoints(t.p0, t.p1);
    box_->Join(t.p2);
  } else {
    box_->Join(t.p0);
    box_->Join(t.p1);
    box_->Join(t.p2);
  }
}

inline void Envelope::Add(const Box& r) {
  if (IsEmpty()) {
    box_ = r;
  } else {
    box_->Join(r);
  }
}

inline void Envelope::Add(const Parallelogram& p) {
  std::array<Point, 4> corners = p.Corners();
  if (IsEmpty()) {
    box_ = Box::FromTwoPoints(corners[0], corners[1]);
    box_->Join(corners[2]);
    box_->Join(corners[3]);
  } else {
    for (Point p : corners) {
      box_->Join(p);
    }
  }
}

inline void Envelope::Add(const Envelope& e) {
  if (e.IsEmpty()) {
    return;
  }
  if (IsEmpty()) {
    box_ = e.AsBox();
  } else {
    box_->Join(e.AsBox().value());
  }
}

}  // namespace ink

#endif  // INK_GEOMETRY_ENVELOPE_H_

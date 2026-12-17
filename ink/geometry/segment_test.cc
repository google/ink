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

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/strings/str_cat.h"
#include "ink/geometry/fuzz_domains.h"
#include "ink/geometry/point.h"
#include "ink/geometry/type_matchers.h"
#include "ink/geometry/vec.h"

namespace ink {
namespace {

using ::testing::FloatEq;
using ::testing::FloatNear;
using ::testing::Optional;

float MaxAbsCoord(Point point) {
  return std::max(std::abs(point.x), std::abs(point.y));
}

float MaxAbsCoord(Segment segment) {
  return std::max(MaxAbsCoord(segment.start), MaxAbsCoord(segment.end));
}

TEST(SegmentTest, Stringify) {
  EXPECT_EQ(absl::StrCat(Segment()), "Segment[(0, 0) -> (0, 0)]");
  EXPECT_EQ(absl::StrCat(Segment{{-1, 2}, {3, 4}}),
            "Segment[(-1, 2) -> (3, 4)]");
  EXPECT_EQ(absl::StrCat(Segment{{-std::numeric_limits<float>::infinity(), 0},
                                 {0, std::numeric_limits<float>::infinity()}}),
            "Segment[(-inf, 0) -> (0, inf)]");
}

TEST(SegmentTest, Equality) {
  EXPECT_EQ((Segment{{1, 2}, {0, 0}}), (Segment{{1, 2}, {0, 0}}));
  EXPECT_EQ((Segment{{-.4, 17}, {-9, 6}}), (Segment{{-.4, 17}, {-9, 6}}));

  // A difference in any part of the segments result in inequality.
  EXPECT_NE((Segment{{1, 2}, {0, 0}}), (Segment{{1, 2}, {0, 1}}));
  EXPECT_NE((Segment{{1, 2}, {0, 0}}), (Segment{{1, 2}, {17, 0}}));
  EXPECT_NE((Segment{{1, 2}, {0, 0}}), (Segment{{1, -2}, {0, 0}}));
  EXPECT_NE((Segment{{1, 2}, {0, 0}}), (Segment{{.5, 2}, {0, 0}}));

  // Segments with flipped endpoints are not considered equal.
  EXPECT_NE((Segment{{1, 2}, {0, 0}}), (Segment{{0, 0}, {1, 2}}));
}

TEST(SegmentTest, SegmentEq) {
  EXPECT_THAT((Segment{{1, 2}, {0, 0}}), SegmentEq(Segment{{1, 2}, {0, 0}}));
  EXPECT_THAT((Segment{{-.4, 17}, {-9, 6}}),
              SegmentEq(Segment{{-.4, 17}, {-9, 6}}));

  EXPECT_THAT((Segment{{1, 2}, {0, 0}}),
              Not(SegmentEq(Segment{{5, 12}, {2, 90}})));
  EXPECT_THAT((Segment{{1, 2}, {0, 0}}),
              Not(SegmentEq(Segment{{0, 0}, {1, 2}})));
}

TEST(SegmentTest, Vector) {
  // Typical cases.
  EXPECT_THAT((Segment{{0, 0}, {1, 1}}).Vector(), VecEq({1, 1}));
  EXPECT_THAT((Segment{{-4, 2}, {0, 5}}).Vector(), VecEq({4, 3}));
  EXPECT_THAT((Segment{{0, 1}, {-1, 3}}).Vector(), VecEq({-1, 2}));
  EXPECT_THAT((Segment{{3, 4}, {-1, -1}}).Vector(), VecEq({-4, -5}));
  EXPECT_THAT((Segment{{0.6, 1.9}, {-1.2, 3.3}}).Vector(), VecEq({-1.8, 1.4}));

  // // Horizontal segments.
  EXPECT_THAT((Segment{{1, 1}, {1, -3}}).Vector(), VecEq({0, -4}));
  EXPECT_THAT((Segment{{3, -2}, {3, 4}}).Vector(), VecEq({0, 6}));

  // // Vertical segments.
  EXPECT_THAT((Segment{{4, 1}, {5, 1}}).Vector(), VecEq({1, 0}));
  EXPECT_THAT((Segment{{-1, -5}, {-3, -5}}).Vector(), VecEq({-2, 0}));

  // // Degenerate segments.
  EXPECT_THAT((Segment{{1, -5}, {1, -5}}).Vector(), VecEq({0, 0}));
}

TEST(SegmentTest, Length) {
  // Typical cases.
  EXPECT_FLOAT_EQ(std::sqrt(2), (Segment{{0, 0}, {1, 1}}).Length());
  EXPECT_FLOAT_EQ(5, (Segment{{-4, 2}, {0, 5}}).Length());
  EXPECT_FLOAT_EQ(std::sqrt(5), (Segment{{0, 1}, {-1, 3}}).Length());
  EXPECT_FLOAT_EQ(std::sqrt(41), (Segment{{3, 4}, {-1, -1}}).Length());

  // // Horizontal segments.
  EXPECT_FLOAT_EQ(4, (Segment{{1, 1}, {1, -3}}).Length());
  EXPECT_FLOAT_EQ(6, (Segment{{3, -2}, {3, 4}}).Length());

  // // Vertical segments.
  EXPECT_FLOAT_EQ(1, (Segment{{4, 1}, {5, 1}}).Length());
  EXPECT_FLOAT_EQ(2, (Segment{{-1, -5}, {-3, -5}}).Length());

  // // Degenerate segments.
  EXPECT_FLOAT_EQ(0, (Segment{{1, -5}, {1, -5}}).Length());
}

TEST(SegmentTest, Midpoint) {
  // Typical cases.
  EXPECT_THAT((Segment{{0, 0}, {1, 1}}).Midpoint(), PointEq({.5, .5}));
  EXPECT_THAT((Segment{{-4, 2}, {0, 5}}).Midpoint(), PointEq({-2, 3.5}));
  EXPECT_THAT((Segment{{0, 1}, {-1, 3}}).Midpoint(), PointEq({-.5, 2}));
  EXPECT_THAT((Segment{{3, 4}, {-1, -1}}).Midpoint(), PointEq({1, 1.5}));
  EXPECT_THAT((Segment{{0.6, 1.9}, {-1.2, 3.3}}).Midpoint(),
              PointEq({-.3, 2.6}));

  // // Horizontal segments.
  EXPECT_THAT((Segment{{1, 1}, {1, -3}}).Midpoint(), PointEq({1, -1}));
  EXPECT_THAT((Segment{{3, -2}, {3, 4}}).Midpoint(), PointEq({3, 1}));

  // // Vertical segments.
  EXPECT_THAT((Segment{{4, 1}, {5, 1}}).Midpoint(), PointEq({4.5, 1}));
  EXPECT_THAT((Segment{{-1, -5}, {-3, -5}}).Midpoint(), PointEq({-2, -5}));

  // // Degenerate segments.
  EXPECT_THAT((Segment{{1, -5}, {1, -5}}).Midpoint(), PointEq({1, -5}));
}

TEST(SegmentTest, Lerp) {
  Segment test_segment = Segment{{6, 3}, {8, -5}};

  EXPECT_THAT(test_segment.Lerp(0), PointEq({6, 3}));
  EXPECT_THAT(test_segment.Lerp(1), PointEq({8, -5}));

  EXPECT_THAT(test_segment.Lerp(.2), PointEq({6.4, 1.4}));
  EXPECT_THAT(test_segment.Lerp(.5), PointEq({7, -1}));
  EXPECT_THAT(test_segment.Lerp(.9), PointEq({7.8, -4.2}));

  EXPECT_THAT(test_segment.Lerp(-1), PointEq({4, 11}));
  EXPECT_THAT(test_segment.Lerp(1.3), PointEq({8.6, -7.4}));
}

// Tests Segment interpolation, length, and midpoint invariants on finite
// segments (including no float overflow for ratios in [0, 1]).
void SegmentInterpolationProperties(Segment segment, float ratio) {
  EXPECT_THAT(segment.Midpoint(), IsFinitePoint());
  EXPECT_THAT(segment.Lerp(0.f), PointEq(segment.start));
  EXPECT_THAT(segment.Lerp(1.f), PointEq(segment.end));
  EXPECT_EQ(segment.Lerp(0.5f), segment.Midpoint());
  EXPECT_THAT(segment.Lerp(ratio), IsFinitePoint());
  float length = segment.Length();
  EXPECT_GE(length, 0.f);
  EXPECT_EQ(length, segment.Vector().Magnitude());

  if (segment.start == segment.end) {
    EXPECT_EQ(segment.Project(segment.start), std::nullopt);
    return;
  }
  EXPECT_THAT(segment.Project(segment.start), Optional(0.f));
  EXPECT_THAT(segment.Project(segment.end), Optional(1.f));

  // Keep coordinates below float overflow so `Length()` stays finite, and skip
  // segments that are tiny relative to coordinate magnitude or near subnormal
  // scale (where `Lerp()` rounding dominates).
  float max_coord = MaxAbsCoord(segment);
  if (max_coord <= 1e37f && length > 1e-4f * max_coord + 1e-18f) {
    EXPECT_THAT(segment.Project(segment.Lerp(ratio)),
                Optional(FloatNear(ratio, 1e-3f)));
  }
}
FUZZ_TEST(SegmentTest, SegmentInterpolationProperties)
    .WithDomains(FiniteSegment(), fuzztest::InRange(0.f, 1.f));

TEST(SegmentTest, Project) {
  Segment test_segment = Segment{{0, 0}, {1, 1}};

  // On the endpoints.
  EXPECT_THAT(test_segment.Project({0, 0}), Optional(FloatEq(0.0f)));
  EXPECT_THAT(test_segment.Project({1, 1}), Optional(FloatEq(1.0f)));

  // On the segment.
  EXPECT_THAT(test_segment.Project({0.1, 0.1}), Optional(FloatEq(0.1f)));
  EXPECT_THAT(test_segment.Project({0.6, 0.6}), Optional(FloatEq(0.6f)));

  // On the line, but past the ends of the segment.
  EXPECT_THAT(test_segment.Project({-1, -1}), Optional(FloatEq(-1.0f)));
  EXPECT_THAT(test_segment.Project({2, 2}), Optional(FloatEq(2.0f)));
  EXPECT_THAT(test_segment.Project({-10, -10}), Optional(FloatEq(-10.0f)));
  EXPECT_THAT(test_segment.Project({50, 50}), Optional(FloatEq(50.0f)));

  // Off to the side of the line.
  EXPECT_THAT(test_segment.Project({0, 1}), Optional(FloatEq(0.5f)));
  EXPECT_THAT(test_segment.Project({1, 0}), Optional(FloatEq(0.5f)));
  EXPECT_THAT(test_segment.Project({0.7, 0.2}), Optional(FloatEq(0.45f)));
}

TEST(SegmentTest, ProjectToDegenerateSegment) {
  // Degenerate segment.
  EXPECT_EQ(std::nullopt, (Segment{{2, 3}, {2, 3}}).Project({1, 1}));

  // This returns nullopt for degenerate segments even if the point equals the
  // endpoints or zeros differ only in sign.
  EXPECT_EQ(std::nullopt, (Segment{{2, 3}, {2, 3}}).Project({2, 3}));
  EXPECT_EQ(std::nullopt, (Segment{{0, -0.0f}, {-0.0f, 0}}).Project({1, 1}));
}

TEST(SegmentTest, ProjectNearCoincidentAvoidsIntermediateUnderflow) {
  constexpr float kDenormMin = std::numeric_limits<float>::denorm_min();
  constexpr float kInf = std::numeric_limits<float>::infinity();

  Segment tiny_diagonal{{0, 0}, {1e-23f, 1e-23f}};
  ASSERT_EQ(tiny_diagonal.Vector().MagnitudeSquared(), 0.0f);
  EXPECT_THAT(tiny_diagonal.Project({0, 0}), Optional(FloatEq(0.0f)));
  EXPECT_THAT(tiny_diagonal.Project({0.5e-23f, 0.5e-23f}),
              Optional(FloatEq(0.5f)));
  EXPECT_THAT(tiny_diagonal.Project({1e-23f, 1e-23f}), Optional(FloatEq(1.0f)));
  EXPECT_THAT(tiny_diagonal.Project({1, 1}), Optional(FloatEq(1e23f)));

  EXPECT_THAT((Segment{{0, 0}, {0, 1e-23f}}).Project({0, 0.5e-23f}),
              Optional(FloatEq(0.5f)));

  // Subnormal (nonzero) squared length would heavily quantize in float.
  Segment subnormal_sq_len{{0, 0}, {0, 4e-23f}};
  ASSERT_GT(subnormal_sq_len.Vector().MagnitudeSquared(), 0.0f);
  ASSERT_FALSE(std::isnormal(subnormal_sq_len.Vector().MagnitudeSquared()));
  EXPECT_THAT(subnormal_sq_len.Project({0, 2e-23f}), Optional(FloatEq(0.5f)));
  EXPECT_THAT(subnormal_sq_len.Project({0, 4.5e-23f}),
              Optional(FloatEq(1.125f)));

  // Subnormal or underflowing dot product with normal squared length.
  Segment tiny_normal_sq_len{{0, 0}, {0, 1e-15f}};
  ASSERT_TRUE(std::isnormal(tiny_normal_sq_len.Vector().MagnitudeSquared()));
  EXPECT_THAT(tiny_normal_sq_len.Project({0, 1e-25f}),
              Optional(FloatEq(1e-10f)));

  Segment dot_underflow{{0, 0}, {0, 1e-10f}};
  ASSERT_TRUE(std::isnormal(dot_underflow.Vector().MagnitudeSquared()));
  ASSERT_EQ(-1e-36f * dot_underflow.Vector().y, 0.0f);
  EXPECT_THAT(dot_underflow.Project({0, -1e-36f}), Optional(FloatEq(-1e-26f)));

  // Distinct subnormal endpoints remain strictly positive in double.
  EXPECT_THAT((Segment{{0, 0}, {0, 2 * kDenormMin}}).Project({0, kDenormMin}),
              Optional(FloatEq(0.5f)));
  EXPECT_THAT((Segment{{0, 0}, {kDenormMin, 0}}).Project({0, 0}),
              Optional(FloatEq(0.0f)));
  EXPECT_THAT((Segment{{0, 0}, {kDenormMin, 0}}).Project({kDenormMin, 0}),
              Optional(FloatEq(1.0f)));
  EXPECT_THAT((Segment{{0, 0}, {kDenormMin, 0}}).Project({1, 0}),
              Optional(kInf));
  EXPECT_THAT((Segment{{0, 0}, {kDenormMin, 0}}).Project({-1, 0}),
              Optional(-kInf));
}

TEST(SegmentTest, ProjectExtremeScaleAvoidsIntermediateOverflow) {
  constexpr float kMax = std::numeric_limits<float>::max();
  constexpr float kLowest = std::numeric_limits<float>::lowest();
  constexpr float kInf = std::numeric_limits<float>::infinity();

  // Both dot product and squared length overflow float to infinity.
  EXPECT_THAT((Segment{{0, 0}, {1e25f, 0}}).Project({0.5e25f, 0}),
              Optional(FloatEq(0.5f)));
  EXPECT_THAT((Segment{{0, 0}, {1e25f, 0}}).Project({1e25f, 0}),
              Optional(FloatEq(1.0f)));
  EXPECT_THAT((Segment{{-kMax, 0}, {kMax, 0}}).Project({0, 0}),
              Optional(FloatEq(0.5f)));
  EXPECT_THAT((Segment{{0, -kMax}, {0, kMax}}).Project({0, 0}),
              Optional(FloatEq(0.5f)));

  // Squared length overflows float while dot product stays finite.
  EXPECT_THAT((Segment{{0, 0}, {1e25f, 0}}).Project({1e13f, 0}),
              Optional(FloatEq(1e-12f)));

  // Dot product overflows float while squared length and ratio stay finite.
  EXPECT_THAT((Segment{{0, 0}, {1e10f, 0}}).Project({1e35f, 0}),
              Optional(FloatEq(1e25f)));

  // Dot product cancels (+inf) + (-inf) to NaN in float arithmetic.
  EXPECT_THAT((Segment{{0, 0}, {1e10f, -1e10f}}).Project({1e30f, 1e30f}),
              Optional(FloatEq(0.0f)));

  // Exact float max/lowest boundaries in the double fallback.
  EXPECT_THAT((Segment{{0, 0}, {1, 1}}).Project({kMax, kMax}),
              Optional(FloatEq(kMax)));
  EXPECT_THAT((Segment{{0, 0}, {1, 1}}).Project({kLowest, kLowest}),
              Optional(FloatEq(kLowest)));

  // True projection exceeds float range in the double fallback.
  EXPECT_THAT((Segment{{0, 0}, {0.75f, 0.75f}}).Project({kMax, kMax}),
              Optional(kInf));
  EXPECT_THAT((Segment{{0, 0}, {0.75f, 0.75f}}).Project({kLowest, kLowest}),
              Optional(-kInf));
}

TEST(SegmentTest, ClampedProjection) {
  constexpr float kDenormMin = std::numeric_limits<float>::denorm_min();
  Segment segment{{0, 0}, {2, 2}};
  EXPECT_FLOAT_EQ(segment.ClampedProjection({-1, -1}), 0.0f);
  EXPECT_FLOAT_EQ(segment.ClampedProjection({0, 0}), 0.0f);
  EXPECT_FLOAT_EQ(segment.ClampedProjection({0.5f, 0.5f}), 0.25f);
  EXPECT_FLOAT_EQ(segment.ClampedProjection({2, 2}), 1.0f);
  EXPECT_FLOAT_EQ(segment.ClampedProjection({5, 5}), 1.0f);

  // Degenerate segments return 0; infinite projections clamp to [0, 1].
  EXPECT_FLOAT_EQ((Segment{{2, 3}, {2, 3}}).ClampedProjection({10, 10}), 0.0f);
  EXPECT_FLOAT_EQ((Segment{{0, 0}, {kDenormMin, 0}}).ClampedProjection({-1, 0}),
                  0.0f);
  EXPECT_FLOAT_EQ((Segment{{0, 0}, {kDenormMin, 0}}).ClampedProjection({1, 0}),
                  1.0f);
  EXPECT_FLOAT_EQ((Segment{{0, 0}, {1e-23f, 1e-23f}})
                      .ClampedProjection({0.5e-23f, 0.5e-23f}),
                  0.5f);
}

void SegmentProjectProperties(Segment segment, Point point) {
  std::optional<float> projection = segment.Project(point);
  if (segment.start == segment.end) {
    EXPECT_EQ(projection, std::nullopt);
    return;
  }
  ASSERT_TRUE(projection.has_value());
  EXPECT_FALSE(std::isnan(*projection));

  // Check orthogonality across coordinates where `Length()` stays finite and
  // well above subnormal scale (so `Lerp()` rounding does not dominate).
  // Compute the dot product in double so this also covers
  // `Segment::Project()`'s double fallback path.
  double max_coord = std::max(MaxAbsCoord(segment), MaxAbsCoord(point));
  double length = segment.Length();
  if (max_coord <= 1e37 && length >= 1e-18 && std::isfinite(*projection)) {
    Point projected = segment.Lerp(*projection);
    double rx = static_cast<double>(projected.x) - point.x;
    double ry = static_cast<double>(projected.y) - point.y;
    double dx = static_cast<double>(segment.end.x) - segment.start.x;
    double dy = static_cast<double>(segment.end.y) - segment.start.y;
    EXPECT_NEAR(rx * dx + ry * dy, 0.0, 1e-5 * max_coord * length);
  }
}
FUZZ_TEST(SegmentTest, SegmentProjectProperties)
    .WithDomains(FiniteSegment(), FinitePoint());

}  // namespace
}  // namespace ink

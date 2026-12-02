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

#include "ink/strokes/internal/type_matchers.h"

#include <optional>
#include <tuple>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/container/inlined_vector.h"
#include "absl/strings/str_cat.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/internal/circle.h"
#include "ink/geometry/internal/test_matchers.h"
#include "ink/geometry/type_matchers.h"
#include "ink/strokes/internal/brush_tip_shape.h"
#include "ink/strokes/internal/brush_tip_state.h"
#include "ink/strokes/internal/modeled_stroke_input.h"
#include "ink/types/physical_distance.h"
#include "ink/types/type_matchers.h"

namespace ink::strokes_internal {
namespace {

using ::testing::AllOf;
using ::testing::Eq;
using ::testing::ExplainMatchResult;
using ::testing::Field;
using ::testing::FloatEq;
using ::testing::FloatNear;
using ::testing::Ge;
using ::testing::Le;
using ::testing::Matcher;
using ::testing::Optional;
using ::testing::PrintToString;
using ::testing::Property;

MATCHER_P(BrushTipStateEqMatcher, expected,
          absl::StrCat(negation ? "doesn't equal" : "equals",
                       " BrushTipState (expected: ", PrintToString(expected),
                       ")")) {
  return ExplainMatchResult(
      AllOf(Field("position", &BrushTipState::position,
                  PointEq(expected.position)),
            Field("width", &BrushTipState::width, FloatEq(expected.width)),
            Field("height", &BrushTipState::height, FloatEq(expected.height)),
            Field("corner_rounding", &BrushTipState::corner_rounding,
                  FloatEq(expected.corner_rounding)),
            Field("rotation", &BrushTipState::rotation,
                  AngleEq(expected.rotation)),
            Field("slant", &BrushTipState::slant, AngleEq(expected.slant)),
            Field("pinch", &BrushTipState::pinch, FloatEq(expected.pinch)),
            Field("hue_offset_in_full_turns",
                  &BrushTipState::hue_offset_in_full_turns,
                  FloatEq(expected.hue_offset_in_full_turns)),
            Field("chroma_multiplier", &BrushTipState::chroma_multiplier,
                  FloatEq(expected.chroma_multiplier)),
            Field("lightness_offset", &BrushTipState::lightness_offset,
                  FloatEq(expected.lightness_offset)),
            Field("opacity_multiplier", &BrushTipState::opacity_multiplier,
                  FloatEq(expected.opacity_multiplier))),
      arg, result_listener);
}
MATCHER_P2(BrushTipStateNearMatcher, expected, tolerance,
           absl::StrCat(negation ? "doesn't approximate equal"
                                 : "approximately equals",
                        " BrushTipState (expected: ", PrintToString(expected),
                        ", tolerance: ", tolerance, ")")) {
  return ExplainMatchResult(
      AllOf(Field("position", &BrushTipState::position,
                  PointNear(expected.position, tolerance)),
            Field("width", &BrushTipState::width,
                  FloatNear(expected.width, tolerance)),
            Field("height", &BrushTipState::height,
                  FloatNear(expected.height, tolerance)),
            Field("corner_rounding", &BrushTipState::corner_rounding,
                  FloatNear(expected.corner_rounding, tolerance)),
            Field("rotation", &BrushTipState::rotation,
                  AngleNear(expected.rotation, tolerance)),
            Field("slant", &BrushTipState::slant,
                  AngleNear(expected.slant, tolerance)),
            Field("pinch", &BrushTipState::pinch,
                  FloatNear(expected.pinch, tolerance)),
            Field("hue_offset_in_full_turns",
                  &BrushTipState::hue_offset_in_full_turns,
                  FloatNear(expected.hue_offset_in_full_turns, tolerance)),
            Field("chroma_multiplier", &BrushTipState::chroma_multiplier,
                  FloatNear(expected.chroma_multiplier, tolerance)),
            Field("lightness_offset", &BrushTipState::lightness_offset,
                  FloatNear(expected.lightness_offset, tolerance)),
            Field("opacity_multiplier", &BrushTipState::opacity_multiplier,
                  FloatNear(expected.opacity_multiplier, tolerance))),
      arg, result_listener);
}

MATCHER(ValidBrushTipStateMatcher,
        absl::StrCat(negation ? "isn't" : "is", " a valid BrushTipState")) {
  return ExplainMatchResult(
      AllOf(
          Field("width", &BrushTipState::width, Ge(0)),
          Field("height", &BrushTipState::height, Ge(0)),
          Field("corner_rounding", &BrushTipState::corner_rounding,
                AllOf(Ge(0), Le(1))),
          Field("rotation", &BrushTipState::rotation,
                AllOf(Ge(-kHalfTurn), Le(kHalfTurn))),
          Field("slant", &BrushTipState::slant,
                AllOf(Ge(-kQuarterTurn), Le(kQuarterTurn))),
          Field("pinch", &BrushTipState::pinch, AllOf(Ge(0), Le(1))),
          Field("paint_animation_progress_offset",
                &BrushTipState::paint_animation_progress_offset,
                AllOf(Ge(0), Le(2))),
          Field("hue_offset_in_full_turns",
                &BrushTipState::hue_offset_in_full_turns, AllOf(Ge(0), Le(1))),
          Field("chroma_multiplier", &BrushTipState::chroma_multiplier,
                AllOf(Ge(0), Le(2))),
          Field("lightness_offset", &BrushTipState::lightness_offset,
                AllOf(Ge(-1), Le(1))),
          Field("opacity_multiplier", &BrushTipState::opacity_multiplier,
                AllOf(Ge(0), Le(2)))),
      arg, result_listener);
}

MATCHER_P(BrushTipShapeEqMatcher, expected,
          absl::StrCat(negation ? "doesn't equal" : "equals",
                       " BrushTipShape (expected: ", PrintToString(expected),
                       ")")) {
  absl::InlinedVector<Matcher<geometry_internal::Circle>, 4> circle_matchers;
  for (const auto& c : expected.PerimeterCircles()) {
    circle_matchers.push_back(geometry_internal::CircleEq(c));
  }
  return ExplainMatchResult(
      AllOf(Property("Center", &BrushTipShape::Center,
                     PointEq(expected.Center())),
            Property("PerimeterCircles", &BrushTipShape::PerimeterCircles,
                     ElementsAreArray(circle_matchers))),
      arg, result_listener);
}
MATCHER_P2(BrushTipShapeNearMatcher, expected, tolerance,
           absl::StrCat(negation ? "doesn't approximately equal"
                                 : "approximately equals",
                        " BrushTipShape (expected: ", PrintToString(expected),
                        ", tolerance: ", tolerance, ")")) {
  absl::InlinedVector<Matcher<geometry_internal::Circle>, 4> circle_matchers;
  for (const auto& c : expected.PerimeterCircles()) {
    circle_matchers.push_back(geometry_internal::CircleNear(c, tolerance));
  }
  return ExplainMatchResult(
      AllOf(Property("Center", &BrushTipShape::Center,
                     PointNear(expected.Center(), tolerance)),
            Property("PerimeterCircles", &BrushTipShape::PerimeterCircles,
                     ElementsAreArray(circle_matchers))),
      arg, result_listener);
}

MATCHER_P(ModeledStrokeInputEqMatcher, expected,
          absl::StrCat(negation ? "doesn't equal" : "equals",
                       " ModeledStrokeInput (expected: ",
                       PrintToString(expected), ")")) {
  return ExplainMatchResult(
      AllOf(Field("position", &ModeledStrokeInput::position,
                  PointEq(expected.position)),
            Field("velocity", &ModeledStrokeInput::velocity,
                  VecEq(expected.velocity)),
            Field("traveled_distance", &ModeledStrokeInput::traveled_distance,
                  FloatEq(expected.traveled_distance)),
            Field("elapsed_time", &ModeledStrokeInput::elapsed_time,
                  Duration32Eq(expected.elapsed_time)),
            Field("pressure", &ModeledStrokeInput::pressure,
                  FloatEq(expected.pressure)),
            Field("tilt", &ModeledStrokeInput::tilt, AngleEq(expected.tilt)),
            Field("orientation", &ModeledStrokeInput::orientation,
                  AngleEq(expected.orientation)),
            Field("barrel_twist", &ModeledStrokeInput::barrel_twist,
                  AngleEq(expected.barrel_twist))),
      arg, result_listener);
}
MATCHER_P2(ModeledStrokeInputNearMatcher, expected, tolerance,
           absl::StrCat(negation ? "doesn't approximately equal"
                                 : "approximately equals",
                        " ModeledStrokeInput (expected: ",
                        PrintToString(expected), ", tolerance: ", tolerance,
                        ")")) {
  return ExplainMatchResult(
      AllOf(Field("position", &ModeledStrokeInput::position,
                  PointNear(expected.position, tolerance)),
            Field("velocity", &ModeledStrokeInput::velocity,
                  VecNear(expected.velocity, tolerance)),
            Field("traveled_distance", &ModeledStrokeInput::traveled_distance,
                  FloatNear(expected.traveled_distance, tolerance)),
            Field("elapsed_time", &ModeledStrokeInput::elapsed_time,
                  Duration32Near(expected.elapsed_time, tolerance)),
            Field("pressure", &ModeledStrokeInput::pressure,
                  FloatNear(expected.pressure, tolerance)),
            Field("tilt", &ModeledStrokeInput::tilt,
                  AngleNear(expected.tilt, tolerance)),
            Field("orientation", &ModeledStrokeInput::orientation,
                  NormalizedAngleNear(expected.orientation, tolerance)),
            Field("barrel_twist", &ModeledStrokeInput::barrel_twist,
                  NormalizedAngleNear(expected.barrel_twist, tolerance))),
      arg, result_listener);
}

MATCHER(ModeledStrokeInputPointwiseEqMatcher, "") {
  return ExplainMatchResult(ModeledStrokeInputEq(std::get<1>(arg)),
                            std::get<0>(arg), result_listener);
}

MATCHER_P(InputMetricsEqMatcher, expected,
          absl::StrCat(negation ? "doesn't equal" : "equals",
                       " InputMetrics (expected: ", PrintToString(expected),
                       ")")) {
  return ExplainMatchResult(
      AllOf(Field("traveled_distance", &InputMetrics::traveled_distance,
                  FloatEq(expected.traveled_distance)),
            Field("elapsed_time", &InputMetrics::elapsed_time,
                  Duration32Eq(expected.elapsed_time))),
      arg, result_listener);
}

MATCHER_P(InputModelerStateEqMatcher, expected,
          absl::StrCat(negation ? "doesn't equal" : "equals",
                       " InputModelerState (expected: ",
                       PrintToString(expected), ")")) {
  Matcher<std::optional<PhysicalDistance>> stroke_unit_length_matcher =
      expected.stroke_unit_length.has_value()
          ? Matcher<std::optional<PhysicalDistance>>(
                Optional(PhysicalDistanceEq(*expected.stroke_unit_length)))
          : Eq(std::nullopt);
  return ExplainMatchResult(
      AllOf(
          Field("tool_type", &InputModelerState::tool_type,
                Eq(expected.tool_type)),
          Field("stroke_unit_length", &InputModelerState::stroke_unit_length,
                stroke_unit_length_matcher),
          Field("real_input_metrics", &InputModelerState::real_input_metrics,
                InputMetricsEq(expected.real_input_metrics)),
          Field("full_input_metrics", &InputModelerState::full_input_metrics,
                InputMetricsEq(expected.full_input_metrics)),
          Field("complete_elapsed_time",
                &InputModelerState::complete_elapsed_time,
                Duration32Eq(expected.complete_elapsed_time)),
          Field("stable_input_count", &InputModelerState::stable_input_count,
                Eq(expected.stable_input_count)),
          Field("real_input_count", &InputModelerState::real_input_count,
                Eq(expected.real_input_count)),
          Field("inputs_are_finished", &InputModelerState::inputs_are_finished,
                Eq(expected.inputs_are_finished))),
      arg, result_listener);
}

}  // namespace

Matcher<BrushTipState> BrushTipStateEq(const BrushTipState& expected) {
  return BrushTipStateEqMatcher(expected);
}
Matcher<BrushTipState> BrushTipStateNear(const BrushTipState& expected,
                                         float tolerance) {
  return BrushTipStateNearMatcher(expected, tolerance);
}
Matcher<BrushTipState> IsValidBrushTipState() {
  return ValidBrushTipStateMatcher();
}
Matcher<BrushTipShape> BrushTipShapeEq(const BrushTipShape& expected) {
  return BrushTipShapeEqMatcher(expected);
}
Matcher<BrushTipShape> BrushTipShapeNear(const BrushTipShape& expected,
                                         float tolerance) {
  return BrushTipShapeNearMatcher(expected, tolerance);
}
Matcher<ModeledStrokeInput> ModeledStrokeInputEq(
    const ModeledStrokeInput& expected) {
  return ModeledStrokeInputEqMatcher(expected);
}
Matcher<std::tuple<ModeledStrokeInput, ModeledStrokeInput>>
ModeledStrokeInputEq() {
  return ModeledStrokeInputPointwiseEqMatcher();
}
Matcher<ModeledStrokeInput> ModeledStrokeInputNear(
    const ModeledStrokeInput& expected, float tolerance) {
  return ModeledStrokeInputNearMatcher(expected, tolerance);
}
Matcher<InputMetrics> InputMetricsEq(const InputMetrics& expected) {
  return InputMetricsEqMatcher(expected);
}
Matcher<InputModelerState> InputModelerStateEq(
    const InputModelerState& expected) {
  return InputModelerStateEqMatcher(expected);
}

}  // namespace ink::strokes_internal

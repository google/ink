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

#include "ink/strokes/internal/brush_tip_modeler_helpers.h"

#include <cmath>
#include <limits>
#include <optional>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/types/span.h"
#include "ink/brush/brush_behavior.h"
#include "ink/brush/brush_tip.h"
#include "ink/brush/easing_function.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/type_matchers.h"
#include "ink/geometry/vec.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/internal/brush_tip_state.h"
#include "ink/strokes/internal/easing_implementation.h"
#include "ink/strokes/internal/modeled_stroke_input.h"
#include "ink/strokes/internal/noise_generator.h"
#include "ink/strokes/internal/type_matchers.h"
#include "ink/types/duration.h"
#include "ink/types/physical_distance.h"
#include "ink/types/type_matchers.h"

namespace ink::strokes_internal {
namespace {

using ::testing::ElementsAre;
using ::testing::FloatEq;
using ::testing::FloatNear;
using ::testing::IsEmpty;

constexpr float kFloatMax = std::numeric_limits<float>::max();
constexpr float kInfinity = std::numeric_limits<float>::infinity();

MATCHER(NullNodeValueMatcher, "") { return IsNullBehaviorNodeValue(arg); }

class ProcessBehaviorNodeTest : public ::testing::Test {
 protected:
  InputModelerState input_modeler_state_;
  ModeledStrokeInput current_input_;
  std::vector<float> stack_;
  BehaviorNodeContext context_ = {
      .input_modeler_state = input_modeler_state_,
      .current_input = current_input_,
      .brush_size = 1,
      .stack = stack_,
  };
};

TEST_F(ProcessBehaviorNodeTest, SourceNodeNormalizedPressure) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kNormalizedPressure,
      .source_value_range = {0, 1},
  };

  current_input_.pressure = 0.75f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.75f));

  // If pressure data is missing, the source node emits a null value.
  stack_.clear();
  current_input_.pressure = StrokeInput::kNoPressure;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeTiltInRadians) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kTiltInRadians,
      .source_value_range = {0, Angle::Degrees(90).ValueInRadians()},
  };

  current_input_.tilt = Angle::Degrees(30);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(1.0f / 3.0f, 1e-5)));

  // If tilt data is missing, the source node emits a null value.
  stack_.clear();
  current_input_.tilt = StrokeInput::kNoTilt;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeTiltXInRadians) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kTiltXInRadians,
      .source_value_range = {Angle::Degrees(-90).ValueInRadians(),
                             Angle::Degrees(90).ValueInRadians()},
  };

  current_input_.tilt = Angle::Degrees(30);
  current_input_.orientation = Angle::Degrees(60);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.589f, 0.001f)));

  // If tilt or orientation data is missing, the source node emits a null value.
  stack_.clear();
  current_input_.tilt = StrokeInput::kNoTilt;
  current_input_.orientation = Angle::Degrees(45);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));

  stack_.clear();
  current_input_.tilt = Angle::Degrees(45);
  current_input_.orientation = StrokeInput::kNoOrientation;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeTiltYInRadians) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kTiltYInRadians,
      .source_value_range = {Angle::Degrees(-90).ValueInRadians(),
                             Angle::Degrees(90).ValueInRadians()},
  };

  current_input_.tilt = Angle::Degrees(30);
  current_input_.orientation = Angle::Degrees(60);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.648f, 0.001f)));

  // If tilt or orientation data is missing, the source node emits a null value.
  stack_.clear();
  current_input_.tilt = StrokeInput::kNoTilt;
  current_input_.orientation = Angle::Degrees(45);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));

  stack_.clear();
  current_input_.tilt = Angle::Degrees(45);
  current_input_.orientation = StrokeInput::kNoOrientation;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeOrientationInRadians) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kOrientationInRadians,
      .source_value_range = {0, Angle::Degrees(360).ValueInRadians()},
  };

  current_input_.tilt = StrokeInput::kNoTilt;
  current_input_.orientation = Angle::Degrees(270);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.75f, 1e-5)));

  // If orientation data is missing, the source node emits a null value.
  stack_.clear();
  current_input_.orientation = StrokeInput::kNoOrientation;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));

  // If tilt is zero (vertical), then the stylus orientation is undefined (even
  // if orientation data is present), so the source node emits a null value.
  stack_.clear();
  current_input_.tilt = Angle::Degrees(0);
  current_input_.orientation = Angle::Degrees(270);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeOrientationAboutZeroInRadians) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kOrientationAboutZeroInRadians,
      .source_value_range = {Angle::Degrees(-180).ValueInRadians(),
                             Angle::Degrees(180).ValueInRadians()},
  };

  current_input_.tilt = StrokeInput::kNoTilt;
  current_input_.orientation = Angle::Degrees(270);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.25f, 1e-5)));

  // If orientation data is missing, the source node emits a null value.
  stack_.clear();
  current_input_.orientation = StrokeInput::kNoOrientation;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));

  // If tilt is zero (vertical), then the stylus orientation is undefined (even
  // if orientation data is present), so the source node emits a null value.
  stack_.clear();
  current_input_.tilt = Angle::Degrees(0);
  current_input_.orientation = Angle::Degrees(270);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeBarrelTwistInRadians) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kBarrelTwistInRadians,
      .source_value_range = {0, Angle::Degrees(360).ValueInRadians()},
  };

  current_input_.barrel_twist = Angle::Degrees(270);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.75f, 1e-5)));

  // If barrel twist data is missing, the source node emits a null value.
  stack_.clear();
  current_input_.barrel_twist = StrokeInput::kNoBarrelTwist;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeBarrelTwistAboutZeroInRadians) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kBarrelTwistAboutZeroInRadians,
      .source_value_range = {Angle::Degrees(-180).ValueInRadians(),
                             Angle::Degrees(180).ValueInRadians()},
  };

  current_input_.barrel_twist = Angle::Degrees(270);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.25f, 1e-5)));

  // If barrel twist data is missing, the source node emits a null value.
  stack_.clear();
  current_input_.barrel_twist = StrokeInput::kNoBarrelTwist;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeSpeedInMultiplesOfBrushSizePerSecond) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kSpeedInMultiplesOfBrushSizePerSecond,
      .source_value_range = {0, 1},
  };

  context_.brush_size = 10.0f;
  current_input_.velocity = {-3.0f, 4.0f};  // speed is 5 stroke units/s
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.5f, 1e-5)));

  stack_.clear();
  context_.brush_size = 20.0f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.25f, 1e-5)));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeVelocityXInMultiplesOfBrushSizePerSecond) {
  BrushBehavior::SourceNode source_node = {
      .source =
          BrushBehavior::Source::kVelocityXInMultiplesOfBrushSizePerSecond,
      .source_value_range = {-1, 1},
  };

  context_.brush_size = 10.0f;
  current_input_.velocity = {6.0f, 4.0f};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.8f, 1e-5)));

  stack_.clear();
  current_input_.velocity = {-6.0f, 4.0f};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.2f, 1e-5)));

  stack_.clear();
  context_.brush_size = 20.0f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.35f, 1e-5)));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeVelocityYInMultiplesOfBrushSizePerSecond) {
  BrushBehavior::SourceNode source_node = {
      .source =
          BrushBehavior::Source::kVelocityYInMultiplesOfBrushSizePerSecond,
      .source_value_range = {-1, 1},
  };

  context_.brush_size = 10.0f;
  current_input_.velocity = {6.0f, 4.0f};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.7f, 1e-5)));

  stack_.clear();
  current_input_.velocity = {6.0f, -4.0f};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.3f, 1e-5)));

  stack_.clear();
  context_.brush_size = 20.0f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.4f, 1e-5)));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeDirectionInRadians) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kDirectionInRadians,
      .source_value_range = {0, Angle::Degrees(360).ValueInRadians()},
  };

  current_input_.velocity = Vec::UnitVecWithDirection(Angle::Degrees(-60));
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(5.0f / 6.0f, 1e-5)));

  // If the direction is undefined, the source node emits a null value.
  stack_.clear();
  current_input_.velocity = Vec();
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeDirectionAboutZeroInRadians) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kDirectionAboutZeroInRadians,
      .source_value_range = {Angle::Degrees(-180).ValueInRadians(),
                             Angle::Degrees(180).ValueInRadians()},
  };

  current_input_.velocity = Vec::UnitVecWithDirection(Angle::Degrees(-60));
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(1.0f / 3.0f, 1e-5)));

  // If the direction is undefined, the source node emits a null value.
  stack_.clear();
  current_input_.velocity = Vec();
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeNormalizedDirectionX) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kNormalizedDirectionX,
      .source_value_range = {-1, 1},
  };

  current_input_.velocity = Vec::UnitVecWithDirection(Angle::Degrees(-60));
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.75f, 1e-5)));

  // If the direction is undefined, the source node emits a null value.
  stack_.clear();
  current_input_.velocity = Vec();
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeNormalizedDirectionY) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kNormalizedDirectionY,
      .source_value_range = {-1, 1},
  };

  current_input_.velocity = Vec::UnitVecWithDirection(Angle::Degrees(-150));
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.25f, 1e-5)));

  // If the direction is undefined, the source node emits a null value.
  stack_.clear();
  current_input_.velocity = Vec();
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeDistanceTraveledInMultiplesOfBrushSize) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kDistanceTraveledInMultiplesOfBrushSize,
      .source_value_range = {0, 10},
  };
  context_.brush_size = 3;
  current_input_.traveled_distance = 15;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.5f));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeTimeOfInputInSeconds) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kTimeOfInputInSeconds,
      .source_value_range = {0, 10},
  };
  current_input_.elapsed_time = Duration32::Seconds(7.5);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.75f));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeTimeFromInputToStrokeEndInSeconds) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kTimeFromInputToStrokeEndInSeconds,
      .source_value_range = {0, 10},
  };
  current_input_.elapsed_time = Duration32::Seconds(4);
  // Until stroke inputs are finished, measure from `input.elapsed_time` to
  // `complete_elapsed_time`, so that the source value continues to smoothly
  // advance even if new inputs aren't arriving.
  input_modeler_state_.full_input_metrics.elapsed_time = Duration32::Seconds(6);
  input_modeler_state_.complete_elapsed_time = Duration32::Seconds(6.5);
  input_modeler_state_.inputs_are_finished = false;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.25f));
  // Once stroke inputs are finished, measure from `input.elapsed_time` to
  // `full_input_metrics.elapsed_time` instead.
  stack_.clear();
  input_modeler_state_.full_input_metrics.elapsed_time = Duration32::Seconds(9);
  input_modeler_state_.complete_elapsed_time = Duration32::Seconds(10.5);
  input_modeler_state_.inputs_are_finished = true;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.5f));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodePredictedDistanceTraveledInMultiplesOfBrushSize) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::
          kPredictedDistanceTraveledInMultiplesOfBrushSize,
      .source_value_range = {0, 10},
  };
  context_.brush_size = 3;
  current_input_.traveled_distance = 15;
  input_modeler_state_.real_input_metrics.traveled_distance = 9;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.2f));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodePredictedTimeElapsedInSeconds) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kPredictedTimeElapsedInSeconds,
      .source_value_range = {0, 10},
  };
  current_input_.elapsed_time = Duration32::Seconds(15);
  input_modeler_state_.real_input_metrics.elapsed_time = Duration32::Seconds(9);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.6f));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeDistanceRemainingInMultiplesOfBrushSize) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kDistanceRemainingInMultiplesOfBrushSize,
      .source_value_range = {0, 10},
  };
  context_.brush_size = 3;
  current_input_.traveled_distance = 9;
  input_modeler_state_.full_input_metrics.traveled_distance = 15;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.2f));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeTimeSinceInputInSeconds) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kTimeSinceInputInSeconds,
      .source_value_range = {0, 10},
  };
  current_input_.elapsed_time = Duration32::Seconds(3);
  input_modeler_state_.complete_elapsed_time = Duration32::Seconds(5);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.2f));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeTimeSinceStrokeEndInSeconds) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kTimeSinceStrokeEndInSeconds,
      .source_value_range = {0, 10},
  };

  // If `inputs_are_finished` is still `false`, the source node emits zero.
  input_modeler_state_.full_input_metrics.elapsed_time = Duration32::Seconds(3);
  input_modeler_state_.complete_elapsed_time = Duration32::Seconds(5);
  input_modeler_state_.inputs_are_finished = false;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.0f));

  // Once `inputs_are_finished` is `true`, the source node emits its value.
  stack_.clear();
  input_modeler_state_.inputs_are_finished = true;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.2f));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeAccelerationInMultiplesOfBrushSizePerSecondSquared) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::
          kAccelerationInMultiplesOfBrushSizePerSecondSquared,
      .source_value_range = {0, 100},
  };
  context_.brush_size = 10;
  current_input_.acceleration = {300, -400};  // accel is 500 stroke units/s²
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.5f));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeAccelerationXInMultiplesOfBrushSizePerSecondSquared) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::
          kAccelerationXInMultiplesOfBrushSizePerSecondSquared,
      .source_value_range = {0, 100},
  };
  context_.brush_size = 10;
  current_input_.acceleration = {300, -400};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.3f));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeAccelerationYInMultiplesOfBrushSizePerSecondSquared) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::
          kAccelerationYInMultiplesOfBrushSizePerSecondSquared,
      .source_value_range = {0, -100},
  };
  context_.brush_size = 10;
  current_input_.acceleration = {300, -400};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.4f));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeAccelerationForwardInMultiplesOfBrushSizePerSecondSquared) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::
          kAccelerationForwardInMultiplesOfBrushSizePerSecondSquared,
      .source_value_range = {0, 100},
  };

  context_.brush_size = 10;
  current_input_.velocity = {8, 8};
  current_input_.acceleration = {500, 0};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.25f * std::sqrtf(2), 1e-5)));

  stack_.clear();
  current_input_.velocity = {8, 0};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.5f));

  stack_.clear();
  current_input_.velocity = {0, 8};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.0f));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeAccelerationLateralInMultiplesOfBrushSizePerSecondSquared) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::
          kAccelerationLateralInMultiplesOfBrushSizePerSecondSquared,
      .source_value_range = {-100, 100},
  };

  context_.brush_size = 10;
  current_input_.velocity = {8, 0};
  current_input_.acceleration = {0, 500};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.75f));

  stack_.clear();
  current_input_.velocity = {-8, 0};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.25f));

  stack_.clear();
  current_input_.velocity = {0, 8};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.5f));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeSpeedInCentimetersPerSecond) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kSpeedInCentimetersPerSecond,
      .source_value_range = {0, 1},
  };

  input_modeler_state_.stroke_unit_length = PhysicalDistance::Centimeters(0.1f);
  current_input_.velocity = {-3.0f, 4.0f};  // speed is 5 stroke units/s
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.5f, 1e-5)));

  // If `stroke_unit_length` is indeterminate, the source node emits a null
  // value.
  stack_.clear();
  input_modeler_state_.stroke_unit_length = std::nullopt;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeVelocityXInCentimetersPerSecond) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kVelocityXInCentimetersPerSecond,
      .source_value_range = {-1, 1},
  };

  input_modeler_state_.stroke_unit_length = PhysicalDistance::Centimeters(0.1f);
  current_input_.velocity = {6.0f, 4.0f};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.8f, 1e-5)));

  stack_.clear();
  current_input_.velocity = {-6.0f, 4.0f};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.2f, 1e-5)));

  stack_.clear();
  input_modeler_state_.stroke_unit_length =
      PhysicalDistance::Centimeters(0.05f);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.35f, 1e-5)));

  // If `stroke_unit_length` is indeterminate, the source node emits a null
  // value.
  stack_.clear();
  input_modeler_state_.stroke_unit_length = std::nullopt;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeVelocityYInCentimetersPerSecond) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kVelocityYInCentimetersPerSecond,
      .source_value_range = {-1, 1},
  };

  input_modeler_state_.stroke_unit_length = PhysicalDistance::Centimeters(0.1f);
  current_input_.velocity = {6.0f, 4.0f};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.7f, 1e-5)));

  stack_.clear();
  current_input_.velocity = {6.0f, -4.0f};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.3f, 1e-5)));

  stack_.clear();
  input_modeler_state_.stroke_unit_length =
      PhysicalDistance::Centimeters(0.05f);
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.4f, 1e-5)));

  // If `stroke_unit_length` is indeterminate, the source node emits a null
  // value.
  stack_.clear();
  input_modeler_state_.stroke_unit_length = std::nullopt;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeDistanceTraveledInCentimeters) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kDistanceTraveledInCentimeters,
      .source_value_range = {0, 10},
  };

  input_modeler_state_.stroke_unit_length = PhysicalDistance::Centimeters(0.1f);
  current_input_.traveled_distance = 40;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.4f, 1e-5)));

  // If `stroke_unit_length` is indeterminate, the source node emits a null
  // value.
  stack_.clear();
  input_modeler_state_.stroke_unit_length = std::nullopt;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodePredictedDistanceTraveledInCentimeters) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kPredictedDistanceTraveledInCentimeters,
      .source_value_range = {0, 1},
  };

  input_modeler_state_.stroke_unit_length = PhysicalDistance::Centimeters(0.1f);
  current_input_.traveled_distance = 50;
  input_modeler_state_.real_input_metrics.traveled_distance = 46;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.4f, 1e-5)));

  // If `stroke_unit_length` is indeterminate, the source node emits a null
  // value.
  stack_.clear();
  input_modeler_state_.stroke_unit_length = std::nullopt;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeAccelerationInCentimetersPerSecondSquared) {
  BrushBehavior::SourceNode source_node = {
      .source =
          BrushBehavior::Source::kAccelerationInCentimetersPerSecondSquared,
      .source_value_range = {0, 100},
  };

  input_modeler_state_.stroke_unit_length = PhysicalDistance::Centimeters(0.1f);
  current_input_.acceleration = {300, -400};  // accel is 500 stroke units/s²
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.5f, 1e-5)));

  // If `stroke_unit_length` is indeterminate, the source node emits a null
  // value.
  stack_.clear();
  input_modeler_state_.stroke_unit_length = std::nullopt;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeAccelerationXInCentimetersPerSecondSquared) {
  BrushBehavior::SourceNode source_node = {
      .source =
          BrushBehavior::Source::kAccelerationXInCentimetersPerSecondSquared,
      .source_value_range = {0, 100},
  };

  input_modeler_state_.stroke_unit_length = PhysicalDistance::Centimeters(0.1f);
  current_input_.acceleration = {300, -400};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.3f, 1e-5)));

  // If `stroke_unit_length` is indeterminate, the source node emits a null
  // value.
  stack_.clear();
  input_modeler_state_.stroke_unit_length = std::nullopt;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeAccelerationYInCentimetersPerSecondSquared) {
  BrushBehavior::SourceNode source_node = {
      .source =
          BrushBehavior::Source::kAccelerationYInCentimetersPerSecondSquared,
      .source_value_range = {0, -100},
  };

  input_modeler_state_.stroke_unit_length = PhysicalDistance::Centimeters(0.1f);
  current_input_.acceleration = {300, -400};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.4f, 1e-5)));

  // If `stroke_unit_length` is indeterminate, the source node emits a null
  // value.
  stack_.clear();
  input_modeler_state_.stroke_unit_length = std::nullopt;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeAccelerationForwardInCentimetersPerSecondSquared) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::
          kAccelerationForwardInCentimetersPerSecondSquared,
      .source_value_range = {0, 100},
  };

  input_modeler_state_.stroke_unit_length = PhysicalDistance::Centimeters(0.1f);
  current_input_.velocity = {8, 8};
  current_input_.acceleration = {500, 0};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.25f * std::sqrtf(2), 1e-5)));

  stack_.clear();
  current_input_.velocity = {8, 0};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.5f, 1e-5)));

  stack_.clear();
  current_input_.velocity = {0, 8};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.0f, 1e-5)));

  // If `stroke_unit_length` is indeterminate, the source node emits a null
  // value.
  stack_.clear();
  input_modeler_state_.stroke_unit_length = std::nullopt;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeAccelerationLateralInCentimetersPerSecondSquared) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::
          kAccelerationLateralInCentimetersPerSecondSquared,
      .source_value_range = {-100, 100},
  };

  input_modeler_state_.stroke_unit_length = PhysicalDistance::Centimeters(0.1f);
  current_input_.velocity = {8, 0};
  current_input_.acceleration = {0, 500};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.75f, 1e-5)));

  stack_.clear();
  current_input_.velocity = {-8, 0};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.25f, 1e-5)));

  stack_.clear();
  current_input_.velocity = {0, 8};
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.5f, 1e-5)));

  // If `stroke_unit_length` is indeterminate, the source node emits a null
  // value.
  stack_.clear();
  input_modeler_state_.stroke_unit_length = std::nullopt;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeDistanceRemainingAsFractionOfStrokeLength) {
  BrushBehavior::SourceNode source_node = {
      .source =
          BrushBehavior::Source::kDistanceRemainingAsFractionOfStrokeLength,
      .source_value_range = {0, 1},
  };

  current_input_.traveled_distance = 3.0f;
  input_modeler_state_.full_input_metrics.traveled_distance = 12.0f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.75f));
}

TEST_F(ProcessBehaviorNodeTest,
       SourceNodeDistanceRemainingAsFractionOfStrokeLengthZeroLength) {
  BrushBehavior::SourceNode source_node = {
      .source =
          BrushBehavior::Source::kDistanceRemainingAsFractionOfStrokeLength,
      .source_value_range = {0, 1},
  };

  // If there is zero distance remaining out of total stroke length of zero,
  // then the fraction of distance remaining isn't well-defined (0/0), so we
  // arbitrarily define that as 0% distance remaining.
  current_input_.traveled_distance = 0.0f;
  input_modeler_state_.full_input_metrics.traveled_distance = 0.0f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.0f));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeDistanceRemainingInCentimeters) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kDistanceRemainingInCentimeters,
      .source_value_range = {0, 10},
  };

  input_modeler_state_.stroke_unit_length = PhysicalDistance::Centimeters(0.5f);
  current_input_.traveled_distance = 4.0f;
  input_modeler_state_.full_input_metrics.traveled_distance = 12.0f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.4f, 1e-5)));

  // If `stroke_unit_length` is indeterminate, the source node emits a null
  // value.
  stack_.clear();
  input_modeler_state_.stroke_unit_length = std::nullopt;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeOutOfRangeClamp) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kNormalizedPressure,
      .source_out_of_range_behavior = BrushBehavior::OutOfRange::kClamp,
      .source_value_range = {0.2, 0.6},
  };

  current_input_.pressure = 0.3f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.25f, 1e-5)));

  stack_.clear();
  current_input_.pressure = 0.1f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.0f, 1e-5)));

  stack_.clear();
  current_input_.pressure = 0.7f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(1.0f, 1e-5)));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeOutOfRangeRepeat) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kNormalizedPressure,
      .source_out_of_range_behavior = BrushBehavior::OutOfRange::kRepeat,
      .source_value_range = {0.2, 0.6},
  };

  current_input_.pressure = 0.3f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.25f, 1e-5)));

  stack_.clear();
  current_input_.pressure = 0.1f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.75f, 1e-5)));

  stack_.clear();
  current_input_.pressure = 0.7f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.25f, 1e-5)));
}

TEST_F(ProcessBehaviorNodeTest, SourceNodeOutOfRangeMirror) {
  BrushBehavior::SourceNode source_node = {
      .source = BrushBehavior::Source::kNormalizedPressure,
      .source_out_of_range_behavior = BrushBehavior::OutOfRange::kMirror,
      .source_value_range = {0.2, 0.6},
  };

  current_input_.pressure = 0.3f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.25f, 1e-5)));

  stack_.clear();
  current_input_.pressure = 0.1f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.25f, 1e-5)));

  stack_.clear();
  current_input_.pressure = 0.7f;
  ProcessBehaviorNode(source_node, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.75f, 1e-5)));
}

TEST_F(ProcessBehaviorNodeTest, ConstantNode) {
  ProcessBehaviorNode(BrushBehavior::ConstantNode{.value = 0.75f}, context_);
  EXPECT_THAT(stack_, ElementsAre(0.75f));
  ProcessBehaviorNode(BrushBehavior::ConstantNode{.value = -0.5f}, context_);
  EXPECT_THAT(stack_, ElementsAre(0.75f, -0.5f));
}

TEST_F(ProcessBehaviorNodeTest, NoiseNodeDistanceInCentimeters) {
  NoiseGenerator reference_generator(12345);
  // Set the node up to use a copy of the reference generator.
  std::vector<NoiseGenerator> generators = {reference_generator};
  context_.noise_generators = absl::MakeSpan(generators);
  input_modeler_state_.stroke_unit_length = PhysicalDistance::Centimeters(0.1);
  context_.previous_input_metrics = InputMetrics{.traveled_distance = 0};
  NoiseNodeImplementation noise_impl = {
      .generator_index = 0,
      .vary_over = BrushBehavior::ProgressDomain::kDistanceInCentimeters,
      .base_period = 3.0,
  };

  // The noise node has a base period of 3cm, and we've set the length of one
  // stroke unit to 0.1cm above, so the base period is 30 stroke units.  After a
  // traveled distance equal to 75% of the base period (that is, 22.5 stroke
  // units), we should get the same random output as the reference generator
  // gives for an input of 0.75.
  current_input_.traveled_distance = 22.5f;
  ProcessBehaviorNode(noise_impl, context_);
  reference_generator.AdvanceInputBy(0.75f);
  EXPECT_THAT(stack_,
              ElementsAre(FloatEq(reference_generator.CurrentOutputValue())));
}

TEST_F(ProcessBehaviorNodeTest,
       NoiseNodeDistanceInCentimetersWithNoStrokeUnitLength) {
  std::vector<NoiseGenerator> generators = {NoiseGenerator(23456)};
  context_.noise_generators = absl::MakeSpan(generators);
  input_modeler_state_.stroke_unit_length = std::nullopt;
  context_.previous_input_metrics = InputMetrics{.traveled_distance = 0};
  NoiseNodeImplementation noise_impl = {
      .generator_index = 0,
      .vary_over = BrushBehavior::ProgressDomain::kDistanceInCentimeters,
      .base_period = 3.0,
  };

  // Since there's no mapping set between stroke units and physical units, the
  // noise node should return null.
  current_input_.traveled_distance = 22.5f;
  ProcessBehaviorNode(noise_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, NoiseNodeDistanceInMultiplesOfBrushSize) {
  NoiseGenerator reference_generator(34567);
  // Set the node up to use a copy of the reference generator.
  std::vector<NoiseGenerator> generators = {reference_generator};
  context_.noise_generators = absl::MakeSpan(generators);
  context_.brush_size = 10;
  context_.previous_input_metrics = InputMetrics{.traveled_distance = 0};
  NoiseNodeImplementation noise_impl = {
      .generator_index = 0,
      .vary_over =
          BrushBehavior::ProgressDomain::kDistanceInMultiplesOfBrushSize,
      .base_period = 3.0,
  };

  // After a traveled distance equal to 75% of the base period, we should get
  // the same random output as the reference generator gives for an input of
  // 0.75.
  current_input_.traveled_distance = 22.5f;
  ProcessBehaviorNode(noise_impl, context_);
  reference_generator.AdvanceInputBy(0.75f);
  EXPECT_THAT(stack_,
              ElementsAre(FloatEq(reference_generator.CurrentOutputValue())));
}

TEST_F(ProcessBehaviorNodeTest, NoiseNodeTimeInSeconds) {
  NoiseGenerator reference_generator(45678);
  // Set the node up to use a copy of the reference generator.
  std::vector<NoiseGenerator> generators = {reference_generator};
  context_.noise_generators = absl::MakeSpan(generators);
  context_.previous_input_metrics = InputMetrics{
      .elapsed_time = Duration32::Zero(),
  };
  NoiseNodeImplementation noise_impl = {
      .generator_index = 0,
      .vary_over = BrushBehavior::ProgressDomain::kTimeInSeconds,
      .base_period = 3.0,
  };

  // After an elapsed time equal to 75% of the base period, we should get the
  // same random output as the reference generator gives for an input of 0.75.
  current_input_.elapsed_time = Duration32::Seconds(2.25f);
  ProcessBehaviorNode(noise_impl, context_);
  reference_generator.AdvanceInputBy(0.75f);
  EXPECT_THAT(stack_,
              ElementsAre(FloatEq(reference_generator.CurrentOutputValue())));
}

TEST_F(ProcessBehaviorNodeTest, ToolTypeFilterNode) {
  BrushBehavior::ToolTypeFilterNode filter_node = {
      .enabled_tool_types = {.unknown = true, .mouse = true, .stylus = true}};

  // The stack is left unchanged if the stroke's tool type is enabled in the
  // node.
  stack_.push_back(0.75f);
  input_modeler_state_.tool_type = StrokeInput::ToolType::kUnknown;
  ProcessBehaviorNode(filter_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.75f));

  input_modeler_state_.tool_type = StrokeInput::ToolType::kMouse;
  ProcessBehaviorNode(filter_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.75f));

  input_modeler_state_.tool_type = StrokeInput::ToolType::kStylus;
  ProcessBehaviorNode(filter_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.75f));

  // The top of the stack is set to null if the stroke's tool type is disabled
  // in the node.
  input_modeler_state_.tool_type = StrokeInput::ToolType::kTouch;
  ProcessBehaviorNode(filter_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, DampingNodeDistanceInCentimeters) {
  std::vector<float> damped_values = {kNullBehaviorNodeValue};
  input_modeler_state_.stroke_unit_length = PhysicalDistance::Centimeters(0.1);
  context_.damped_values = absl::MakeSpan(damped_values);
  context_.previous_input_metrics = InputMetrics{.traveled_distance = 0};
  DampingNodeImplementation damping_impl = {
      .damping_index = 0,
      .damp_over = BrushBehavior::ProgressDomain::kDistanceInCentimeters,
      .strength = 5.0f,
  };

  // The damped value remains null as long as the input remains null.
  current_input_.traveled_distance = 25;
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(damping_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
  EXPECT_THAT(damped_values, ElementsAre(NullNodeValueMatcher()));
  context_.previous_input_metrics->traveled_distance =
      current_input_.traveled_distance;

  // The first non-null input snaps the damped value to that input value.
  current_input_.traveled_distance += 25;
  stack_[0] = 0.5f;
  ProcessBehaviorNode(damping_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(0.5f));
  EXPECT_THAT(damped_values, ElementsAre(0.5f));
  context_.previous_input_metrics->traveled_distance =
      current_input_.traveled_distance;

  // If the input changes, it takes some distance for the damped value to
  // approach the new input.
  current_input_.traveled_distance += 25;
  stack_[0] = 0.0f;
  ProcessBehaviorNode(damping_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.303f, 0.001f)));
  EXPECT_THAT(damped_values, ElementsAre(FloatNear(0.303f, 0.001f)));
  context_.previous_input_metrics->traveled_distance =
      current_input_.traveled_distance;

  // If the input becomes null again, the damped value remains at its previous
  // level.
  current_input_.traveled_distance += 25;
  stack_[0] = kNullBehaviorNodeValue;
  ProcessBehaviorNode(damping_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.303f, 0.001f)));
  EXPECT_THAT(damped_values, ElementsAre(FloatNear(0.303f, 0.001f)));
}

TEST_F(ProcessBehaviorNodeTest,
       DampingNodeDistanceInCentimetersWithNoStrokeUnitLength) {
  std::vector<float> damped_values = {0.5f};
  input_modeler_state_.stroke_unit_length = std::nullopt;
  context_.damped_values = absl::MakeSpan(damped_values);
  context_.previous_input_metrics = InputMetrics{.traveled_distance = 0};
  DampingNodeImplementation damping_impl = {
      .damping_index = 0,
      .damp_over = BrushBehavior::ProgressDomain::kDistanceInCentimeters,
      .strength = 5.0f,
  };

  // Since there's no mapping set between stroke units and physical units, the
  // damping node should return null.
  current_input_.traveled_distance = 25;
  stack_.push_back(0.75f);
  ProcessBehaviorNode(damping_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, DampingNodeDistanceInMultiplesOfBrushSize) {
  std::vector<float> damped_values = {kNullBehaviorNodeValue};
  context_.brush_size = 10;
  context_.damped_values = absl::MakeSpan(damped_values);
  context_.previous_input_metrics = InputMetrics{.traveled_distance = 0};
  DampingNodeImplementation damping_impl = {
      .damping_index = 0,
      .damp_over =
          BrushBehavior::ProgressDomain::kDistanceInMultiplesOfBrushSize,
      .strength = 5.0f,
  };

  // The damped value remains null as long as the input remains null.
  current_input_.traveled_distance = 25;
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(damping_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
  EXPECT_THAT(damped_values, ElementsAre(NullNodeValueMatcher()));
  context_.previous_input_metrics->traveled_distance =
      current_input_.traveled_distance;

  // The first non-null input snaps the damped value to that input value.
  current_input_.traveled_distance += 25;
  stack_[0] = 0.5f;
  ProcessBehaviorNode(damping_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(0.5f));
  EXPECT_THAT(damped_values, ElementsAre(0.5f));
  context_.previous_input_metrics->traveled_distance =
      current_input_.traveled_distance;

  // If the input changes, it takes some distance for the damped value to
  // approach the new input.
  current_input_.traveled_distance += 25;
  stack_[0] = 0.0f;
  ProcessBehaviorNode(damping_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.303f, 0.001f)));
  EXPECT_THAT(damped_values, ElementsAre(FloatNear(0.303f, 0.001f)));
  context_.previous_input_metrics->traveled_distance =
      current_input_.traveled_distance;

  // If the input becomes null again, the damped value remains at its previous
  // level.
  current_input_.traveled_distance += 25;
  stack_[0] = kNullBehaviorNodeValue;
  ProcessBehaviorNode(damping_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.303f, 0.001f)));
  EXPECT_THAT(damped_values, ElementsAre(FloatNear(0.303f, 0.001f)));
}

TEST_F(ProcessBehaviorNodeTest, DampingNodeTimeInSeconds) {
  std::vector<float> damped_values = {kNullBehaviorNodeValue};
  context_.damped_values = absl::MakeSpan(damped_values);
  context_.previous_input_metrics = InputMetrics{
      .elapsed_time = Duration32::Zero(),
  };
  DampingNodeImplementation damping_impl = {
      .damping_index = 0,
      .damp_over = BrushBehavior::ProgressDomain::kTimeInSeconds,
      .strength = 0.5f,
  };

  // The damped value remains null as long as the input remains null.
  current_input_.elapsed_time = Duration32::Seconds(0.25);
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(damping_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
  EXPECT_THAT(damped_values, ElementsAre(NullNodeValueMatcher()));
  context_.previous_input_metrics->elapsed_time = current_input_.elapsed_time;

  // The first non-null input snaps the damped value to that input value.
  current_input_.elapsed_time += Duration32::Seconds(0.25);
  stack_[0] = 0.5f;
  ProcessBehaviorNode(damping_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(0.5f));
  EXPECT_THAT(damped_values, ElementsAre(0.5f));
  context_.previous_input_metrics->elapsed_time = current_input_.elapsed_time;

  // If the input changes, it takes time for the damped value to approach the
  // new input.
  current_input_.elapsed_time += Duration32::Seconds(0.25);
  stack_[0] = 0.0f;
  ProcessBehaviorNode(damping_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.303f, 0.001f)));
  EXPECT_THAT(damped_values, ElementsAre(FloatNear(0.303f, 0.001f)));
  context_.previous_input_metrics->elapsed_time = current_input_.elapsed_time;

  // If the input becomes null again, the damped value remains at its previous
  // level.
  current_input_.elapsed_time += Duration32::Seconds(0.25);
  stack_[0] = kNullBehaviorNodeValue;
  ProcessBehaviorNode(damping_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.303f, 0.001f)));
  EXPECT_THAT(damped_values, ElementsAre(FloatNear(0.303f, 0.001f)));
}

TEST_F(ProcessBehaviorNodeTest, ResponseNode) {
  stack_.push_back(0.75f);
  ProcessBehaviorNode(
      EasingImplementation({EasingFunction::Predefined::kEaseInOut}), context_);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.87f, 0.01f)));
}

TEST_F(ProcessBehaviorNodeTest, IntegralNodeTimeInSeconds) {
  IntegralNodeImplementation integral_impl = {
      .integral_index = 0,
      .integrate_over = BrushBehavior::ProgressDomain::kTimeInSeconds,
      .integral_out_of_range_behavior = BrushBehavior::OutOfRange::kMirror,
      .integral_value_range = {-5, 5},
  };
  std::vector<IntegralState> integrals = {{
      .last_input = kNullBehaviorNodeValue,
      .last_integral = 0,
  }};
  context_.integrals = absl::MakeSpan(integrals);
  context_.previous_input_metrics = InputMetrics{
      .elapsed_time = Duration32::Zero(),
  };

  // The integral remains at its initial value of zero as long as the input
  // remains null, and this gets scaled within `integral_value_range`.
  current_input_.elapsed_time = Duration32::Seconds(4);
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(integral_impl, context_);
  EXPECT_FLOAT_EQ(integrals[0].last_integral, 0);
  EXPECT_THAT(stack_, ElementsAre(0.5));
  context_.previous_input_metrics->elapsed_time = current_input_.elapsed_time;

  // After the first non-null input, the integral is still at its initial value.
  current_input_.elapsed_time += Duration32::Seconds(4);
  stack_[0] = 0.75f;
  ProcessBehaviorNode(integral_impl, context_);
  EXPECT_FLOAT_EQ(integrals[0].last_integral, 0);
  EXPECT_THAT(stack_, ElementsAre(0.5));
  context_.previous_input_metrics->elapsed_time = current_input_.elapsed_time;

  // As time passes, the integral increases equal to the input value integrated
  // over time.
  current_input_.elapsed_time += Duration32::Seconds(4);
  stack_[0] = 0.75f;
  ProcessBehaviorNode(integral_impl, context_);
  EXPECT_FLOAT_EQ(integrals[0].last_integral, 3);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.8, 0.001f)));
  context_.previous_input_metrics->elapsed_time = current_input_.elapsed_time;

  // If the integral exceeds `integral_value_range`, the output value of the
  // node follows `integral_out_of_range_behavior` (in this case, `kMirror`).
  current_input_.elapsed_time += Duration32::Seconds(4);
  stack_[0] = 0.75f;
  ProcessBehaviorNode(integral_impl, context_);
  EXPECT_FLOAT_EQ(integrals[0].last_integral, 6);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.9, 0.001f)));
  context_.previous_input_metrics->elapsed_time = current_input_.elapsed_time;

  // If the input becomes null, the integral node treats it as though it were
  // still its previous value.
  current_input_.elapsed_time += Duration32::Seconds(4);
  stack_[0] = kNullBehaviorNodeValue;
  ProcessBehaviorNode(integral_impl, context_);
  EXPECT_FLOAT_EQ(integrals[0].last_integral, 9);
  EXPECT_THAT(stack_, ElementsAre(FloatNear(0.6, 0.001f)));
}

TEST_F(ProcessBehaviorNodeTest,
       IntegralNodeDistanceInCentimetersWithNoStrokeUnitLength) {
  IntegralNodeImplementation integral_impl = {
      .integral_index = 0,
      .integrate_over = BrushBehavior::ProgressDomain::kDistanceInCentimeters,
      .integral_out_of_range_behavior = BrushBehavior::OutOfRange::kRepeat,
      .integral_value_range = {0, 10},
  };
  std::vector<IntegralState> integrals = {{
      .last_input = kNullBehaviorNodeValue,
      .last_integral = 0,
  }};
  context_.integrals = absl::MakeSpan(integrals);
  context_.previous_input_metrics = InputMetrics{
      .elapsed_time = Duration32::Zero(),
  };

  // Since there's no mapping set between stroke units and physical units, the
  // integral node should return null.
  current_input_.traveled_distance = 22.5f;
  stack_.push_back(4.0f);
  ProcessBehaviorNode(integral_impl, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, BinaryOpNodeSum) {
  BrushBehavior::BinaryOpNode binary_op_node = {
      .operation = BrushBehavior::BinaryOp::kSum};

  stack_.push_back(2.0f);
  stack_.push_back(3.0f);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(5.0f));

  // `kSum` returns null when one of the two inputs is null.
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, BinaryOpNodeProduct) {
  BrushBehavior::BinaryOpNode binary_op_node = {
      .operation = BrushBehavior::BinaryOp::kProduct};

  stack_.push_back(2.0f);
  stack_.push_back(3.0f);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(6.0f));

  // `kProduct` returns null when one of the two inputs is null.
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, BinaryOpNodeMin) {
  BrushBehavior::BinaryOpNode binary_op_node = {
      .operation = BrushBehavior::BinaryOp::kMin};

  stack_.push_back(2.0f);
  stack_.push_back(3.0f);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(2.0f));

  // `kMin` returns null when either of the two inputs is null.
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
  stack_.push_back(1.0f);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, BinaryOpNodeMax) {
  BrushBehavior::BinaryOpNode binary_op_node = {
      .operation = BrushBehavior::BinaryOp::kMax};

  stack_.push_back(2.0f);
  stack_.push_back(3.0f);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(3.0f));

  // `kMax` returns null when either of the two inputs is null.
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
  stack_.push_back(1.0f);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, BinaryOpNodeAndThen) {
  BrushBehavior::BinaryOpNode binary_op_node = {
      .operation = BrushBehavior::BinaryOp::kAndThen};

  // `kAndThen` returns the second input as long as the first input isn't null.
  stack_.push_back(2.0f);
  stack_.push_back(7.0f);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(7.0f));

  stack_.clear();
  stack_.push_back(2.0f);
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));

  // If the first input is null, `kAndThen` always returns null.
  stack_.clear();
  stack_.push_back(kNullBehaviorNodeValue);
  stack_.push_back(7.0f);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));

  stack_.clear();
  stack_.push_back(kNullBehaviorNodeValue);
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, BinaryOpNodeOrElse) {
  BrushBehavior::BinaryOpNode binary_op_node = {
      .operation = BrushBehavior::BinaryOp::kOrElse};

  // `kOrElse` returns the first input as long as it isn't null.
  stack_.push_back(2.0f);
  stack_.push_back(7.0f);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(2.0f));

  stack_.clear();
  stack_.push_back(2.0f);
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(2.0f));

  // If the first input is null, `kOrElse` returns the second input.
  stack_.clear();
  stack_.push_back(kNullBehaviorNodeValue);
  stack_.push_back(7.0f);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(7.0f));

  stack_.clear();
  stack_.push_back(kNullBehaviorNodeValue);
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, BinaryOpNodeXorElse) {
  BrushBehavior::BinaryOpNode binary_op_node = {
      .operation = BrushBehavior::BinaryOp::kXorElse};

  // If neither input is null, `kXorElse` returns null.
  stack_.push_back(2.0f);
  stack_.push_back(7.0f);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));

  // If only the first input is null, `kXorElse` returns the second input.
  stack_.clear();
  stack_.push_back(kNullBehaviorNodeValue);
  stack_.push_back(7.0f);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(7.0f));

  // If only the second input is null, `kXorElse` returns the first input.
  stack_.clear();
  stack_.push_back(2.0f);
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(2.0f));

  // If both inputs are null, `kXorElse` returns null.
  stack_.clear();
  stack_.push_back(kNullBehaviorNodeValue);
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(binary_op_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, InterpolationNodeLerp) {
  BrushBehavior::InterpolationNode interpolation_node = {
      .interpolation = BrushBehavior::Interpolation::kLerp,
  };

  stack_.push_back(0.25f);  // param
  stack_.push_back(2.0f);   // range start
  stack_.push_back(3.0f);   // range end
  ProcessBehaviorNode(interpolation_node, context_);
  EXPECT_THAT(stack_, ElementsAre(2.25f));

  // `kLerp` extrapolates when param is outside [0, 1].
  stack_.clear();
  stack_.push_back(1.25f);  // param
  stack_.push_back(2.0f);   // range start
  stack_.push_back(3.0f);   // range end
  ProcessBehaviorNode(interpolation_node, context_);
  EXPECT_THAT(stack_, ElementsAre(3.25f));
}

TEST_F(ProcessBehaviorNodeTest, InterpolationNodeInverseLerp) {
  BrushBehavior::InterpolationNode interpolation_node = {
      .interpolation = BrushBehavior::Interpolation::kInverseLerp,
  };

  stack_.push_back(2.25f);  // param
  stack_.push_back(2.0f);   // range start
  stack_.push_back(3.0f);   // range end
  ProcessBehaviorNode(interpolation_node, context_);
  EXPECT_THAT(stack_, ElementsAre(0.25f));

  // `kInverseLerp` inverse-extrapolates when param is outside [start, end].
  stack_.clear();
  stack_.push_back(1.75f);  // param
  stack_.push_back(3.0f);   // range start
  stack_.push_back(2.0f);   // range end
  ProcessBehaviorNode(interpolation_node, context_);
  EXPECT_THAT(stack_, ElementsAre(1.25f));

  // If the range endpoints are equal, `kInverseLerp` returns null (since the
  // result is undefined).
  stack_.clear();
  stack_.push_back(1.75f);  // param
  stack_.push_back(3.0f);   // range start
  stack_.push_back(3.0f);   // range end
  ProcessBehaviorNode(interpolation_node, context_);
  EXPECT_THAT(stack_, ElementsAre(NullNodeValueMatcher()));
}

TEST_F(ProcessBehaviorNodeTest, TargetNode) {
  std::vector<float> target_modifiers = {1.0f};
  context_.target_modifiers = absl::MakeSpan(target_modifiers);
  TargetNodeImplementation target_impl = {
      .target_index = 0,
      .target_modifier_range = {0.5f, 1.5f},
  };

  stack_.push_back(0.75f);
  ProcessBehaviorNode(target_impl, context_);
  EXPECT_THAT(stack_, IsEmpty());
  EXPECT_THAT(target_modifiers, ElementsAre(1.25f));

  // The target modifier will remain unchanged when the input value is null.
  stack_.push_back(kNullBehaviorNodeValue);
  ProcessBehaviorNode(target_impl, context_);
  EXPECT_THAT(stack_, IsEmpty());
  EXPECT_THAT(target_modifiers, ElementsAre(1.25f));
}

TEST_F(ProcessBehaviorNodeTest, PolarTargetNode) {
  std::vector<float> target_modifiers = {1.0f, 2.0f};
  context_.target_modifiers = absl::MakeSpan(target_modifiers);
  PolarTargetNodeImplementation polar_target_impl = {
      .target_x_index = 0,
      .target_y_index = 1,
      .angle_range = {0.0f, kHalfTurn.ValueInRadians()},
      .magnitude_range = {0.0f, 10.0f},
  };

  stack_.push_back(0.5f);   // angle input
  stack_.push_back(0.75f);  // magnitude input
  ProcessBehaviorNode(polar_target_impl, context_);
  EXPECT_THAT(stack_, IsEmpty());
  EXPECT_THAT(target_modifiers,
              ElementsAre(FloatNear(0.0f, 1e-5), FloatNear(7.5f, 1e-5)));

  // The target modifiers will remain unchanged when either input value is null.
  stack_.push_back(kNullBehaviorNodeValue);  // angle input
  stack_.push_back(0.25f);                   // magnitude input
  ProcessBehaviorNode(polar_target_impl, context_);
  EXPECT_THAT(stack_, IsEmpty());
  EXPECT_THAT(target_modifiers,
              ElementsAre(FloatNear(0.0f, 1e-5), FloatNear(7.5f, 1e-5)));

  // The target modifiers will remain unchanged when either input value is null.
  stack_.push_back(0.25f);                   // angle input
  stack_.push_back(kNullBehaviorNodeValue);  // magnitude input
  ProcessBehaviorNode(polar_target_impl, context_);
  EXPECT_THAT(stack_, IsEmpty());
  EXPECT_THAT(target_modifiers,
              ElementsAre(FloatNear(0.0f, 1e-5), FloatNear(7.5f, 1e-5)));
}

TEST(CreateTipStateTest, HasPassedInPosition) {
  EXPECT_THAT(CreateTipState({0, 0}, Vec(), BrushTip{}, 1.f, {}, {}).position,
              PointEq({0, 0}));
  EXPECT_THAT(CreateTipState({-1, 2}, Vec(), BrushTip{}, 1.f, {}, {}).position,
              PointEq({-1, 2}));
  EXPECT_THAT(CreateTipState({6, 8}, Vec(), BrushTip{}, 1.f, {}, {}).position,
              PointEq({6, 8}));
}

BrushTip MakeBaseBrushTip() {
  return {
      .scale = {2, 0.5},
      .corner_rounding = 0.25,
      .slant = -kFullTurn / 8,
      .pinch = 0.3,
      .rotation = -kQuarterTurn,
  };
}

TEST(CreateTipStateTest, HasBasePropertiesWithoutBehaviors) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 3.f;
  BrushTipState state =
      CreateTipState({0, 0}, Vec(), brush_tip, brush_size, {}, {});

  EXPECT_FLOAT_EQ(state.width, brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height, brush_tip.scale.y * brush_size);
  EXPECT_FLOAT_EQ(state.corner_rounding, brush_tip.corner_rounding);
  EXPECT_THAT(state.slant, AngleEq(brush_tip.slant));
  EXPECT_FLOAT_EQ(state.pinch, brush_tip.pinch);
  EXPECT_THAT(state.rotation, AngleEq(brush_tip.rotation));
}

TEST(CreateTipStateTest, WithBehaviorTargetingWidth) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 2.f;
  float width_multiplier = 1.5f;
  BrushTipState state = CreateTipState(
      {0, 0}, Vec(), brush_tip, brush_size,
      {BrushBehavior::Target::kWidthMultiplier}, {width_multiplier});

  // Only the width should be affected by the multiplier:
  EXPECT_FLOAT_EQ(state.width,
                  width_multiplier * brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height, brush_tip.scale.y * brush_size);
  EXPECT_FLOAT_EQ(state.corner_rounding, brush_tip.corner_rounding);
  EXPECT_THAT(state.rotation, AngleEq(brush_tip.rotation));

  width_multiplier = 5.f;
  state = CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                         {BrushBehavior::Target::kWidthMultiplier},
                         {width_multiplier});
  EXPECT_FLOAT_EQ(state.width,
                  width_multiplier * brush_tip.scale.x * brush_size);
}

TEST(CreateTipStateTest, WithBehaviorTargetingHeight) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 3.f;
  float height_multiplier = 1.75f;
  BrushTipState state = CreateTipState(
      {0, 0}, Vec(), brush_tip, brush_size,
      {BrushBehavior::Target::kHeightMultiplier}, {height_multiplier});

  // Only the height should be affected by the multiplier:
  EXPECT_FLOAT_EQ(state.width, brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height,
                  height_multiplier * brush_tip.scale.y * brush_size);
  EXPECT_FLOAT_EQ(state.corner_rounding, brush_tip.corner_rounding);
  EXPECT_THAT(state.rotation, AngleEq(brush_tip.rotation));

  float clamp_multiplier = -4.f;
  state = CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                         {BrushBehavior::Target::kHeightMultiplier},
                         {clamp_multiplier});
  EXPECT_FLOAT_EQ(state.height, /**clamped to 0*/ 0);
}

TEST(CreateTipStateTest, WithBehaviorTargetingSize) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 2.5f;
  float size_multiplier = 1.3;
  BrushTipState state = CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                                       {BrushBehavior::Target::kSizeMultiplier},
                                       {size_multiplier});

  // Both width and height should be affected by the multiplier:
  EXPECT_FLOAT_EQ(state.width,
                  size_multiplier * brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height,
                  size_multiplier * brush_tip.scale.y * brush_size);
  EXPECT_FLOAT_EQ(state.corner_rounding, brush_tip.corner_rounding);
  EXPECT_THAT(state.rotation, AngleEq(brush_tip.rotation));

  size_multiplier = 5.f;
  state = CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                         {BrushBehavior::Target::kSizeMultiplier},
                         {size_multiplier});
  EXPECT_FLOAT_EQ(state.width,
                  size_multiplier * brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height,
                  size_multiplier * brush_tip.scale.y * brush_size);
}

TEST(CreateTipStateTest, WithBehaviorTargetingSlant) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 2.5f;
  float slant_offset_in_radians = 0.3;
  BrushTipState state =
      CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                     {BrushBehavior::Target::kSlantOffsetInRadians},
                     {slant_offset_in_radians});

  EXPECT_FLOAT_EQ(state.width, brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height, brush_tip.scale.y * brush_size);
  EXPECT_FLOAT_EQ(state.corner_rounding, brush_tip.corner_rounding);
  EXPECT_THAT(state.slant, AngleEq(brush_tip.slant +
                                   Angle::Radians(slant_offset_in_radians)));

  float clamp_offset_in_radians = kFullTurn.ValueInRadians();
  state = CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                         {BrushBehavior::Target::kSlantOffsetInRadians},
                         {clamp_offset_in_radians});

  EXPECT_THAT(state.slant, kQuarterTurn);
}

TEST(CreateTipStateTest, WithBehaviorTargetingPinch) {
  BrushTip brush_tip = MakeBaseBrushTip();
  brush_tip.behaviors = {};
  float brush_size = 2.5f;
  float pinch_offset = 0.3;
  BrushTipState state =
      CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                     {BrushBehavior::Target::kPinchOffset}, {pinch_offset});

  EXPECT_FLOAT_EQ(state.pinch, brush_tip.pinch + pinch_offset);
  EXPECT_FLOAT_EQ(state.width, brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height, brush_tip.scale.y * brush_size);
  EXPECT_THAT(state.rotation, AngleEq(brush_tip.rotation));

  float clamp_offset = 5;
  state = CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                         {BrushBehavior::Target::kPinchOffset}, {clamp_offset});
  EXPECT_FLOAT_EQ(state.pinch, 1);  // clamped to 1
}

TEST(CreateTipStateTest, WithBehaviorTargetingRotation) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 2.5f;
  float rotation_offset_in_radians = 0.3;
  BrushTipState state =
      CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                     {BrushBehavior::Target::kRotationOffsetInRadians},
                     {rotation_offset_in_radians});

  EXPECT_FLOAT_EQ(state.width, brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height, brush_tip.scale.y * brush_size);
  EXPECT_FLOAT_EQ(state.corner_rounding, brush_tip.corner_rounding);
  EXPECT_THAT(
      state.rotation,
      AngleEq((brush_tip.rotation + Angle::Radians(rotation_offset_in_radians))
                  .NormalizedAboutZero()));
}

TEST(CreateTipStateTest, WithBehaviorTargetingCornerRounding) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 2.5f;
  float rounding_offset = 0.3;
  BrushTipState state = CreateTipState(
      {0, 0}, Vec(), brush_tip, brush_size,
      {BrushBehavior::Target::kCornerRoundingOffset}, {rounding_offset});

  EXPECT_FLOAT_EQ(state.corner_rounding,
                  brush_tip.corner_rounding + rounding_offset);
  EXPECT_FLOAT_EQ(state.width, brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height, brush_tip.scale.y * brush_size);
  EXPECT_THAT(state.rotation, AngleEq(brush_tip.rotation));

  float clamp_offset = -5;
  state = CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                         {BrushBehavior::Target::kCornerRoundingOffset},
                         {clamp_offset});
  EXPECT_FLOAT_EQ(state.corner_rounding, /**clamped to 0*/ 0);
}

TEST(CreateTipStateTest, WithBehaviorTargetingPaintAnimationProgress) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 2.5f;
  float paint_animation_progress_offset = -0.25;
  BrushTipState state =
      CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                     {BrushBehavior::Target::kPaintAnimationProgressOffset},
                     {paint_animation_progress_offset});
  // The final progress offset should be computed mod 1.
  EXPECT_FLOAT_EQ(state.paint_animation_progress_offset, 0.75);
}

TEST(CreateTipStateTest, QuantizesPaintAnimationProgressOffsetTo240Steps) {
  BrushTip brush_tip = MakeBaseBrushTip();
  constexpr float kBrushSize = 2.5f;
  auto make_offset = [&](absl::Span<const float> modifiers) {
    std::vector<BrushBehavior::Target> targets(
        modifiers.size(), BrushBehavior::Target::kPaintAnimationProgressOffset);
    return CreateTipState({0, 0}, Vec(), brush_tip, kBrushSize, targets,
                          modifiers)
        .paint_animation_progress_offset;
  };

  // Multiples of 1/240 round-trip bit-for-bit.
  EXPECT_EQ(make_offset({1.f / 8.f}), 30.f / 240.f);
  EXPECT_EQ(make_offset({3.f / 8.f}), 90.f / 240.f);
  EXPECT_EQ(make_offset({1.f / 3.f}), 80.f / 240.f);
  EXPECT_EQ(make_offset({1.f / 60.f}), 4.f / 240.f);

  // Intermediate values round to the nearest multiple of 1/240.
  EXPECT_EQ(make_offset({1.4f / 240.f}), 1.f / 240.f);
  EXPECT_EQ(make_offset({1.6f / 240.f}), 2.f / 240.f);

  // Values within half a step below 1 wrap to 0 to stay in [0, 1).
  EXPECT_EQ(make_offset({239.75f / 240.f}), 0.f);
  EXPECT_EQ(make_offset({-0.25f / 240.f}), 0.f);

  // Multiple behaviors accumulate before quantization.
  EXPECT_EQ(make_offset({0.3f / 240.f, 0.3f / 240.f}), 1.f / 240.f);
}

TEST(CreateTipStateTest, WithBehaviorTargetingHue) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 2.5f;
  float hue_offset_in_radians = 0.3f;
  BrushTipState state = CreateTipState(
      {0, 0}, Vec(), brush_tip, brush_size,
      {BrushBehavior::Target::kHueOffsetInRadians}, {hue_offset_in_radians});

  EXPECT_FLOAT_EQ(state.hue_offset_in_full_turns,
                  hue_offset_in_radians / kFullTurn.ValueInRadians());
  EXPECT_FLOAT_EQ(state.width, brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height, brush_tip.scale.y * brush_size);
  EXPECT_THAT(state.rotation, AngleEq(brush_tip.rotation));

  Angle normalize_offset = kFullTurn * 1.5f;
  state = CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                         {BrushBehavior::Target::kHueOffsetInRadians},
                         {normalize_offset.ValueInRadians()});
  EXPECT_FLOAT_EQ(state.hue_offset_in_full_turns, 0.5);
}

TEST(CreateTipStateTest, WithBehaviorTargetingChroma) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 2.5f;
  float chroma_multiplier = 1.3;
  BrushTipState state = CreateTipState(
      {0, 0}, Vec(), brush_tip, brush_size,
      {BrushBehavior::Target::kChromaMultiplier}, {chroma_multiplier});

  EXPECT_FLOAT_EQ(state.chroma_multiplier, chroma_multiplier);
  EXPECT_FLOAT_EQ(state.width, brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height, brush_tip.scale.y * brush_size);
  EXPECT_THAT(state.rotation, AngleEq(brush_tip.rotation));

  float clamp_multiplier = 3.f;
  state = CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                         {BrushBehavior::Target::kChromaMultiplier},
                         {clamp_multiplier});
  EXPECT_FLOAT_EQ(state.chroma_multiplier, 2.f);
}

TEST(CreateTipStateTest, WithBehaviorTargetingLightness) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 2.5f;
  float lightness_offset = 0.3;
  BrushTipState state = CreateTipState(
      {0, 0}, Vec(), brush_tip, brush_size,
      {BrushBehavior::Target::kLightnessOffset}, {lightness_offset});

  EXPECT_FLOAT_EQ(state.lightness_offset, lightness_offset);
  EXPECT_FLOAT_EQ(state.width, brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height, brush_tip.scale.y * brush_size);
  EXPECT_THAT(state.rotation, AngleEq(brush_tip.rotation));

  float clamp_offset = 2.f;
  state =
      CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                     {BrushBehavior::Target::kLightnessOffset}, {clamp_offset});
  EXPECT_FLOAT_EQ(state.lightness_offset, 1.f);
}

TEST(CreateTipStateTest, WithBehaviorTargetingOpacity) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 2.5f;
  float opacity_multiplier = 1.3;
  BrushTipState state = CreateTipState(
      {0, 0}, Vec(), brush_tip, brush_size,
      {BrushBehavior::Target::kOpacityMultiplier}, {opacity_multiplier});

  EXPECT_FLOAT_EQ(state.opacity_multiplier, opacity_multiplier);
  EXPECT_FLOAT_EQ(state.width, brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height, brush_tip.scale.y * brush_size);
  EXPECT_THAT(state.rotation, AngleEq(brush_tip.rotation));

  float clamp_multiplier = 3.f;
  state = CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                         {BrushBehavior::Target::kOpacityMultiplier},
                         {clamp_multiplier});
  EXPECT_FLOAT_EQ(state.opacity_multiplier, 2.f);
}

TEST(CreateTipStateTest, WithBehaviorsTargetingTheSameProperty) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 3.f;
  float modifiers[] = {1.5f, 0.8f};
  BrushTipState state =
      CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                     {BrushBehavior::Target::kWidthMultiplier,
                      BrushBehavior::Target::kWidthMultiplier},
                     modifiers);

  // Only the width should be affected by the sum of the modifiers:
  EXPECT_FLOAT_EQ(state.width,
                  modifiers[0] * modifiers[1] * brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height, brush_tip.scale.y * brush_size);
  EXPECT_FLOAT_EQ(state.corner_rounding, brush_tip.corner_rounding);
  EXPECT_THAT(state.rotation, AngleEq(brush_tip.rotation));
}

TEST(CreateTipStateTest, WithBehaviorTargetingEachProperty) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 1.f;
  float modifiers[] = {0.9f, 1.2f};
  BrushTipState state =
      CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                     {BrushBehavior::Target::kWidthMultiplier,
                      BrushBehavior::Target::kHeightMultiplier},
                     modifiers);

  EXPECT_FLOAT_EQ(state.width, modifiers[0] * brush_tip.scale.x * brush_size);
  EXPECT_FLOAT_EQ(state.height, modifiers[1] * brush_tip.scale.y * brush_size);
  EXPECT_FLOAT_EQ(state.corner_rounding, brush_tip.corner_rounding);
  EXPECT_THAT(state.rotation, AngleEq(brush_tip.rotation));
}

TEST(CreateTipStateTest, WidthIsClampedToNonNegative) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 3.f;

  EXPECT_FLOAT_EQ(CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                                 {BrushBehavior::Target::kWidthMultiplier,
                                  BrushBehavior::Target::kWidthMultiplier},
                                 {-0.9f, 1.7f})
                      .width,
                  0);
}

TEST(CreateTipStateTest, HeightIsClampedToNonNegative) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 3.f;

  EXPECT_FLOAT_EQ(CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                                 {BrushBehavior::Target::kHeightMultiplier,
                                  BrushBehavior::Target::kHeightMultiplier},
                                 {0.5f, -0.3f})
                      .height,
                  0);
}

TEST(CreateTipStateTest, WidthMultiplierOverflowTimesZeroModifier) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 1.f;
  BrushTipState tip_state =
      CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                     {BrushBehavior::Target::kWidthMultiplier,
                      BrushBehavior::Target::kWidthMultiplier,
                      BrushBehavior::Target::kWidthMultiplier},
                     {kFloatMax, kFloatMax, 0});
  EXPECT_THAT(tip_state, IsValidBrushTipState());
  EXPECT_EQ(tip_state.width, 0);
}

TEST(CreateTipStateTest, BrushSizeOverflowWithZeroModifier) {
  // Make a brush tip with a base width/height scale factor of 2.
  BrushTip brush_tip = MakeBaseBrushTip();
  brush_tip.scale = {2, 2};

  // Applying a large enough (finite) brush size will cause the base tip size to
  // overflow to infinity.
  float brush_size = kFloatMax;
  BrushTipState tip_state =
      CreateTipState({0, 0}, Vec(), brush_tip, brush_size, {}, {});
  EXPECT_THAT(tip_state, IsValidBrushTipState());
  EXPECT_EQ(tip_state.width, kInfinity);
  EXPECT_EQ(tip_state.height, kInfinity);

  // Try again, but this time apply a size multiplier behavior modifier of zero.
  tip_state = CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                             {BrushBehavior::Target::kSizeMultiplier}, {0});
  // Normally, infinity times zero is NaN, which would be an invalid tip state
  // width/height. Instead, we should produce a size of zero, effectively
  // allowing the zero size multiplier to take precedence over the overflow.
  EXPECT_THAT(tip_state, IsValidBrushTipState());
  EXPECT_EQ(tip_state.width, 0);
  EXPECT_EQ(tip_state.height, 0);
}

TEST(CreateTipStateTest, RotationOffsetOverflow) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 1.f;
  BrushTipState tip_state =
      CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                     {BrushBehavior::Target::kRotationOffsetInRadians,
                      BrushBehavior::Target::kRotationOffsetInRadians},
                     {kFloatMax, kFloatMax});
  EXPECT_THAT(tip_state, IsValidBrushTipState());
}

TEST(CreateTipStateTest, PaintAnimationProgressOffsetOverflow) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 1.f;
  BrushTipState tip_state =
      CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                     {BrushBehavior::Target::kPaintAnimationProgressOffset,
                      BrushBehavior::Target::kPaintAnimationProgressOffset},
                     {kFloatMax, kFloatMax});
  EXPECT_THAT(tip_state, IsValidBrushTipState());
  EXPECT_EQ(tip_state.paint_animation_progress_offset, 0.f);
}

TEST(CreateTipStateTest, HueOffsetOverflow) {
  BrushTip brush_tip = MakeBaseBrushTip();
  float brush_size = 1.f;
  BrushTipState tip_state =
      CreateTipState({0, 0}, Vec(), brush_tip, brush_size,
                     {BrushBehavior::Target::kHueOffsetInRadians,
                      BrushBehavior::Target::kHueOffsetInRadians},
                     {kFloatMax, kFloatMax});
  EXPECT_THAT(tip_state, IsValidBrushTipState());
}

}  // namespace
}  // namespace ink::strokes_internal

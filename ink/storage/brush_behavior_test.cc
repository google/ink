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

#include "ink/brush/brush_behavior.h"

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "ink/brush/brush_tip.h"
#include "ink/brush/easing_function.h"
#include "ink/brush/fuzz_domains.h"
#include "ink/brush/type_matchers.h"
#include "ink/storage/brush.h"
#include "ink/storage/proto/brush_family.pb.h"
#include "ink/storage/proto_matchers.h"

namespace ink {
namespace {

using ::absl_testing::IsOkAndHolds;
using ::absl_testing::StatusIs;
using ::testing::HasSubstr;
using ::testing::SizeIs;

TEST(BrushBehaviorTest, DecodeBrushBehaviorWithInvalidSourceValueRange) {
  proto::BrushBehavior behavior_proto;
  proto::BrushBehavior::SourceNode* source_node_proto =
      behavior_proto.add_nodes()->mutable_source_node();
  source_node_proto->set_source(
      proto::BrushBehavior::SOURCE_NORMALIZED_PRESSURE);
  source_node_proto->set_source_value_range_start(0);
  source_node_proto->set_source_value_range_end(0);
  source_node_proto->set_source_out_of_range_behavior(
      proto::BrushBehavior::OUT_OF_RANGE_CLAMP);
  proto::BrushBehavior::TargetNode* target_node_proto =
      behavior_proto.add_nodes()->mutable_target_node();
  target_node_proto->set_target(proto::BrushBehavior::TARGET_SIZE_MULTIPLIER);
  target_node_proto->set_target_modifier_range_start(0);
  target_node_proto->set_target_modifier_range_end(1);

  EXPECT_THAT(DecodeBrushBehavior(behavior_proto),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("source_value_range")));
}

TEST(BrushBehaviorTest, DecodeEmptyBrushBehaviorNode) {
  proto::BrushBehavior::Node node;
  EXPECT_THAT(
      DecodeBrushBehaviorNode(node),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("ink.proto.BrushBehavior.Node must specify a node")));
}

TEST(BrushBehaviorTest, DecodeInvalidBrushBehaviorNode) {
  // The proto is fine, but the struct fails validation.
  proto::BrushBehavior::Node node;
  proto::BrushBehavior::SourceNode* source_node = node.mutable_source_node();
  source_node->set_source(proto::BrushBehavior::SOURCE_NORMALIZED_PRESSURE);
  source_node->set_source_out_of_range_behavior(
      proto::BrushBehavior::OUT_OF_RANGE_CLAMP);
  source_node->set_source_value_range_start(0);
  source_node->set_source_value_range_end(0);
  EXPECT_THAT(DecodeBrushBehaviorNode(node),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("source_value_range")));
}

TEST(BrushBehaviorTest,
     DecodeBrushBehaviorBinaryOpNodeWithUnspecifiedBinaryOp) {
  proto::BrushBehavior::Node node;
  node.mutable_binary_op_node()->set_operation(
      proto::BrushBehavior::BINARY_OP_UNSPECIFIED);
  EXPECT_THAT(
      DecodeBrushBehaviorNode(node),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("invalid ink.proto.BrushBehavior.BinaryOp value")));
}

TEST(BrushBehaviorTest,
     DecodeBrushBehaviorDampingNodeWithUnspecifiedProgressDomain) {
  proto::BrushBehavior::Node node;
  node.mutable_damping_node()->set_damp_over(
      proto::BrushBehavior::PROGRESS_DOMAIN_UNSPECIFIED);
  EXPECT_THAT(
      DecodeBrushBehaviorNode(node),
      StatusIs(
          absl::StatusCode::kInvalidArgument,
          HasSubstr("invalid ink.proto.BrushBehavior.ProgressDomain value")));
}

TEST(BrushBehaviorTest, DecodeBrushBehaviorResponseNodeWithNoResponseCurve) {
  proto::BrushBehavior::Node node;
  node.mutable_response_node();
  EXPECT_THAT(
      DecodeBrushBehaviorNode(node),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("ink.proto.BrushBehavior.ResponseNode must specify a "
                         "response_curve")));
}

TEST(BrushBehaviorTest, DecodeBrushBehaviorResponseNodeWithInvalidCubicBezier) {
  proto::BrushBehavior::Node node;
  node.mutable_response_node()->mutable_cubic_bezier_response_curve()->set_x1(
      -0.5f);
  EXPECT_THAT(
      DecodeBrushBehaviorNode(node),
      StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("CubicBezier")));
}

TEST(BrushBehaviorTest,
     DecodeBrushBehaviorSourceNodeWithUnspecifiedOutOfRange) {
  proto::BrushBehavior::Node node;
  proto::BrushBehavior::SourceNode* source_node = node.mutable_source_node();
  source_node->set_source(proto::BrushBehavior::SOURCE_NORMALIZED_PRESSURE);
  source_node->set_source_out_of_range_behavior(
      proto::BrushBehavior::OUT_OF_RANGE_UNSPECIFIED);
  source_node->set_source_value_range_start(0);
  source_node->set_source_value_range_end(1);
  EXPECT_THAT(
      DecodeBrushBehaviorNode(node),
      StatusIs(absl::StatusCode::kInvalidArgument,
               HasSubstr("invalid ink.proto.BrushBehavior.OutOfRange value")));
}

TEST(BrushBehaviorTest, EncodeBrushTipWithInvalidEnumValues) {
  BrushTip tip;
  tip.behaviors.push_back(BrushBehavior{{
      BrushBehavior::SourceNode{
          .source = static_cast<BrushBehavior::Source>(99),
          .source_out_of_range_behavior =
              static_cast<BrushBehavior::OutOfRange>(99),
      },
      BrushBehavior::ResponseNode{
          .response_curve = {static_cast<EasingFunction::Predefined>(99)},
      },
      BrushBehavior::TargetNode{
          .target = static_cast<BrushBehavior::Target>(99),
      },
  }});
  proto::BrushTip tip_proto;
  EncodeBrushTip(tip, tip_proto);
  ASSERT_EQ(tip_proto.behaviors_size(), 1);
  const proto::BrushBehavior& behavior_proto = tip_proto.behaviors(0);
  ASSERT_EQ(behavior_proto.nodes_size(), 3);
  EXPECT_TRUE(behavior_proto.nodes(0).has_source_node());
  EXPECT_EQ(behavior_proto.nodes(0).source_node().source(),
            proto::BrushBehavior::SOURCE_UNSPECIFIED);
  EXPECT_EQ(
      behavior_proto.nodes(0).source_node().source_out_of_range_behavior(),
      proto::BrushBehavior::OUT_OF_RANGE_UNSPECIFIED);
  EXPECT_TRUE(behavior_proto.nodes(1).has_response_node());
  EXPECT_TRUE(
      behavior_proto.nodes(1).response_node().has_predefined_response_curve());
  EXPECT_EQ(behavior_proto.nodes(1).response_node().predefined_response_curve(),
            proto::PREDEFINED_EASING_UNSPECIFIED);
  EXPECT_TRUE(behavior_proto.nodes(2).has_target_node());
  EXPECT_EQ(behavior_proto.nodes(2).target_node().target(),
            proto::BrushBehavior::TARGET_UNSPECIFIED);
}

TEST(BrushBehaviorTest, EncodeBrushTipWithInvalidStepPosition) {
  BrushTip tip;
  tip.behaviors.push_back(BrushBehavior{{
      BrushBehavior::ResponseNode{
          .response_curve = EasingFunction{EasingFunction::Steps{
              .step_count = 4,
              .step_position = static_cast<EasingFunction::StepPosition>(100),
          }},
      },
  }});
  proto::BrushTip tip_proto;
  EncodeBrushTip(tip, tip_proto);
  ASSERT_EQ(tip_proto.behaviors_size(), 1);
  const proto::BrushBehavior& behavior_proto = tip_proto.behaviors(0);
  ASSERT_EQ(behavior_proto.nodes_size(), 1);
  EXPECT_TRUE(behavior_proto.nodes(0).has_response_node());
  const proto::BrushBehavior::ResponseNode& response_node =
      behavior_proto.nodes(0).response_node();
  EXPECT_TRUE(response_node.has_steps_response_curve());
  EXPECT_EQ(response_node.steps_response_curve().step_position(),
            proto::STEP_POSITION_UNSPECIFIED);
}

TEST(BrushBehaviorTest, EncodeBrushBehaviorBinaryOpNodeWithInvalidOperation) {
  BrushBehavior::BinaryOpNode node{
      .operation = static_cast<BrushBehavior::BinaryOp>(123)};
  proto::BrushBehavior::Node node_proto;
  EncodeBrushBehaviorNode(node, node_proto);
  EXPECT_TRUE(node_proto.has_binary_op_node());
  EXPECT_EQ(node_proto.binary_op_node().operation(),
            proto::BrushBehavior::BINARY_OP_UNSPECIFIED);
}

TEST(BrushBehaviorTest,
     EncodeBrushBehaviorDampingNodeWithInvalidProgressDomain) {
  BrushBehavior::DampingNode node{
      .damp_over = static_cast<BrushBehavior::ProgressDomain>(123),
      .strength = 1.0f,
  };
  proto::BrushBehavior::Node node_proto;
  EncodeBrushBehaviorNode(node, node_proto);
  EXPECT_TRUE(node_proto.has_damping_node());
  EXPECT_EQ(node_proto.damping_node().damp_over(),
            proto::BrushBehavior::PROGRESS_DOMAIN_UNSPECIFIED);
  EXPECT_EQ(node_proto.damping_node().strength(), 1.0f);
}

TEST(BrushBehaviorTest, EncodeBrushBehaviorIntoNonEmptyProto) {
  proto::BrushBehavior behavior_proto;
  behavior_proto.add_nodes()->mutable_constant_node()->set_value(1.0f);
  behavior_proto.set_developer_comment("stale comment");

  BrushBehavior behavior = {
      .nodes = {BrushBehavior::ConstantNode{.value = 2.0f}},
  };
  EncodeBrushBehavior(behavior, behavior_proto);

  ASSERT_THAT(behavior_proto.nodes(), SizeIs(1));
  EXPECT_EQ(behavior_proto.nodes(0).constant_node().value(), 2.0f);
  EXPECT_FALSE(behavior_proto.has_developer_comment());
}

TEST(BrushBehaviorTest, EncodeBrushBehaviorWithEmptyDeveloperComment) {
  BrushBehavior behavior = {};
  proto::BrushBehavior behavior_proto;
  behavior_proto.set_developer_comment("foobar");
  EncodeBrushBehavior(behavior, behavior_proto);
  EXPECT_FALSE(behavior_proto.has_developer_comment());
}

// Unlike the `Brush` and `BrushFamily` classes, `BrushBehavior::Node` is a
// variant of open structs that do not enforce validity. Proto encode/decode
// round-tripping is only guaranteed for valid `BrushBehavior::Node` structs.
void EncodeDecodeValidBrushBehaviorNodeRoundTrip(
    const BrushBehavior::Node& node_in) {
  proto::BrushBehavior::Node node_proto_in;
  EncodeBrushBehaviorNode(node_in, node_proto_in);

  absl::StatusOr<BrushBehavior::Node> node_out =
      DecodeBrushBehaviorNode(node_proto_in);
  ASSERT_THAT(node_out, IsOkAndHolds(BrushBehaviorNodeEq(node_in)));

  proto::BrushBehavior::Node node_proto_out;
  EncodeBrushBehaviorNode(*node_out, node_proto_out);
  EXPECT_THAT(node_proto_out, EqualsProto(node_proto_in));
}
FUZZ_TEST(BrushBehaviorTest, EncodeDecodeValidBrushBehaviorNodeRoundTrip)
    .WithDomains(SerializableBrushBehaviorNode());

}  // namespace
}  // namespace ink

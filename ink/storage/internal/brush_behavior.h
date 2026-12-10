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

#ifndef INK_STORAGE_INTERNAL_BRUSH_BEHAVIOR_H_
#define INK_STORAGE_INTERNAL_BRUSH_BEHAVIOR_H_

#include "absl/status/statusor.h"
#include "ink/brush/brush_behavior.h"
#include "ink/storage/proto/brush_family.pb.h"

namespace ink::storage_internal {

// Populates `node_proto_out` by encoding `node`. The proto need not be empty
// before calling this; it will effectively be cleared first.
void EncodeBrushBehaviorNode(const BrushBehavior::Node& node,
                             proto::BrushBehavior::Node& node_proto_out);

// Decodes `node_proto` into a `BrushBehavior::Node`. Returns an error if the
// proto is invalid.
absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorNode(
    const proto::BrushBehavior::Node& node_proto);

// Populates `behavior_proto_out` by encoding `behavior`. The proto need not be
// empty before calling this; it will effectively be cleared first.
void EncodeBrushBehavior(const BrushBehavior& behavior,
                         proto::BrushBehavior& behavior_proto_out);

// Decodes `behavior_proto` into a `BrushBehavior`. Returns an error if the
// proto is invalid.
absl::StatusOr<BrushBehavior> DecodeBrushBehavior(
    const proto::BrushBehavior& behavior_proto);

}  // namespace ink::storage_internal

#endif  // INK_STORAGE_INTERNAL_BRUSH_BEHAVIOR_H_

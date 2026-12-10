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

#ifndef INK_STORAGE_INTERNAL_EASING_FUNCTION_H_
#define INK_STORAGE_INTERNAL_EASING_FUNCTION_H_

#include "absl/status/statusor.h"
#include "ink/brush/easing_function.h"
#include "ink/storage/proto/brush_family.pb.h"

namespace ink::storage_internal {

// Populates `node_proto_out`'s `response_curve` oneof by encoding
// `easing_function`.
void EncodeEasingFunction(const EasingFunction& easing_function,
                          proto::BrushBehavior::ResponseNode& node_proto_out);

// Decodes `node_proto`'s `response_curve` oneof into an `EasingFunction`.
// Returns an error if no response curve is set or if it is invalid.
absl::StatusOr<EasingFunction> DecodeEasingFunction(
    const proto::BrushBehavior::ResponseNode& node_proto);

}  // namespace ink::storage_internal

#endif  // INK_STORAGE_INTERNAL_EASING_FUNCTION_H_

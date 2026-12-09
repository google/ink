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

#ifndef INK_STORAGE_INTERNAL_COLOR_FUNCTION_H_
#define INK_STORAGE_INTERNAL_COLOR_FUNCTION_H_

#include "absl/status/statusor.h"
#include "ink/brush/color_function.h"
#include "ink/storage/proto/brush_family.pb.h"

namespace ink::storage_internal {

// Populates `proto_out` by encoding `color_function`. The proto need not be
// empty before calling this; it will effectively be cleared first.
void EncodeColorFunction(const ColorFunction& color_function,
                         proto::ColorFunction& proto_out);

// Decodes `proto` into a `ColorFunction`. Returns an error if the proto is
// invalid.
absl::StatusOr<ColorFunction> DecodeColorFunction(
    const proto::ColorFunction& proto);

}  // namespace ink::storage_internal

#endif  // INK_STORAGE_INTERNAL_COLOR_FUNCTION_H_

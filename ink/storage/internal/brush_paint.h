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

#ifndef INK_STORAGE_INTERNAL_BRUSH_PAINT_H_
#define INK_STORAGE_INTERNAL_BRUSH_PAINT_H_

#include <string>

#include "absl/functional/function_ref.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "ink/brush/brush_paint.h"
#include "ink/brush/version.h"
#include "ink/storage/proto/brush_family.pb.h"

namespace ink::storage_internal {

// Populates `paint_proto_out` by encoding `paint` using the format appropriate
// for `version`. `get_encoded_texture_id` maps each client texture ID to the
// texture ID written into the proto.
//
// The proto need not be empty before calling this; it will effectively be
// cleared first.
void EncodeBrushPaintAtVersion(
    Version version, const BrushPaint& paint,
    absl::FunctionRef<std::string(absl::string_view)> get_encoded_texture_id,
    proto::BrushPaint& paint_proto_out);

// Decodes `paint_proto` into a `BrushPaint`. `get_client_texture_id` maps each
// encoded texture ID in the proto to a client texture ID. Returns an error if
// the proto is invalid.
absl::StatusOr<BrushPaint> DecodeBrushPaint(
    const proto::BrushPaint& paint_proto,
    absl::FunctionRef<absl::StatusOr<std::string>(absl::string_view)>
        get_client_texture_id);

}  // namespace ink::storage_internal

#endif  // INK_STORAGE_INTERNAL_BRUSH_PAINT_H_

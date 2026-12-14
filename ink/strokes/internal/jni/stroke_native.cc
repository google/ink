// Copyright 2024-2026 Google LLC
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

#include "ink/strokes/internal/jni/stroke_native.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "ink/brush/brush.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/partitioned_mesh.h"
#include "ink/jni/internal/native_object_helper.h"
#include "ink/jni/internal/status_native.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/stroke.h"

namespace {

using ::ink::AffineTransform;
using ::ink::Brush;
using ::ink::PartitionedMesh;
using ::ink::Stroke;
using ::ink::StrokeInputBatch;
using ::ink::native::CastToMutableObject;
using ::ink::native::CastToObject;
using ::ink::native::DeleteNativeObject;
using ::ink::native::NewNativeObject;

using MultipleStrokes = std::vector<std::unique_ptr<Stroke>>;

}  // namespace

extern "C" {

int64_t StrokeNative_createWithBrushAndInputs(int64_t brush_native_pointer,
                                              int64_t inputs_native_pointer) {
  return NewNativeObject<Stroke>(
      CastToObject<Brush>(brush_native_pointer),
      CastToObject<StrokeInputBatch>(inputs_native_pointer));
}

int64_t StrokeNative_createWithBrushInputsAndShape(
    int64_t brush_native_pointer, int64_t inputs_native_pointer,
    int64_t partitioned_mesh_native_pointer) {
  return NewNativeObject<Stroke>(
      CastToObject<Brush>(brush_native_pointer),
      CastToObject<StrokeInputBatch>(inputs_native_pointer),
      CastToObject<PartitionedMesh>(partitioned_mesh_native_pointer));
}

int64_t StrokeNative_newShallowCopyOfInputs(int64_t native_pointer) {
  return NewNativeObject<StrokeInputBatch>(
      CastToObject<Stroke>(native_pointer).GetInputs());
}

int64_t StrokeNative_newShallowCopyOfShape(int64_t native_pointer) {
  return NewNativeObject<PartitionedMesh>(
      CastToObject<Stroke>(native_pointer).GetShape());
}

void StrokeNative_free(int64_t native_pointer) {
  DeleteNativeObject<Stroke>(native_pointer);
}

int64_t StrokeNative_createWithSubtract(
    int64_t target_stroke_ptr, int64_t mask_shape_ptr, float mask_a,
    float mask_b, float mask_c, float mask_d, float mask_e, float mask_f,
    float stroke_a, float stroke_b, float stroke_c, float stroke_d,
    float stroke_e, float stroke_f) {
  AffineTransform mask_transform(mask_a, mask_b, mask_c, mask_d, mask_e,
                                 mask_f);
  AffineTransform stroke_transform(stroke_a, stroke_b, stroke_c, stroke_d,
                                   stroke_e, stroke_f);

  return NewNativeObject<Stroke>(
      CastToObject<Stroke>(target_stroke_ptr)
          .Subtract(CastToObject<PartitionedMesh>(mask_shape_ptr),
                    mask_transform, stroke_transform));
}

bool StrokeNative_shapeSupportsBrush(int64_t native_pointer,
                                     int64_t brush_native_pointer) {
  return CastToObject<Stroke>(native_pointer)
      .ShapeSupportsBrush(CastToObject<Brush>(brush_native_pointer));
}

int64_t MultipleStrokesNative_createWithSplit(
    void* throw_from_status_pass_through, int64_t target_stroke_ptr,
    float transform_a, float transform_b, float transform_c, float transform_d,
    float transform_e, float transform_f, float tolerance,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  AffineTransform transform(transform_a, transform_b, transform_c, transform_d,
                            transform_e, transform_f);

  std::vector<Stroke> fragments =
      CastToObject<Stroke>(target_stroke_ptr).Split(transform, tolerance);

  MultipleStrokes result;
  result.reserve(fragments.size());
  for (size_t i = 0; i < fragments.size(); ++i) {
    result.push_back(std::make_unique<Stroke>(std::move(fragments[i])));
  }
  return NewNativeObject<MultipleStrokes>(std::move(result));
}

int32_t MultipleStrokesNative_getStrokeCount(int64_t native_pointer) {
  return CastToObject<MultipleStrokes>(native_pointer).size();
}

int64_t MultipleStrokesNative_releaseStroke(int64_t native_pointer,
                                            int32_t index) {
  return reinterpret_cast<int64_t>(
      CastToMutableObject<MultipleStrokes>(native_pointer)[index].release());
}

void MultipleStrokesNative_free(int64_t native_pointer) {
  DeleteNativeObject<MultipleStrokes>(native_pointer);
}

}  // extern "C"

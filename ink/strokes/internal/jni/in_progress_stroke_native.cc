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

#include "ink/strokes/internal/jni/in_progress_stroke_native.h"

#include <cstdint>
#include <optional>

#include "absl/log/absl_check.h"
#include "absl/status/status.h"
#include "absl/types/span.h"
#include "ink/brush/brush.h"
#include "ink/geometry/internal/jni/geometry_types_native.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/point.h"
#include "ink/geometry/rect.h"
#include "ink/jni/internal/native_object_helper.h"
#include "ink/jni/internal/status_native.h"
#include "ink/strokes/in_progress_stroke.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/internal/jni/in_progress_stroke_native_helper.h"
#include "ink/strokes/internal/jni/strokes_types_native.h"
#include "ink/strokes/stroke.h"
#include "ink/types/duration.h"
#include "ink/types/internal/float.h"

using ::ink::Brush;
using ::ink::Duration32;
using ::ink::InProgressStroke;
using ::ink::MeshFormat;
using ::ink::Point;
using ::ink::Rect;
using ::ink::Stroke;
using ::ink::StrokeInput;
using ::ink::StrokeInputBatch;
using ::ink::native::CastToMutableObject;
using ::ink::native::CastToObject;
using ::ink::native::DeleteNativeObject;
using ::ink::native::InProgressStrokeWrapper;
using ::ink::native::NewNativeObject;
using ::ink_internal::SaturatingFloatToInt;

extern "C" {

// Construct a native InProgressStroke and return a pointer to it as a long.
int64_t InProgressStrokeNative_create() {
  return NewNativeObject<InProgressStrokeWrapper>();
}

void InProgressStrokeNative_free(int64_t native_pointer) {
  DeleteNativeObject<InProgressStrokeWrapper>(native_pointer);
}

void InProgressStrokeNative_clear(int64_t native_pointer) {
  CastToMutableObject<InProgressStrokeWrapper>(native_pointer).Stroke().Clear();
}

// Starts the stroke with a brush.
void InProgressStrokeNative_start(int64_t native_pointer,
                                  int64_t brush_native_pointer, int noise_seed,
                                  float base_animation_phase) {
  CastToMutableObject<InProgressStrokeWrapper>(native_pointer)
      .Start(CastToObject<Brush>(brush_native_pointer), noise_seed,
             base_animation_phase);
}

bool InProgressStrokeNative_enqueueInputs(
    void* throw_from_status_pass_through, int64_t native_pointer,
    int64_t real_inputs_pointer, int64_t predicted_inputs_pointer,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  InProgressStroke& in_progress_stroke =
      CastToMutableObject<InProgressStrokeWrapper>(native_pointer).Stroke();
  if (absl::Status status = in_progress_stroke.EnqueueInputs(
          CastToObject<StrokeInputBatch>(real_inputs_pointer),
          CastToObject<StrokeInputBatch>(predicted_inputs_pointer));
      !status.ok()) {
    throw_from_status_callback(throw_from_status_pass_through, &status);
    return false;
  }
  return true;
}

bool InProgressStrokeNative_updateShape(
    void* throw_from_status_pass_through, int64_t native_pointer,
    int64_t j_current_elapsed_time_millis,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  if (absl::Status status =
          CastToMutableObject<InProgressStrokeWrapper>(native_pointer)
              .UpdateShape(Duration32::Millis(j_current_elapsed_time_millis));
      !status.ok()) {
    throw_from_status_callback(throw_from_status_pass_through, &status);
    return false;
  }
  return true;
}

void InProgressStrokeNative_finishInput(int64_t native_pointer) {
  CastToMutableObject<InProgressStrokeWrapper>(native_pointer)
      .Stroke()
      .FinishInputs();
}

bool InProgressStrokeNative_isInputFinished(int64_t native_pointer) {
  return CastToObject<InProgressStrokeWrapper>(native_pointer)
      .Stroke()
      .InputsAreFinished();
}

bool InProgressStrokeNative_isUpdateNeeded(int64_t native_pointer) {
  return CastToObject<InProgressStrokeWrapper>(native_pointer)
      .Stroke()
      .NeedsUpdate();
}

bool InProgressStrokeNative_changesWithTime(int64_t native_pointer) {
  return CastToObject<InProgressStrokeWrapper>(native_pointer)
      .Stroke()
      .ChangesWithTime();
}

int64_t InProgressStrokeNative_newStrokeFromCopy(int64_t native_pointer) {
  return NewNativeObject<Stroke>(
      CastToObject<InProgressStrokeWrapper>(native_pointer)
          .Stroke()
          .CopyToStroke());
}

int64_t InProgressStrokeNative_newStrokeFromPrunedCopy(int64_t native_pointer) {
  return NewNativeObject<Stroke>(
      CastToObject<InProgressStrokeWrapper>(native_pointer)
          .Stroke()
          .CopyToStroke(InProgressStroke::RetainAttributes::kUsedByThisBrush));
}

int InProgressStrokeNative_getInputCount(int64_t native_pointer) {
  return CastToObject<InProgressStrokeWrapper>(native_pointer)
      .Stroke()
      .InputCount();
}

int InProgressStrokeNative_getRealInputCount(int64_t native_pointer) {
  const InProgressStroke& in_progress_stroke =
      CastToObject<InProgressStrokeWrapper>(native_pointer).Stroke();
  return in_progress_stroke.RealInputCount();
}

int InProgressStrokeNative_getPredictedInputCount(int64_t native_pointer) {
  const InProgressStroke& in_progress_stroke =
      CastToObject<InProgressStrokeWrapper>(native_pointer).Stroke();
  return in_progress_stroke.PredictedInputCount();
}

void InProgressStrokeNative_populateInputs(
    int64_t native_pointer, int64_t mutable_stroke_input_batch_pointer,
    int from, int to) {
  const InProgressStroke& in_progress_stroke =
      CastToObject<InProgressStrokeWrapper>(native_pointer).Stroke();
  StrokeInputBatch& batch =
      CastToMutableObject<StrokeInputBatch>(mutable_stroke_input_batch_pointer);
  batch.Clear();
  const StrokeInputBatch& inputs = in_progress_stroke.GetInputs();
  for (int i = from; i < to; ++i) {
    // The input here should have already been validated.
    ABSL_CHECK_OK(batch.Append(inputs.Get(i)));
  }
  batch.SetNoiseSeed(inputs.GetNoiseSeed());
  batch.SetBasePaintAnimationPhase(inputs.GetBasePaintAnimationPhase());
}

StrokesNative_StrokeInput InProgressStrokeNative_getInput(
    int64_t native_pointer, int index) {
  const InProgressStroke& in_progress_stroke =
      CastToObject<InProgressStrokeWrapper>(native_pointer).Stroke();
  StrokeInput input = in_progress_stroke.GetInputs().Get(index);
  return {.tool_type_int = static_cast<int>(input.tool_type),
          .x = input.position.x,
          .y = input.position.y,
          .elapsed_time_millis =
              SaturatingFloatToInt<int64_t>(input.elapsed_time.ToMillis()),
          .stroke_unit_length_cm = input.stroke_unit_length.ToCentimeters(),
          .pressure = input.pressure,
          .tilt_radians = input.tilt.ValueInRadians(),
          .orientation_radians = input.orientation.ValueInRadians(),
          .barrel_twist_radians = input.barrel_twist.ValueInRadians()};
}

float InProgressStrokeNative_getBasePaintAnimationPhase(
    int64_t native_pointer) {
  return CastToObject<InProgressStrokeWrapper>(native_pointer)
      .Stroke()
      .GetInputs()
      .GetBasePaintAnimationPhase();
}

int InProgressStrokeNative_getBrushCoatCount(int64_t native_pointer) {
  return CastToObject<InProgressStrokeWrapper>(native_pointer)
      .Stroke()
      .BrushCoatCount();
}

bool InProgressStrokeNative_hasMeshBounds(int64_t native_pointer,
                                          int coat_index) {
  return !CastToObject<InProgressStrokeWrapper>(native_pointer)
              .Stroke()
              .GetMeshBounds(coat_index)
              .IsEmpty();
}

GeometryNative_Box InProgressStrokeNative_getMeshBounds(int64_t native_pointer,
                                                        int coat_index) {
  const std::optional<Rect>& mesh_bounds =
      CastToObject<InProgressStrokeWrapper>(native_pointer)
          .Stroke()
          .GetMeshBounds(coat_index)
          .AsRect();
  ABSL_CHECK(mesh_bounds.has_value());
  return {.x_min = mesh_bounds->XMin(),
          .y_min = mesh_bounds->YMin(),
          .x_max = mesh_bounds->XMax(),
          .y_max = mesh_bounds->YMax()};
}

bool InProgressStrokeNative_hasUpdatedRegion(int64_t native_pointer) {
  return !CastToObject<InProgressStrokeWrapper>(native_pointer)
              .Stroke()
              .GetUpdatedRegion()
              .IsEmpty();
}

GeometryNative_Box InProgressStrokeNative_getUpdatedRegion(
    int64_t native_pointer) {
  const std::optional<Rect>& updated_region =
      CastToObject<InProgressStrokeWrapper>(native_pointer)
          .Stroke()
          .GetUpdatedRegion()
          .AsRect();
  ABSL_CHECK(updated_region.has_value());
  return {.x_min = updated_region->XMin(),
          .y_min = updated_region->YMin(),
          .x_max = updated_region->XMax(),
          .y_max = updated_region->YMax()};
}

void InProgressStrokeNative_resetUpdatedRegion(int64_t native_pointer) {
  CastToMutableObject<InProgressStrokeWrapper>(native_pointer)
      .Stroke()
      .ResetUpdatedRegion();
}

int InProgressStrokeNative_getOutlineCount(int64_t native_pointer,
                                           int coat_index) {
  return CastToObject<InProgressStrokeWrapper>(native_pointer)
      .Stroke()
      .GetCoatOutlines(coat_index)
      .size();
}

int InProgressStrokeNative_getOutlineVertexCount(int64_t native_pointer,
                                                 int coat_index,
                                                 int outline_index) {
  return CastToObject<InProgressStrokeWrapper>(native_pointer)
      .Stroke()
      .GetCoatOutlines(coat_index)[outline_index]
      .size();
}

GeometryNative_Vec InProgressStrokeNative_getOutlinePosition(
    int64_t native_pointer, int coat_index, int outline_index,
    int outline_vertex_index) {
  const InProgressStroke& in_progress_stroke =
      CastToObject<InProgressStrokeWrapper>(native_pointer).Stroke();
  absl::Span<const uint32_t> outline =
      in_progress_stroke.GetCoatOutlines(coat_index)[outline_index];
  const Point& position = in_progress_stroke.GetMesh(coat_index)
                              .VertexPosition(outline[outline_vertex_index]);
  return {.x = position.x, .y = position.y};
}

GeometryNative_Vec InProgressStrokeNative_getPosition(int64_t native_pointer,
                                                      int coat_index,
                                                      int partition_index,
                                                      int vertex_index) {
  const InProgressStroke& in_progress_stroke =
      CastToObject<InProgressStrokeWrapper>(native_pointer).Stroke();
  const Point& position =
      in_progress_stroke.GetMesh(coat_index).VertexPosition(vertex_index);
  return {.x = position.x, .y = position.y};
}

int InProgressStrokeNative_getMeshPartitionCount(int64_t native_pointer,
                                                 int coat_index) {
  return CastToObject<InProgressStrokeWrapper>(native_pointer)
      .MeshPartitionCount(coat_index);
}

int InProgressStrokeNative_getVertexCount(int64_t native_pointer,
                                          int coat_index, int mesh_index) {
  return CastToObject<InProgressStrokeWrapper>(native_pointer)
      .VertexCount(coat_index, mesh_index);
}

// Return a newly allocated copy of the given `Mesh`'s `MeshFormat`.
int64_t InProgressStrokeNative_newCopyOfMeshFormat(int64_t native_pointer,
                                                   int coat_index) {
  const InProgressStrokeWrapper& in_progress_stroke_wrapper =
      CastToObject<InProgressStrokeWrapper>(native_pointer);
  return NewNativeObject<MeshFormat>(
      in_progress_stroke_wrapper.Stroke().GetMeshFormat(coat_index));
}

}  // extern "C"

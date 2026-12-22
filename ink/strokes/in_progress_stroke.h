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

#ifndef INK_STROKES_IN_PROGRESS_STROKE_H_
#define INK_STROKES_IN_PROGRESS_STROKE_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

#include "absl/base/nullability.h"
#include "absl/container/inlined_vector.h"
#include "absl/log/absl_check.h"
#include "absl/status/status.h"
#include "absl/types/span.h"
#include "ink/brush/brush.h"
#include "ink/geometry/box_accumulator.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/mutable_mesh.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/internal/stroke_input_modeler.h"
#include "ink/strokes/internal/stroke_shape_builder.h"
#include "ink/strokes/stroke.h"
#include "ink/types/duration.h"

namespace ink {

namespace native {
class InProgressStrokeWrapper;
}  // namespace native

// An `InProgressStroke` can be used to efficiently build a stroke over multiple
// rendering frames with incremental inputs.
//
// An object of this type incrementally builds a `MutableMesh` that can be used
// to draw the stroke with a triangle mesh renderer. Depending on the `Brush`,
// it also builds one or more outlines that can be used to draw the stroke with
// a path-based renderer.
//
// Using an object of this type typically consists of:
//   1. Beginning a stroke by calling `Start()` with a chosen `Brush`.
//   2. Repeatedly updating the stroke by:
//       a) Calling `EnqueueInputs()` with any new real and predicted stroke
//          inputs.
//       b) Calling `UpdateShape()` when `NeedsUpdate()` is true and new
//          geometry is needed for rendering.
//       c) Rendering the current stroke mesh or outlines either via a provided
//          renderer that accepts an `InProgressStroke` or using the various
//          getters on this type with a custom renderer.
//   3. Calling `FinishInputs()` once there are no more inputs for this stroke
//      (e.g. the user lifts the stylus from the screen).
//   4. Continuing to call `UpdateShape()` and render after `FinishInputs()`
//      until `NeedsUpdate()` returns false (to apply `FinishInputs()` and
//      any remaining queued inputs, clear predicted inputs, and allow any
//      lingering brush animations to complete).
//   5. Extracting the completed stroke by calling `CopyToStroke()`.
//   6. Preferably, reusing the allocations in this object by persisting it and
//      going back to step 1.
class InProgressStroke {
 public:
  // Defines a policy for which mesh attributes should be retained when
  // constructing the final stroke.
  enum class RetainAttributes {
    // Retain all mesh attributes, even ones that are not needed for the current
    // brush. This allows the brush paint for the stroke to be changed later
    // without needing to regenerate the mesh.
    kAll,
    // Retain only the mesh attributes that are needed for the current
    // brush. This saves on memory, but means that the mesh may need to be
    // regenerated if the brush paint is changed.
    kUsedByThisBrush,
  };

  InProgressStroke() = default;
  InProgressStroke(InProgressStroke&&) = default;
  InProgressStroke(const InProgressStroke&) = delete;
  InProgressStroke& operator=(const InProgressStroke&) = delete;
  InProgressStroke& operator=(InProgressStroke&&) = default;
  ~InProgressStroke() = default;

  // Clears the in progress stroke without starting a new one.
  //
  // This includes clearing or resetting any existing inputs, mesh data, and
  // updated region.  This is functionally equivalent to replacing this
  // `InProgressStroke` with a newly-constructed one, except that using
  // `Clear()` allows existing allocations within the `InProgressStroke` to be
  // reused, making it slightly more efficient.
  void Clear();

  // Clears and starts a new stroke with the given `brush`.
  //
  // `noise_seed` is a per-stroke seed value that is combined with each
  // `BrushBehavior::NoiseNode::seed` in `brush` (across all brush coats and
  // behaviors) to seed noise generators, so that different strokes drawn with
  // the same brush can look different. Because `noise_seed` defaults to zero,
  // callers that want per-stroke variation should supply a different (e.g.
  // random) value for each stroke. This seed is recorded on `GetInputs()` (and
  // preserved on the `Stroke` returned by `CopyToStroke()`), and is unaffected
  // by the noise seed of batches passed to `EnqueueInputs()`.
  //
  // `base_animation_phase` should be in the range [0, 1), and determines the
  // stroke's overall animation progress at some arbitrary zero clock state, so
  // that different strokes can be animated correctly relative to each other.
  //
  // This includes clearing or resetting any existing inputs, mesh data, and
  // updated region. This method must be called at least once after construction
  // before starting to call `EnqueueInputs()` or `UpdateShape()`.
  void Start(const Brush& brush, uint32_t noise_seed = 0,
             float base_animation_phase = 0.0f);

  // Enqueues the incremental `real_inputs` and sets the prediction to
  // `predicted_inputs`, overwriting any previous prediction. Only adds the
  // inputs with valid position and time with respect to the existing
  // `InProgressStroke` (see also comments in `StrokeInputBatch::Append` and
  // input_validation_helpers.h for additional details).
  //
  // This method requires that:
  //   * `Start()` has been previously called to set the current `Brush`.
  //   * `FinishInputs()` has not been called since the last call to `Start()`.
  //   * `real_inputs` and `predicted_inputs` have the same tooltype and
  //      format for optional attributes as the previously added real input.
  //
  // Note that either one or both of `real_inputs` and `predicted_inputs` may be
  // empty.
  //
  // Queued inputs will be processed on the next call to `UpdateShape()`.
  absl::Status EnqueueInputs(const StrokeInputBatch& real_inputs,
                             const StrokeInputBatch& predicted_inputs);

  // Indicates that the inputs for the current stroke are finished and discards
  // any queued predicted inputs. After calling this, it is an error to call
  // `EnqueueInputs()` until `Start()` is called again to start a new stroke.
  // This method is idempotent; it has no effect if `Start()` was never called,
  // or if this method has already been called since the last call to `Start()`.
  //
  // Like `EnqueueInputs()`, this does not immediately update stroke geometry or
  // clear already-processed predicted inputs; the finished-input state will be
  // applied on the next call to `UpdateShape()`.
  void FinishInputs();

  // Updates the stroke geometry up to the given duration since the start of the
  // stroke (relative to the same zero point as `StrokeInput::elapsed_time`).
  // This will consume any inputs queued up by calls to `EnqueueInputs()` and
  // any pending `FinishInputs()` call, and cause brush animations (if any) to
  // progress up to the specified time. Any stroke geometry resulting from
  // previously-predicted input from before the previous call to this method
  // will be cleared.
  //
  // This method requires that:
  //   * `Start()` has been previously called to set the current `Brush`.
  //   * The value of `current_elapsed_time` passed into this method over the
  //     course of a single stroke must be non-decreasing and non-negative.
  //
  // If the above requirements are not satisfied, an error is returned and this
  // object is left in the state it had prior to the call.
  //
  // Generally, call this in sync with the animation clock so shape animations
  // progress smoothly at their intended rate. To force time-based shape effects
  // to finish immediately rather than animating smoothly (for example, when
  // backgrounding the app or saving a document without waiting for lingering
  // animations to complete), pass `Duration32::Infinite()`; doing so while the
  // stroke is being rendered may look choppy.
  absl::Status UpdateShape(Duration32 current_elapsed_time);

  // Returns true if `FinishInputs()` has been called since the last call to
  // `Start()`, or if `Start()` hasn't been called yet. If this returns true, it
  // is an error to call `EnqueueInputs()`.
  bool InputsAreFinished() const;

  // Returns true if calling `UpdateShape()` would have any effect on the stroke
  // (and should thus be called before the next render), or false if no calls to
  // `UpdateShape()` are currently needed. Specifically:
  //   * If the brush has one or more timed animation behavior that are still
  //     active (which can be true even after inputs are finished), returns
  //     true.
  //   * If there are no active animation behaviors, but there are pending
  //     inputs from an `EnqueueInputs()` call or a `FinishInputs()` call that
  //     have not yet been consumed by a call to `UpdateShape()`, returns true.
  //   * Otherwise, returns false.
  //
  // Once `InputsAreFinished()` returns true and this method returns false, the
  // stroke is considered "dry", and will not change any further until the next
  // call to `Start()`.
  bool NeedsUpdate() const;

  // Returns true if the stroke's geometry changes with the passage of time
  // (denoted by new values being passed to `UpdateShape()`), even if no new
  // inputs are provided via `EnqueueInputs()`. This is the case if the brush
  // has one or more timed animation behavior that are still active (which can
  // be true even after inputs are finished).
  //
  // This is similar to `NeedsUpdate()`, except that it ignores whether inputs
  // are finished or pending.
  bool ChangesWithTime() const;

  // Returns a pointer to the current brush, or `nullptr` if `Start()` has not
  // been called.
  const Brush* absl_nullable GetBrush() const;

  // Returns the number of `BrushCoats` for the current brush, or zero if
  // `Start()` has not been called. The returned value is an exclusive upper
  // bound to the `coat_index` parameters that may be passed to the `GetMesh()`
  // and `GetMeshBounds()` methods.
  uint32_t BrushCoatCount() const;

  // Returns all of the current inputs in the stroke that have been processed by
  // a call to `UpdateShape()` (and are thus reflected in the current stroke
  // geometry). This includes all of the real inputs followed by the most
  // recently-processed sequence of predicted inputs, but does *not* include any
  // inputs that have been passed to `EnqueueInputs()` since the last call to
  // `UpdateShape()`.
  const StrokeInputBatch& GetInputs() const;

  // Returns the count of all current inputs processed in the stroke. This
  // includes all of the real inputs as well as the most-recently-processed
  // sequence of predicted inputs.
  int InputCount() const { return processed_inputs_.Size(); }

  // Returns the count of current inputs excluding predicted inputs.
  int RealInputCount() const { return real_input_count_; }

  // Returns the count of the most-recently-processed sequence of predicted
  // inputs.
  int PredictedInputCount() const { return InputCount() - RealInputCount(); }

  // Returns the mesh format used by any meshes generated for the specified coat
  // of paint.
  const MeshFormat& GetMeshFormat(uint32_t coat_index) const;

  // Returns the currently-generated mesh for the specified coat of paint, which
  // includes geometry generated from all of the real inputs and the current
  // predicted inputs as of the last call to `Start()` or `UpdateShape()`. This
  // geometry will *not* reflect any inputs that have been passed to
  // `EnqueueInputs()` since the last call to `UpdateShape()`.
  //
  // TODO: b/295166196 - Once `MutableMesh` always uses 16-bit indices, rename
  // this method to `GetMeshes` and change it to return an `absl::Span<const
  // MutableMesh>`.
  const MutableMesh& GetMesh(uint32_t coat_index) const;

  // Returns the bounding region of the current positions in the mesh for the
  // specified coat of paint.
  const BoxAccumulator& GetMeshBounds(uint32_t coat_index) const;

  // Returns zero or more non-empty spans of vertex indices, one for each of the
  // stroke outlines for the specified coat of paint. There will be at least one
  // outline for each brush tip if the stroke is non-empty. Stroke coats with
  // discontinuous geometry will always have multiple outlines, but even
  // continuous geometry may be drawn with multiple overlapping outlines when
  // this improves rendering quality or performance.
  //
  // Every returned index value can be used to get an outline position from the
  // `MutableMesh` returned by `GetMesh()`.
  //
  // The first and last elements in each span reference the vertices at the end
  // of the stroke outline. The indices traverse the mesh such that the outline
  // has a negative winding number when viewed from the positive z-axis. That
  // is, the outline positions are in clockwise order if the y-axis points up,
  // counter-clockwise order if the y-axis points down.
  absl::Span<const absl::Span<const uint32_t>> GetCoatOutlines(
      uint32_t coat_index) const;

  // Returns the bounding rectangle of mesh positions added, modified, or
  // removed by calls to `UpdateShape()` since the most recent call to `Start()`
  // or `ResetUpdatedRegion()`.
  const BoxAccumulator& GetUpdatedRegion() const;
  void ResetUpdatedRegion();

  // Copies the current input, brush, and geometry as of the last call to
  // `Start()` or `UpdateShape()` to a new `Stroke`.
  //
  // The resulting `Stroke` will not be modified if further inputs are added
  // to this `InProgressStroke`, and a `Stroke` created by another call to
  // this method will not modify or be connected in any way to the first
  // `Stroke`.
  Stroke CopyToStroke(
      RetainAttributes retain_attributes = RetainAttributes::kAll) const;

 private:
  // TODO(b/294561921): Remove the `InProgressStrokeWrapper` forward
  // declaration, this friend declaration, and `UpdateShapeInternal()` once
  // `InProgressStrokeWrapper` is removed.
  friend class native::InProgressStrokeWrapper;

  // Updates stroke geometry like `UpdateShape()`. When
  // `first_changed_index_offsets` is non-null, clears it and populates it with
  // `StrokeShapeUpdate::first_index_offset` per coat (leaving it empty when no
  // coat update runs).
  absl::Status UpdateShapeInternal(
      Duration32 current_elapsed_time,
      absl::InlinedVector<std::optional<uint32_t>, 1>* absl_nullable
          first_changed_index_offsets);

  // Validates that `real_inputs` and `predicted_inputs` have consistent
  // attributes with the `InProgressStroke`.
  absl::Status ValidateNewInputsAttributes(
      const StrokeInputBatch& real_inputs,
      const StrokeInputBatch& predicted_inputs) const;

  // Returns the index of the first input in `new_inputs` that has a position
  // and time that is valid with respect to the last input in the
  // `InProgressStroke`.
  // The returned index is in [0, new_inputs.Size()]. A value of
  // new_inputs.Size() indicates that none of the inputs are valid.
  int GetFirstValidInput(const StrokeInputBatch& new_inputs) const;

  absl::Status ValidateNewElapsedTime(Duration32 current_elapsed_time) const;

  // Whether `UpdateShape` might be needed due to a prior call to
  // `EnqueueInputs`.
  bool HasQueuedInputs() const;

  // Whether `FinishInputs()` has been called since `Start()`, and has not yet
  // been propagated to `input_modeler_` by a call to `UpdateShape()`.
  bool HasPendingFinishInputs() const;

  std::optional<Brush> brush_;
  // Real and predicted inputs that have been queued by calls to
  // `EnqueueInputs()` since the last call to `UpdateShape()`.
  StrokeInputBatch queued_real_inputs_;
  StrokeInputBatch queued_predicted_inputs_;
  // True if `EnqueueInputs()` has been called since the last call to
  // `UpdateShape()`. Used to distinguish between the cases where
  // `UpdateShape()` is called with no new inputs (e.g. to advance animations)
  // vs. explicitly calling `EnqueueInputs()` with empty inputs to clear
  // previously predicted inputs.
  bool queued_inputs_since_last_update_shape_ = false;
  // Inputs (combined real and predicted) that have already been processed by a
  // call to `UpdateShape()`, and are reflected in the current
  // `StrokeShapeBuilder` geometry.
  StrokeInputBatch processed_inputs_;
  // The number of inputs in `processed_inputs_`, starting from the beginning,
  // that are real inputs; the rest (if any) are predicted inputs.
  size_t real_input_count_ = 0;
  // The largest elapsed time passed to `UpdateShape()` since the last call to
  // `Start()`.
  Duration32 current_elapsed_time_ = Duration32::Zero();
  // A single input modeler for the stroke, which is used for all brush coats.
  strokes_internal::StrokeInputModeler input_modeler_;
  // A vector of non-null `StrokeShapeBuilder`s with at least one entry for each
  // `BrushCoat` in the current brush (and potentially more; in order to cache
  // allocations, we never shrink this vector). Each builder is heap-allocated
  // because `StrokeShapeBuilder` is non-movable while `InProgressStroke` is
  // movable.
  absl::InlinedVector<
      absl_nonnull std::unique_ptr<strokes_internal::StrokeShapeBuilder>, 1>
      shape_builders_;
  // The region updated by `UpdateShape()` since the last call to `Start()` or
  // `ResetUpdatedRegion()`.
  BoxAccumulator updated_region_;
  // True if `FinishInputs()` has been called since the last call to `Start()`,
  // or if `Start()` hasn't been called yet.
  bool inputs_are_finished_ = true;
};

// ---------------------------------------------------------------------------
//                     Implementation details below

inline void InProgressStroke::FinishInputs() {
  inputs_are_finished_ = true;
  queued_predicted_inputs_.Clear();
}

inline bool InProgressStroke::InputsAreFinished() const {
  return inputs_are_finished_;
}

inline const Brush* absl_nullable InProgressStroke::GetBrush() const {
  return brush_.has_value() ? &*brush_ : nullptr;
}

inline uint32_t InProgressStroke::BrushCoatCount() const {
  return brush_.has_value() ? brush_->CoatCount() : 0;
}

inline const StrokeInputBatch& InProgressStroke::GetInputs() const {
  return processed_inputs_;
}

inline const MeshFormat& InProgressStroke::GetMeshFormat(
    uint32_t coat_index) const {
  ABSL_CHECK_LT(coat_index, BrushCoatCount());
  return shape_builders_[coat_index]->GetMeshFormat();
}

inline const MutableMesh& InProgressStroke::GetMesh(uint32_t coat_index) const {
  ABSL_CHECK_LT(coat_index, BrushCoatCount());
  return shape_builders_[coat_index]->GetMesh();
}

inline const BoxAccumulator& InProgressStroke::GetMeshBounds(
    uint32_t coat_index) const {
  ABSL_CHECK_LT(coat_index, BrushCoatCount());
  return shape_builders_[coat_index]->GetMeshBounds();
}

inline absl::Span<const absl::Span<const uint32_t>>
InProgressStroke::GetCoatOutlines(uint32_t coat_index) const {
  ABSL_CHECK_LT(coat_index, BrushCoatCount());
  return shape_builders_[coat_index]->GetOutlines();
}

inline const BoxAccumulator& InProgressStroke::GetUpdatedRegion() const {
  return updated_region_;
}

inline void InProgressStroke::ResetUpdatedRegion() { updated_region_.Reset(); }

}  // namespace ink

#endif  // INK_STROKES_IN_PROGRESS_STROKE_H_

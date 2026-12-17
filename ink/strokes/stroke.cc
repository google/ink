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

#include "ink/strokes/stroke.h"

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/base/nullability.h"
#include "absl/log/absl_check.h"
#include "absl/log/absl_log.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/types/span.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_coat.h"
#include "ink/brush/brush_family.h"
#include "ink/color/color.h"
#include "ink/geometry/affine_transform.h"
#include "ink/geometry/partitioned_mesh.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/strokes/internal/stroke_input_modeler.h"
#include "ink/strokes/internal/stroke_segmentation.h"
#include "ink/strokes/internal/stroke_shape_builder.h"
#include "ink/strokes/internal/stroke_subtraction.h"
#include "ink/strokes/internal/stroke_vertex.h"
#include "ink/types/duration.h"

namespace ink {

using ::ink::strokes_internal::StrokeInputModeler;
using ::ink::strokes_internal::StrokeShapeBuilder;
using ::ink::strokes_internal::StrokeVertex;

Stroke::Stroke(const Brush& brush)
    : brush_(brush),
      shape_(PartitionedMesh::WithEmptyGroups(brush_.CoatCount())) {}

Stroke::Stroke(const Brush& brush, const StrokeInputBatch& inputs)
    : brush_(brush), inputs_(inputs) {
  RegenerateShape();
}

Stroke::Stroke(const Brush& brush, const StrokeInputBatch& inputs,
               const PartitionedMesh& shape)
    : brush_(brush), inputs_(inputs), shape_(shape) {
  ABSL_CHECK_EQ(shape_.RenderGroupCount(), brush_.CoatCount())
      << "`shape` must have one render group per brush coat in `brush`";
}

void Stroke::SetBrushAndInputs(const Brush& brush,
                               const StrokeInputBatch& inputs) {
  brush_ = brush;
  inputs_ = inputs;
  RegenerateShape();
}

bool Stroke::ShapeSupportsBrush(const Brush& other_brush) const {
  return brush_.GetSize() == other_brush.GetSize() &&
         brush_.GetEpsilon() == other_brush.GetEpsilon() &&
         ShapeSupportsBrushFamily(other_brush.GetFamily());
}

bool Stroke::ShapeSupportsBrushFamily(
    const BrushFamily& other_brush_family) const {
  const BrushFamily& brush_family = brush_.GetFamily();
  if (brush_family.GetInputModel() != other_brush_family.GetInputModel() ||
      brush_family.GetCoats().size() != other_brush_family.GetCoats().size()) {
    return false;
  }
  for (size_t i = 0; i < brush_family.GetCoats().size(); ++i) {
    const BrushCoat& coat = brush_family.GetCoats()[i];
    const BrushCoat& other_coat = other_brush_family.GetCoats()[i];
    if (coat.tip != other_coat.tip ||
        !other_coat.IsCompatibleWith(shape_.RenderGroupFormat(i))) {
      return false;
    }
  }
  return true;
}

void Stroke::SetBrush(const Brush& brush) {
  bool needs_regenerate = !ShapeSupportsBrush(brush);
  brush_ = brush;
  if (needs_regenerate) {
    RegenerateShape();
  }
}

void Stroke::SetBrushFamily(const BrushFamily& brush_family) {
  bool needs_regenerate = !ShapeSupportsBrushFamily(brush_family);
  brush_.SetFamily(brush_family);
  if (needs_regenerate) {
    RegenerateShape();
  }
}

void Stroke::SetBrushColor(const Color& color) { brush_.SetColor(color); }

absl::Status Stroke::SetBrushSize(float size) {
  if (size == brush_.GetSize()) {
    return absl::OkStatus();
  }
  ABSL_RETURN_IF_ERROR(brush_.SetSize(size));
  RegenerateShape();
  return absl::OkStatus();
}

absl::Status Stroke::SetBrushEpsilon(float epsilon) {
  if (epsilon == brush_.GetEpsilon()) {
    return absl::OkStatus();
  }
  ABSL_RETURN_IF_ERROR(brush_.SetEpsilon(epsilon));
  RegenerateShape();
  return absl::OkStatus();
}

void Stroke::SetInputs(const StrokeInputBatch& inputs) {
  inputs_.Clear();
  ABSL_CHECK_OK(inputs_.Append(inputs));
  RegenerateShape();
}

namespace {

// Resources for stroke shape generation grouped into a struct for simpler
// `thread_local` variable creation in `RegenerateShape()` below.
struct ShapeGenerationResources {
  StrokeInputModeler input_modeler;
  std::vector<absl_nonnull std::unique_ptr<StrokeShapeBuilder>> builders;
  std::vector<StrokeVertex::CustomPackingArray> custom_packing_arrays;
  std::vector<PartitionedMesh::MutableMeshGroup> mesh_groups;
};

}  // namespace

void Stroke::RegenerateShape() {
  // Create thread local stroke shape resources to save allocations if
  // `thread_local` is supported, which is almost always. If not, fall back to a
  // regular local variable.
#ifdef ABSL_HAVE_THREAD_LOCAL
  thread_local
#endif
      ShapeGenerationResources shape_gen;

  absl::Span<const BrushCoat> coats = brush_.GetCoats();
  size_t num_coats = coats.size();
  if (num_coats == 0 || inputs_.IsEmpty()) {
    shape_ = PartitionedMesh::WithEmptyGroups(brush_.CoatCount());
    return;
  }

  // If necessary, expand the thread-local builders vector to the number of
  // brush coats. In order to cache all the allocations within, we never shrink
  // this vector.
  while (shape_gen.builders.size() < num_coats) {
    shape_gen.builders.push_back(std::make_unique<StrokeShapeBuilder>());
  }
  shape_gen.custom_packing_arrays.clear();
  shape_gen.custom_packing_arrays.reserve(num_coats);
  shape_gen.mesh_groups.clear();
  shape_gen.mesh_groups.reserve(num_coats);

  // A finished stroke has finished inputs and all of its time-based behaviors
  // (`kTimeSinceInputInSeconds`, `kTimeSinceStrokeEndInSeconds`, and
  // `kTimeFromInputToStrokeEndInSeconds`) evaluated at completion. Passing an
  // infinite duration to `ExtendStroke()` advances `kTimeSince*` behaviors to
  // their completed state without scanning each behavior's range bounds, and
  // `FinishStrokeInputs()` (which must follow `ExtendStroke()`) anchors
  // `kTimeFromInputToStrokeEndInSeconds` to the last input and enables
  // `kTimeSinceStrokeEndInSeconds`.
  shape_gen.input_modeler.StartStroke(brush_.GetFamily().GetInputModel(),
                                      brush_.GetEpsilon());
  shape_gen.input_modeler.ExtendStroke(inputs_, StrokeInputBatch(),
                                       Duration32::Infinite());
  shape_gen.input_modeler.FinishStrokeInputs();

  for (size_t i = 0; i < num_coats; ++i) {
    StrokeShapeBuilder& builder = *shape_gen.builders[i];
    builder.StartStroke(coats[i], brush_.GetSize(), brush_.GetEpsilon(),
                        inputs_.GetNoiseSeed());
    builder.ExtendStroke(shape_gen.input_modeler);

    shape_gen.custom_packing_arrays.push_back(
        StrokeVertex::MakeCustomPackingArray(builder.GetMeshFormat()));

    shape_gen.mesh_groups.push_back({
        .mesh = &builder.GetMesh(),
        .outlines = builder.GetOutlines(),
        .packing_params = shape_gen.custom_packing_arrays.back().Values(),
    });
  }

  absl::StatusOr<PartitionedMesh> partitioned_mesh =
      PartitionedMesh::FromMutableMeshGroups(shape_gen.mesh_groups);
  if (!partitioned_mesh.ok()) {
    ABSL_LOG(WARNING) << "Failed to create PartitionedMesh: "
                      << partitioned_mesh.status();
  }
  shape_ = partitioned_mesh.ok() ? *std::move(partitioned_mesh)
                                 : PartitionedMesh::WithEmptyGroups(num_coats);
  ABSL_DCHECK_EQ(shape_.RenderGroupCount(), brush_.CoatCount());
}

Stroke Stroke::Subtract(const PartitionedMesh& mask_shape,
                        const AffineTransform& mask_transform,
                        const AffineTransform& stroke_transform) const {
  absl::StatusOr<PartitionedMesh> remaining_mesh =
      strokes_internal::Subtract(shape_, stroke_transform, mask_shape,
                                 mask_transform, brush_.GetEpsilon());
  if (!remaining_mesh.ok()) return *this;

  return Stroke(brush_, inputs_, *remaining_mesh);
}

std::vector<Stroke> Stroke::Split(const AffineTransform& stroke_transform,
                                  float tolerance) const {
  absl::StatusOr<std::vector<PartitionedMesh>> partitioned_meshes =
      strokes_internal::SegmentSpatially(shape_, stroke_transform, tolerance);
  if (!partitioned_meshes.ok()) return {*this};

  std::vector<Stroke> results;
  results.reserve(partitioned_meshes->size());
  for (PartitionedMesh& mesh : *partitioned_meshes) {
    results.emplace_back(brush_, inputs_, std::move(mesh));
  }
  return results;
}

}  // namespace ink

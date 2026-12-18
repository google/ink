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

#include "ink/storage/partitioned_mesh.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "absl/log/absl_check.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/types/span.h"
#include "ink/geometry/mesh.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/mesh_index_types.h"
#include "ink/geometry/mutable_mesh.h"
#include "ink/geometry/partitioned_mesh.h"
#include "ink/storage/mesh.h"
#include "ink/storage/mesh_format.h"
#include "ink/storage/numeric_run.h"
#include "ink/storage/proto/coded_numeric_run.pb.h"
#include "ink/storage/proto/mesh.pb.h"
#include "ink/strokes/internal/stroke_anti_aliasing.h"
#include "ink/strokes/internal/stroke_vertex.h"

namespace ink {
namespace {

using ::ink::strokes_internal::StrokeVertex;

bool HasOpacityShiftAttribute(const MeshFormat& format) {
  return StrokeVertex::FindAttributeIndices(format).opacity_shift != -1;
}

// Returns whether `format` contains all attributes required for rendering
// (`kOpacityShift` and the four anti-aliasing attributes). See
// `AddRequiredAttributeIds` in `ink/brush/brush_coat.cc` and
// `GetValidatedStrokeAttributeTypesAndOffsets` in
// `rendering/common/stroke_attribute_helpers.cc` for the attributes and
// ordering required for rendering.
// TODO(b/572902140): Consolidate the utility functions for checking for
// necessary attributes in an appropriate place.
bool HasRequiredRenderingAttributes(const MeshFormat& format) {
  return HasOpacityShiftAttribute(format) &&
         strokes_internal::HasAntiAliasingAttributes(format);
}

bool HasRequiredRenderingAttributes(
    absl::Span<const PartitionedMesh::MeshGroup> groups) {
  for (const PartitionedMesh::MeshGroup& group : groups) {
    if (group.meshes.empty()) continue;
    if (!HasRequiredRenderingAttributes(group.meshes[0].Format())) return false;
  }
  return true;
}

// Returns a copy of `format` with any missing required rendering attributes
// (`kOpacityShift` immediately after `kPosition`, and the four anti-aliasing
// attributes at the end) added using their default packed types.
absl::StatusOr<MeshFormat> AddMissingRequiredAttributes(
    const MeshFormat& format) {
  using AttributeId = MeshFormat::AttributeId;
  using AttributeType = MeshFormat::AttributeType;

  std::vector<std::pair<AttributeType, AttributeId>> attrs;
  for (const MeshFormat::Attribute& attr : format.Attributes()) {
    attrs.push_back({attr.type, attr.id});
  }

  if (!HasOpacityShiftAttribute(format)) {
    attrs.insert(attrs.begin() + format.PositionAttributeIndex() + 1,
                 {AttributeType::kFloat1PackedInOneUnsignedByte,
                  AttributeId::kOpacityShift});
  }

  if (!strokes_internal::HasAntiAliasingAttributes(format)) {
    attrs.push_back({AttributeType::kFloat2PackedInThreeUnsignedBytes_XY12,
                     AttributeId::kSideDerivative});
    attrs.push_back({AttributeType::kFloat1PackedInOneUnsignedByte,
                     AttributeId::kSideLabel});
    attrs.push_back({AttributeType::kFloat2PackedInThreeUnsignedBytes_XY12,
                     AttributeId::kForwardDerivative});
    attrs.push_back({AttributeType::kFloat1PackedInOneUnsignedByte,
                     AttributeId::kForwardLabel});
  }

  if (attrs.size() > StrokeVertex::kMaxAttributeCount) {
    return absl::InvalidArgumentError(
        "Maximum number of stroke attributes exceeded.");
  }
  return MeshFormat::Create(attrs,
                            MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
}

// Combines non-empty `group.meshes` (all having the same `MeshFormat`) into a
// single `MutableMesh` with missing required rendering attributes added
// (initialized to 0), remaps `group.outlines` into `outlines`, and validates
// triangles.
absl::Status CombineMeshesToMutableMesh(
    const PartitionedMesh::MeshGroup& group, MutableMesh& mutable_mesh,
    std::vector<std::vector<uint32_t>>& outlines) {
  const MeshFormat& src_format = group.meshes[0].Format();
  size_t num_src_attrs = src_format.Attributes().size();
  size_t pos_attr_index = src_format.PositionAttributeIndex();

  bool should_add_opacity_shift = !HasOpacityShiftAttribute(src_format);

  ABSL_ASSIGN_OR_RETURN(MeshFormat target_format,
                        AddMissingRequiredAttributes(src_format));
  mutable_mesh = MutableMesh(target_format);

  // Copy the mesh.
  std::vector<uint32_t> vertex_offsets;
  for (const Mesh& mesh : group.meshes) {
    uint32_t vertex_offset = mutable_mesh.VertexCount();

    for (uint32_t v = 0; v < mesh.VertexCount(); ++v) {
      mutable_mesh.AppendVertex(mesh.VertexPosition(v));
      for (size_t src_attr = 0; src_attr < num_src_attrs; ++src_attr) {
        if (src_attr == pos_attr_index) continue;
        size_t dst_attr = should_add_opacity_shift && src_attr > pos_attr_index
                              ? src_attr + 1
                              : src_attr;
        mutable_mesh.SetFloatVertexAttribute(
            vertex_offset + v, dst_attr,
            mesh.FloatVertexAttribute(v, src_attr));
      }
    }
    for (uint32_t t = 0; t < mesh.TriangleCount(); ++t) {
      std::array<uint32_t, 3> tri = mesh.TriangleIndices(t);
      mutable_mesh.AppendTriangleIndices({tri[0] + vertex_offset,
                                          tri[1] + vertex_offset,
                                          tri[2] + vertex_offset});
    }

    vertex_offsets.push_back(vertex_offset);
  }

  // Copy the outline.
  for (absl::Span<const VertexIndexPair> outline : group.outlines) {
    outlines.emplace_back();
    for (VertexIndexPair v : outline) {
      if (v.mesh_index >= group.meshes.size() ||
          v.vertex_index >= group.meshes[v.mesh_index].VertexCount()) {
        return absl::InvalidArgumentError("Outline index out of bounds.");
      }
      outlines.back().push_back(vertex_offsets[v.mesh_index] + v.vertex_index);
    }
  }
  return mutable_mesh.ValidateTriangles();
}

// Populates missing required rendering attributes and outlines in `group`,
// using `partitioned_mesh` and `partitioned_outlines` as backing storage for
// `group`'s non-owning spans.
absl::Status MakeGroupRenderable(
    PartitionedMesh::MeshGroup& group, PartitionedMesh& partitioned_mesh,
    std::vector<absl::Span<const VertexIndexPair>>& partitioned_outlines) {
  MutableMesh mutable_mesh;
  std::vector<std::vector<uint32_t>> mutable_mesh_outlines;
  ABSL_RETURN_IF_ERROR(
      CombineMeshesToMutableMesh(group, mutable_mesh, mutable_mesh_outlines));

  if (!strokes_internal::HasAntiAliasingAttributes(group.meshes[0].Format())) {
    mutable_mesh_outlines =
        strokes_internal::ComputeOutlinesAndLabels(mutable_mesh);
    strokes_internal::ComputeDerivativesAndMargins(mutable_mesh);
  }

  std::vector<absl::Span<const uint32_t>> mutable_mesh_outline_spans(
      mutable_mesh_outlines.begin(), mutable_mesh_outlines.end());
  ABSL_ASSIGN_OR_RETURN(
      partitioned_mesh,
      PartitionedMesh::FromMutableMesh(
          mutable_mesh, mutable_mesh_outline_spans, /*omit_attributes=*/{},
          StrokeVertex::MakeCustomPackingArray(mutable_mesh.Format())
              .Values()));

  partitioned_outlines.clear();
  partitioned_outlines.reserve(partitioned_mesh.OutlineCount(0));
  for (uint32_t o = 0; o < partitioned_mesh.OutlineCount(0); ++o) {
    partitioned_outlines.push_back(partitioned_mesh.Outline(0, o));
  }
  group = {.meshes = partitioned_mesh.Meshes(),
           .outlines = partitioned_outlines};
  return absl::OkStatus();
}

absl::StatusOr<PartitionedMesh> CreateRenderablePartitionedMesh(
    std::vector<PartitionedMesh::MeshGroup> groups) {
  std::vector<PartitionedMesh> partitioned_meshes(groups.size());
  std::vector<std::vector<absl::Span<const VertexIndexPair>>>
      partitioned_outlines(groups.size());
  for (size_t i = 0; i < groups.size(); ++i) {
    if (groups[i].meshes.empty()) continue;
    if (HasRequiredRenderingAttributes(groups[i].meshes[0].Format())) continue;

    ABSL_RETURN_IF_ERROR(MakeGroupRenderable(groups[i], partitioned_meshes[i],
                                             partitioned_outlines[i]));
  }
  return PartitionedMesh::FromMeshGroups(groups);
}

void EncodeOutline(absl::Span<const VertexIndexPair> outline,
                   ink::proto::CodedNumericRun* outline_proto) {
  // `PartitionedMesh` guarantees each render group has at most 2^15 meshes, so
  // `mesh_index < 2^15` and every packed value lies in `[0, INT32_MAX]`. That
  // ensures every delta `value - previous` (starting from 0) fits in `int32_t`
  // without signed overflow.
  constexpr uint16_t kMaxMeshesPerGroup = 1u << 15;
  outline_proto->clear_offset();
  outline_proto->clear_scale();
  outline_proto->clear_deltas();
  outline_proto->mutable_deltas()->Reserve(outline.size());
  int32_t previous = 0;
  for (VertexIndexPair pair : outline) {
    ABSL_CHECK_LT(pair.mesh_index, kMaxMeshesPerGroup);
    int32_t value =
        static_cast<int32_t>((static_cast<uint32_t>(pair.mesh_index) << 16) |
                             static_cast<uint32_t>(pair.vertex_index));
    outline_proto->add_deltas(value - previous);
    previous = value;
  }
}

absl::StatusOr<std::vector<VertexIndexPair>> DecodeOutline(
    const ink::proto::CodedNumericRun& outline_proto) {
  ABSL_ASSIGN_OR_RETURN(auto range, DecodeIntNumericRun(outline_proto));

  std::vector<VertexIndexPair> outline;
  outline.reserve(outline_proto.deltas_size());
  for (int32_t value : range) {
    if (value < 0) {
      return absl::InvalidArgumentError(
          "invalid outline: negative packed vertex index");
    }
    uint32_t packed = static_cast<uint32_t>(value);
    outline.push_back(VertexIndexPair{
        .mesh_index = static_cast<uint16_t>(packed >> 16),
        .vertex_index = static_cast<uint16_t>(packed & 0xffff),
    });
  }
  return outline;
}

// Decodes a CodedModeledShape proto using the deprecated schema (that is,
// specifying the `format` field for a single-group `PartitionedMesh`, rather
// than using the `group_*` fields).
absl::StatusOr<PartitionedMesh> DecodePartitionedMeshGroupless(
    const ink::proto::CodedModeledShape& shape_proto,
    bool fill_missing_attributes) {
  DecodedMeshFormat format;

  std::vector<Mesh> meshes;
  meshes.reserve(shape_proto.meshes_size());
  for (const ink::proto::CodedMesh& coded_mesh : shape_proto.meshes()) {
    ABSL_ASSIGN_OR_RETURN(Mesh mesh, DecodeMeshUsingFormat(format, coded_mesh));
    meshes.push_back(std::move(mesh));
  }

  std::vector<std::vector<VertexIndexPair>> outline_vectors;
  outline_vectors.reserve(shape_proto.outlines_size());
  for (const ink::proto::CodedNumericRun& outline_proto :
       shape_proto.outlines()) {
    ABSL_ASSIGN_OR_RETURN(std::vector<VertexIndexPair> outline,
                          DecodeOutline(outline_proto));
    outline_vectors.push_back(std::move(outline));
  }

  std::vector<absl::Span<const VertexIndexPair>> outline_spans;
  outline_spans.reserve(outline_vectors.size());
  for (const auto& outline : outline_vectors) {
    outline_spans.push_back(outline);
  }

  if (fill_missing_attributes &&
      !HasRequiredRenderingAttributes(format.format)) {
    return CreateRenderablePartitionedMesh(
        {{.meshes = meshes, .outlines = outline_spans}});
  }
  return PartitionedMesh::FromMeshes(absl::MakeSpan(meshes), outline_spans);
}

}  // namespace

void EncodePartitionedMesh(const PartitionedMesh& shape,
                           ink::proto::CodedModeledShape& shape_proto) {
  uint32_t num_groups = shape.RenderGroupCount();

  uint32_t total_meshes = 0;
  uint32_t total_outlines = 0;
  for (uint32_t group_index = 0; group_index < num_groups; ++group_index) {
    total_meshes += shape.RenderGroupMeshes(group_index).size();
    total_outlines += shape.OutlineCount(group_index);
  }

  shape_proto.Clear();
  shape_proto.mutable_meshes()->Reserve(total_meshes);
  shape_proto.mutable_outlines()->Reserve(total_outlines);
  shape_proto.mutable_group_formats()->Reserve(num_groups);
  shape_proto.mutable_group_first_mesh_indices()->Reserve(num_groups);
  shape_proto.mutable_group_first_outline_indices()->Reserve(num_groups);
  for (uint32_t group_index = 0; group_index < num_groups; ++group_index) {
    shape_proto.add_group_first_mesh_indices(shape_proto.meshes_size());
    shape_proto.add_group_first_outline_indices(shape_proto.outlines_size());
    EncodeMeshFormat(shape.RenderGroupFormat(group_index),
                     *shape_proto.add_group_formats());
    for (const Mesh& mesh : shape.RenderGroupMeshes(group_index)) {
      EncodeMeshOmittingFormat(mesh, *shape_proto.add_meshes());
    }
    const uint32_t num_outlines = shape.OutlineCount(group_index);
    for (uint32_t outline_index = 0; outline_index < num_outlines;
         ++outline_index) {
      EncodeOutline(shape.Outline(group_index, outline_index),
                    shape_proto.add_outlines());
    }
  }
}

absl::StatusOr<PartitionedMesh> DecodePartitionedMesh(
    const ink::proto::CodedModeledShape& shape_proto,
    bool fill_missing_attributes) {
  const int num_groups = shape_proto.group_formats_size();
  const int num_meshes = shape_proto.meshes_size();
  const int num_outlines = shape_proto.outlines_size();

  if (shape_proto.group_first_mesh_indices_size() != num_groups ||
      shape_proto.group_first_outline_indices_size() != num_groups) {
    return absl::InvalidArgumentError(
        "`CodedModeledShape.group_*` fields must all be the same size");
  }

  if (num_groups == 0) {
    if (num_meshes > 0) {
      // There are meshes, but no render groups, so use the deprecated `format`
      // field and put all meshes into a single render group with that format.
      return DecodePartitionedMeshGroupless(shape_proto,
                                            fill_missing_attributes);
    }
  } else {
    if (shape_proto.group_first_mesh_indices(0) != 0) {
      return absl::InvalidArgumentError(
          "`CodedModeledShape.group_first_mesh_indices` must start with zero");
    }
    if (shape_proto.group_first_outline_indices(0) != 0) {
      return absl::InvalidArgumentError(
          "`CodedModeledShape.group_first_outline_indices` must start with "
          "zero");
    }
    for (int i = 1; i < num_groups; ++i) {
      if (shape_proto.group_first_mesh_indices(i) >
          static_cast<uint32_t>(num_meshes)) {
        return absl::InvalidArgumentError(
            absl::StrCat("`CodedModeledShape.group_first_mesh_indices(", i,
                         ")` is ", shape_proto.group_first_mesh_indices(i),
                         ", but `meshes_size` is only ", num_meshes));
      }
      if (shape_proto.group_first_outline_indices(i) >
          static_cast<uint32_t>(num_outlines)) {
        return absl::InvalidArgumentError(
            absl::StrCat("`CodedModeledShape.group_first_outline_indices(", i,
                         ")` is ", shape_proto.group_first_outline_indices(i),
                         ", but `outlines_size` is only ", num_outlines));
      }
      if (shape_proto.group_first_mesh_indices(i) <
          shape_proto.group_first_mesh_indices(i - 1)) {
        return absl::InvalidArgumentError(
            "`CodedModeledShape.group_first_mesh_indices` must be "
            "monotonically nondecreasing");
      }
      if (shape_proto.group_first_outline_indices(i) <
          shape_proto.group_first_outline_indices(i - 1)) {
        return absl::InvalidArgumentError(
            "`CodedModeledShape.group_first_outline_indices` must be "
            "monotonically nondecreasing");
      }
    }
  }

  std::vector<PartitionedMesh::MeshGroup> groups;
  groups.reserve(num_groups);
  std::vector<Mesh> meshes;
  meshes.reserve(num_meshes);
  std::vector<std::vector<VertexIndexPair>> outlines;
  outlines.reserve(num_outlines);
  std::vector<absl::Span<const VertexIndexPair>> outline_spans;
  outline_spans.reserve(num_outlines);

  for (int group_index = 0; group_index < num_groups; ++group_index) {
    ABSL_ASSIGN_OR_RETURN(
        DecodedMeshFormat format,
        DecodeMeshFormat(shape_proto.group_formats(group_index),
                         MeshFormat::IndexFormat::k16BitUnpacked16BitPacked));

    const int next_group_index = group_index + 1;
    const bool is_last_group = next_group_index == num_groups;

    const uint32_t mesh_index_start = meshes.size();
    const uint32_t mesh_index_end =
        is_last_group ? num_meshes
                      : shape_proto.group_first_mesh_indices(next_group_index);
    for (uint32_t mesh_index = mesh_index_start; mesh_index < mesh_index_end;
         ++mesh_index) {
      ABSL_ASSIGN_OR_RETURN(
          Mesh mesh,
          DecodeMeshUsingFormat(format, shape_proto.meshes(mesh_index)));
      meshes.push_back(std::move(mesh));
    }

    const uint32_t outline_index_start = outlines.size();
    const uint32_t outline_index_end =
        is_last_group
            ? num_outlines
            : shape_proto.group_first_outline_indices(next_group_index);
    for (uint32_t outline_index = outline_index_start;
         outline_index < outline_index_end; ++outline_index) {
      ABSL_ASSIGN_OR_RETURN(std::vector<VertexIndexPair> outline,
                            DecodeOutline(shape_proto.outlines(outline_index)));
      outlines.push_back(std::move(outline));
      outline_spans.push_back(absl::MakeConstSpan(outlines.back()));
    }

    groups.push_back(PartitionedMesh::MeshGroup{
        .meshes = absl::MakeConstSpan(meshes).subspan(mesh_index_start),
        .outlines =
            absl::MakeConstSpan(outline_spans).subspan(outline_index_start),
    });
  }

  if (fill_missing_attributes && !HasRequiredRenderingAttributes(groups)) {
    return CreateRenderablePartitionedMesh(std::move(groups));
  }
  return PartitionedMesh::FromMeshGroups(absl::MakeConstSpan(groups));
}

}  // namespace ink

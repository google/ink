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

#include "ink/strokes/internal/stroke_vertex.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <optional>
#include <type_traits>
#include <utility>

#include "absl/algorithm/container.h"
#include "absl/base/attributes.h"
#include "absl/log/absl_check.h"
#include "absl/types/span.h"
#include "ink/geometry/internal/lerp.h"
#include "ink/geometry/mesh_format.h"
#include "ink/geometry/mesh_packing_types.h"
#include "ink/geometry/mutable_mesh.h"
#include "ink/geometry/point.h"
#include "ink/geometry/vec.h"

namespace ink::strokes_internal {
namespace {

using ::ink::geometry_internal::Lerp;
using ::ink::geometry_internal::LinearMap;

// LINT.IfChange(margin_encoding)
// The code below specifies how a vertex category and margin are encoded
// together inside a `float`. The implementation below currently does encoding
// and decoding linearly.

// The range of encoded values for the `margin_parameter`.
//
// Labels will take on integral values from -127 to 127, with the sign bit
// corresponding to the `StrokeVertex::Category`. We must distinguish between
// interior vertices and exterior vertices that have a zero margin. This is why
// the range of encoded outset ratios begins at 1.
constexpr std::pair<float, float> kRangeOfEncodedMarginValues = {1, 127};

}  // namespace

StrokeVertex::Label StrokeVertex::Label::WithMargin(
    float margin_fraction) const {
  if (DerivativeOutsetSign() == 0) return kInteriorLabel;
  return {
      .encoded_value = DerivativeOutsetSign() *
                       std::floor(LinearMap(
                           std::clamp(margin_fraction, 0.f, kMaximumMargin),
                           {0.f, kMaximumMargin}, kRangeOfEncodedMarginValues)),
  };
}

float StrokeVertex::Label::DecodeMargin() const {
  if (DerivativeOutsetSign() == 0) return 0;
  return std::max(
      0.f, LinearMap(std::abs(encoded_value), kRangeOfEncodedMarginValues,
                     {0.f, kMaximumMargin}));
}
// LINT.ThenChange(
//     ../../rendering/skia/common_internal/sksl_vertex_shader_helper_functions.h:margin_encoding)

namespace {

std::optional<MeshAttributeCodingParams> GetCustomPackingParams(
    MeshFormat::Attribute attribute) {
  // We will supply custom packing parameters for an attribute if-and-only-if it
  // is one of the color-shift or vertex label attributes. These can use the
  // same parameters for every stroke, which allows shaders to use hard-coded
  // unpacking values instead of accepting more uniforms.

  // Color-shift components are each stored unpacked in the range [-1, 1]. In
  // order to accurately store 0, we only use 2^N - 2 values instead of the full
  // 2^N - 1 representable by the N packed bits.
  // LINT.IfChange(opacity_packing)
  constexpr MeshAttributeCodingParams::ComponentCodingParams
      kOpacityCodingParams8bit = {.offset = -1, .scale = 2.f / 254};
  // LINT.ThenChange(
  //     ../../rendering/skia/common_internal/sksl_vertex_shader_helper_functions.h:position_and_opacity_unpacking)
  // LINT.IfChange(hcl_packing)
  constexpr MeshAttributeCodingParams::ComponentCodingParams
      kHclCodingParams10bit = {.offset = -1, .scale = 2.f / 1022};
  // LINT.ThenChange(
  //     ../../rendering/skia/common_internal/sksl_vertex_shader_helper_functions.h:hcl_shift_unpacking)

  // LINT.IfChange(label_packing)
  // Vertex labels are already represented with 1 byte's worth of integral
  // values, but in the range [-127, 127]. They only need to be shifted to fit
  // in [0, 255].
  constexpr MeshAttributeCodingParams::ComponentCodingParams
      kLabelCodingParams = {.offset = -128, .scale = 1};
  // LINT.ThenChange(
  //     ../../rendering/skia/common_internal/sksl_vertex_shader_helper_functions.h:label_unpacking)

  // LINT.IfChange(uv_packing)
  constexpr MeshAttributeCodingParams::ComponentCodingParams
      kSurfaceUCodingParams12bit = {.scale = 1.f / 4095};
  constexpr MeshAttributeCodingParams::ComponentCodingParams
      kSurfaceVCodingParams12bit = {.scale = 1.f / 4095};
  constexpr MeshAttributeCodingParams::ComponentCodingParams
      kSurfaceVCodingParams20bit = {.scale = 1.f / 1048575};
  // LINT.ThenChange(
  //     ../../rendering/skia/common_internal/sksl_vertex_shader_helper_functions.h:surface_uv_unpacking)

  // Brush paint animation offsets are stored unpacked in the range [0, 1). It's
  // tempting to use 1/256 as the scale here, since a value of 1 does not need
  // to be representable, but due to rounding this would make values just less
  // than 1 also unrepresentable (see b/432526862), so we use 1/255 instead.
  // LINT.IfChange(anim_packing)
  constexpr MeshAttributeCodingParams::ComponentCodingParams
      kAnimationCodingParams8bit = {.scale = 1.f / 255.f};
  // LINT.ThenChange(
  //     ../../rendering/skia/common_internal/sksl_vertex_shader_helper_functions.h:anim_unpacking)

  switch (attribute.id) {
    case MeshFormat::AttributeId::kOpacityShift:
      if (attribute.type ==
          MeshFormat::AttributeType::kFloat1PackedInOneUnsignedByte) {
        return MeshAttributeCodingParams{
            .components = {kOpacityCodingParams8bit}};
      }
      break;
    case MeshFormat::AttributeId::kColorShiftHcl:
      if (attribute.type ==
          MeshFormat::AttributeType::kFloat3PackedInFourUnsignedBytes_XYZ10) {
        return MeshAttributeCodingParams{.components = {kHclCodingParams10bit,
                                                        kHclCodingParams10bit,
                                                        kHclCodingParams10bit}};
      }
      break;
    case MeshFormat::AttributeId::kSideLabel:
    case MeshFormat::AttributeId::kForwardLabel:
      if (attribute.type ==
          MeshFormat::AttributeType::kFloat1PackedInOneUnsignedByte) {
        return MeshAttributeCodingParams{.components = {kLabelCodingParams}};
      }
      break;
    case MeshFormat::AttributeId::kSurfaceUv:
      if (attribute.type ==
          MeshFormat::AttributeType::kFloat2PackedInFourUnsignedBytes_X12_Y20) {
        return MeshAttributeCodingParams{
            .components = {kSurfaceUCodingParams12bit,
                           kSurfaceVCodingParams20bit}};
      } else if (attribute.type == MeshFormat::AttributeType::
                                       kFloat2PackedInThreeUnsignedBytes_XY12) {
        return MeshAttributeCodingParams{
            .components = {kSurfaceUCodingParams12bit,
                           kSurfaceVCodingParams12bit}};
      }
      break;
    case MeshFormat::AttributeId::kPaintAnimationOffset:
      if (attribute.type ==
          MeshFormat::AttributeType::kFloat1PackedInOneUnsignedByte) {
        return MeshAttributeCodingParams{
            .components = {kAnimationCodingParams8bit}};
      }
      break;
    default:
      break;
  }
  return std::nullopt;
}

}  // namespace

StrokeVertex::CustomPackingArray StrokeVertex::MakeCustomPackingArray(
    const MeshFormat& mesh_format,
    absl::Span<const MeshFormat::AttributeId> skipped_attribute_ids) {
  absl::Span<const MeshFormat::Attribute> attributes = mesh_format.Attributes();
  CustomPackingArray packing_array(kMaxAttributeCount);
  ABSL_CHECK_LE(attributes.size(), packing_array.MaxSize());

  size_t custom_packing_index = 0;
  for (MeshFormat::Attribute attribute : attributes) {
    if (absl::c_find_if(skipped_attribute_ids,
                        [attribute](MeshFormat::AttributeId id) {
                          return id == attribute.id;
                        }) != skipped_attribute_ids.end()) {
      continue;
    }
    packing_array[custom_packing_index] = GetCustomPackingParams(attribute);
    ++custom_packing_index;
  }
  packing_array.Resize(custom_packing_index);
  return packing_array;
}

namespace {

MeshFormat MakeValidatedFullFormat() {
  auto format = MeshFormat::Create(
      {
          {
              MeshFormat::AttributeType::kFloat2PackedInThreeUnsignedBytes_XY12,
              MeshFormat::AttributeId::kPosition,
          },
          {
              MeshFormat::AttributeType::kFloat1PackedInOneUnsignedByte,
              MeshFormat::AttributeId::kOpacityShift,
          },
          {
              MeshFormat::AttributeType::kFloat3PackedInFourUnsignedBytes_XYZ10,
              MeshFormat::AttributeId::kColorShiftHcl,
          },
          {
              MeshFormat::AttributeType::kFloat2PackedInThreeUnsignedBytes_XY12,
              MeshFormat::AttributeId::kSideDerivative,
          },
          {
              MeshFormat::AttributeType::kFloat1PackedInOneUnsignedByte,
              MeshFormat::AttributeId::kSideLabel,
          },
          {
              MeshFormat::AttributeType::kFloat2PackedInThreeUnsignedBytes_XY12,
              MeshFormat::AttributeId::kForwardDerivative,
          },
          {
              MeshFormat::AttributeType::kFloat1PackedInOneUnsignedByte,
              MeshFormat::AttributeId::kForwardLabel,
          },
          // TODO: b/330511293 - Once we support winding textures on extruded
          // (non-particle) `BrushCoat`s, we'll need to use a different format
          // for those meshes, using `kFloat2PackedInFourUnsignedBytes_X12_Y20`
          // for `kSurfaceUv`, and omitting the `kPaintAnimationOffset`
          // attribute.
          {
              MeshFormat::AttributeType::kFloat2PackedInThreeUnsignedBytes_XY12,
              MeshFormat::AttributeId::kSurfaceUv,
          },
          {
              MeshFormat::AttributeType::kFloat1PackedInOneUnsignedByte,
              MeshFormat::AttributeId::kPaintAnimationOffset,
          },
      },
      MeshFormat::IndexFormat::k32BitUnpacked16BitPacked);
  ABSL_CHECK_OK(format);
  return *format;
}

}  // namespace

MeshFormat StrokeVertex::FullMeshFormat() {
  // `MeshFormat` is relatively small, so we return by value to prevent any
  // future issues in case, for example, the type stops being trivially
  // destructible.
  static const MeshFormat kFullFormat = MakeValidatedFullFormat();
  return kFullFormat;
}

StrokeVertex::FormatAttributeIndices StrokeVertex::FindAttributeIndices(
    const MeshFormat& format) {
  FormatAttributeIndices indices;
  absl::Span<const MeshFormat::Attribute> attributes = format.Attributes();
  for (size_t index = 0; index < attributes.size(); ++index) {
    switch (attributes[index].id) {
      case MeshFormat::AttributeId::kPosition:
        indices.position = index;
        break;
      case MeshFormat::AttributeId::kOpacityShift:
        indices.opacity_shift = index;
        break;
      case MeshFormat::AttributeId::kColorShiftHcl:
        indices.hcl_shift = index;
        break;
      case MeshFormat::AttributeId::kSideDerivative:
        indices.side_derivative = index;
        break;
      case MeshFormat::AttributeId::kSideLabel:
        indices.side_label = index;
        break;
      case MeshFormat::AttributeId::kForwardDerivative:
        indices.forward_derivative = index;
        break;
      case MeshFormat::AttributeId::kForwardLabel:
        indices.forward_label = index;
        break;
      case MeshFormat::AttributeId::kSurfaceUv:
        indices.surface_uv = index;
        break;
      case MeshFormat::AttributeId::kPaintAnimationOffset:
        indices.paint_animation_offset = index;
        break;
      default:
        break;
    }
  }
  return indices;
}

namespace {

// The mesh accessors below `std::memcpy` whole `StrokeVertex` structs and
// individual fields directly to/from `MutableMesh` vertex byte buffers using
// `offsetof`. That requires `StrokeVertex` to be trivially copyable, both
// structs to be standard-layout (for `offsetof`), and `StrokeVertex` to have no
// padding beyond the 15 tightly packed floats of `FullMeshFormat()` (2 for
// position, 1 for opacity_shift, 3 for hcl_shift, 2 for side_derivative, 1 for
// side_label, 2 for forward_derivative, 1 for forward_label, 2 for surface_uv,
// and 1 for paint_animation_offset).
static_assert(std::is_trivially_copyable_v<StrokeVertex>);
static_assert(std::is_standard_layout_v<StrokeVertex>);
static_assert(std::is_standard_layout_v<StrokeVertex::NonPositionAttributes>);
static_assert(sizeof(StrokeVertex) == 15 * sizeof(float));

constexpr size_t kNonPositionOffset =
    offsetof(StrokeVertex, non_position_attributes);
constexpr size_t kSideDerivativeOffset =
    kNonPositionOffset +
    offsetof(StrokeVertex::NonPositionAttributes, side_derivative);
constexpr size_t kSideLabelOffset =
    kNonPositionOffset +
    offsetof(StrokeVertex::NonPositionAttributes, side_label);
constexpr size_t kForwardDerivativeOffset =
    kNonPositionOffset +
    offsetof(StrokeVertex::NonPositionAttributes, forward_derivative);
constexpr size_t kForwardLabelOffset =
    kNonPositionOffset +
    offsetof(StrokeVertex::NonPositionAttributes, forward_label);
constexpr size_t kSurfaceUvOffset =
    kNonPositionOffset +
    offsetof(StrokeVertex::NonPositionAttributes, surface_uv);
constexpr size_t kPaintAnimationOffsetOffset =
    kNonPositionOffset +
    offsetof(StrokeVertex::NonPositionAttributes, paint_animation_offset);

template <typename T, size_t kFieldOffset>
ABSL_ATTRIBUTE_ALWAYS_INLINE size_t CheckedVertexFieldOffset(
    const MutableMesh& mesh, uint32_t index, size_t raw_data_size) {
  static_assert(std::is_trivially_copyable_v<T>);
  static_assert(std::is_standard_layout_v<T>);
  constexpr size_t kStride = sizeof(StrokeVertex);
  static_assert(sizeof(T) <= kStride);
  static_assert(kFieldOffset <= kStride - sizeof(T));
  ABSL_DCHECK(MeshFormat::IsUnpackedEquivalent(mesh.Format(),
                                               StrokeVertex::FullMeshFormat()));
  // Hot per-vertex mesh accessor path: fold compile-time field bounds into
  // static_asserts and inline a single overflow-safe stride/index check instead
  // of calling out-of-line across multiple ABSL_CHECK sites, while preserving
  // release-mode bounds enforcement on both 32-bit and 64-bit targets.
  constexpr size_t kMaxVertices = std::numeric_limits<size_t>::max() / kStride;
  const size_t wide_index = index;
  const size_t vertex_offset = wide_index * kStride;
  ABSL_CHECK(mesh.VertexStride() == kStride && index < mesh.VertexCount() &&
             wide_index < kMaxVertices &&
             vertex_offset + kStride <= raw_data_size);
  return vertex_offset + kFieldOffset;
}

template <typename T, size_t kFieldOffset>
T GetVertexField(const MutableMesh& mesh, uint32_t index) {
  const absl::Span<const std::byte> raw_data = mesh.RawVertexData();
  const size_t byte_offset =
      CheckedVertexFieldOffset<T, kFieldOffset>(mesh, index, raw_data.size());
  T value;
  std::memcpy(&value, raw_data.data() + byte_offset, sizeof(T));
  return value;
}

template <size_t kFieldOffset, typename T>
void SetVertexField(MutableMesh& mesh, uint32_t index, const T& value) {
  const absl::Span<std::byte> raw_data = mesh.MutableRawVertexData();
  const size_t byte_offset =
      CheckedVertexFieldOffset<T, kFieldOffset>(mesh, index, raw_data.size());
  std::memcpy(raw_data.data() + byte_offset, &value, sizeof(T));
}

// Writes `vertex` into `mesh` at `index`, clamping `opacity_shift` and
// `hcl_shift` to [-1, 1] so they stay within the range expected by the
// hard-coded `MeshAttributeCodingParams` used when packing stroke meshes.
void WriteClampedVertex(MutableMesh& mesh, uint32_t index,
                        const StrokeVertex& vertex) {
  StrokeVertex clamped = vertex;
  clamped.non_position_attributes.opacity_shift =
      std::clamp(clamped.non_position_attributes.opacity_shift, -1.f, 1.f);
  for (float& component : clamped.non_position_attributes.hcl_shift) {
    component = std::clamp(component, -1.f, 1.f);
  }
  SetVertexField</*kFieldOffset=*/0>(mesh, index, clamped);
}

}  // namespace

StrokeVertex StrokeVertex::GetFromMesh(const MutableMesh& mesh,
                                       uint32_t index) {
  return GetVertexField<StrokeVertex, /*kFieldOffset=*/0>(mesh, index);
}

Vec StrokeVertex::GetSideDerivativeFromMesh(const MutableMesh& mesh,
                                            uint32_t index) {
  return GetVertexField<Vec, kSideDerivativeOffset>(mesh, index);
}

Vec StrokeVertex::GetForwardDerivativeFromMesh(const MutableMesh& mesh,
                                               uint32_t index) {
  return GetVertexField<Vec, kForwardDerivativeOffset>(mesh, index);
}

StrokeVertex::Label StrokeVertex::GetSideLabelFromMesh(const MutableMesh& mesh,
                                                       uint32_t index) {
  return GetVertexField<Label, kSideLabelOffset>(mesh, index);
}

StrokeVertex::Label StrokeVertex::GetForwardLabelFromMesh(
    const MutableMesh& mesh, uint32_t index) {
  return GetVertexField<Label, kForwardLabelOffset>(mesh, index);
}

Point StrokeVertex::GetSurfaceUvFromMesh(const MutableMesh& mesh,
                                         uint32_t index) {
  return GetVertexField<Point, kSurfaceUvOffset>(mesh, index);
}

float StrokeVertex::GetPaintAnimationOffsetFromMesh(const MutableMesh& mesh,
                                                    uint32_t index) {
  return GetVertexField<float, kPaintAnimationOffsetOffset>(mesh, index);
}

void StrokeVertex::AppendToMesh(MutableMesh& mesh, const StrokeVertex& vertex) {
  ABSL_DCHECK(
      MeshFormat::IsUnpackedEquivalent(mesh.Format(), FullMeshFormat()));
  ABSL_CHECK_EQ(mesh.VertexStride(), sizeof(StrokeVertex));
  const uint32_t new_index = mesh.VertexCount();
  mesh.Resize(new_index + 1, mesh.TriangleCount());
  WriteClampedVertex(mesh, new_index, vertex);
}

void StrokeVertex::SetInMesh(MutableMesh& mesh, uint32_t index,
                             const StrokeVertex& vertex) {
  WriteClampedVertex(mesh, index, vertex);
}

void StrokeVertex::SetSideDerivativeInMesh(MutableMesh& mesh, uint32_t index,
                                           Vec derivative) {
  SetVertexField<kSideDerivativeOffset>(mesh, index, derivative);
}

void StrokeVertex::SetForwardDerivativeInMesh(MutableMesh& mesh, uint32_t index,
                                              Vec derivative) {
  SetVertexField<kForwardDerivativeOffset>(mesh, index, derivative);
}

void StrokeVertex::SetSideLabelInMesh(MutableMesh& mesh, uint32_t index,
                                      Label label) {
  SetVertexField<kSideLabelOffset>(mesh, index, label);
}

void StrokeVertex::SetForwardLabelInMesh(MutableMesh& mesh, uint32_t index,
                                         Label label) {
  SetVertexField<kForwardLabelOffset>(mesh, index, label);
}

namespace {

float BarycentricLerp(float a, float b, float c, const std::array<float, 3> t) {
  return a * t[0] + b * t[1] + c * t[2];
}

Point BarycentricLerp(Point a, Point b, Point c, const std::array<float, 3> t) {
  return Point{BarycentricLerp(a.x, b.x, c.x, t),
               BarycentricLerp(a.y, b.y, c.y, t)};
}

StrokeVertex::Label LerpLabel(StrokeVertex::Label a, StrokeVertex::Label b,
                              float t) {
  // Discard any margin limits when interpolating as the margin will need to be
  // recalculated for any repositioned vertex anyway.
  a = a.WithMargin(StrokeVertex::kMaximumMargin);
  b = b.WithMargin(StrokeVertex::kMaximumMargin);

  if (a == b || t <= 0) return a;
  if (t >= 1) return b;
  return StrokeVertex::kInteriorLabel;
}

StrokeVertex::Label BarycentricLerpLabel(
    StrokeVertex::Label a, StrokeVertex::Label b, StrokeVertex::Label c,
    const std::array<float, 3> barycentric_coords) {
  if (barycentric_coords[0] == 0) return LerpLabel(b, c, barycentric_coords[2]);
  if (barycentric_coords[1] == 0) return LerpLabel(a, c, barycentric_coords[2]);
  if (barycentric_coords[2] == 0) return LerpLabel(a, b, barycentric_coords[1]);
  return StrokeVertex::kInteriorLabel;
}

}  // namespace

StrokeVertex::NonPositionAttributes Lerp(
    const StrokeVertex::NonPositionAttributes& a,
    const StrokeVertex::NonPositionAttributes& b, float t) {
  // In practice, we should only ever be lerping between vertices that already
  // have the same paint animation offset, because the paint animation offset
  // should not vary within a single particle or extrusion.
  ABSL_DCHECK_EQ(a.paint_animation_offset, b.paint_animation_offset);

  return {
      .opacity_shift = Lerp(a.opacity_shift, b.opacity_shift, t),
      .hcl_shift = {Lerp(a.hcl_shift[0], b.hcl_shift[0], t),
                    Lerp(a.hcl_shift[1], b.hcl_shift[1], t),
                    Lerp(a.hcl_shift[2], b.hcl_shift[2], t)},
      .side_label = LerpLabel(a.side_label, b.side_label, t),
      .forward_label = LerpLabel(a.forward_label, b.forward_label, t),
      .surface_uv = Lerp(a.surface_uv, b.surface_uv, t),
      .paint_animation_offset = a.paint_animation_offset,
  };
}

StrokeVertex::NonPositionAttributes BarycentricLerp(
    const StrokeVertex::NonPositionAttributes& a,
    const StrokeVertex::NonPositionAttributes& b,
    const StrokeVertex::NonPositionAttributes& c,
    const std::array<float, 3>& t) {
  // In practice, we should only ever be lerping between vertices that already
  // have the same paint animation offset, because the paint animation offset
  // should not vary within a single particle or extrusion.
  ABSL_DCHECK_EQ(a.paint_animation_offset, b.paint_animation_offset);
  ABSL_DCHECK_EQ(a.paint_animation_offset, c.paint_animation_offset);

  return {
      .opacity_shift =
          BarycentricLerp(a.opacity_shift, b.opacity_shift, c.opacity_shift, t),
      .hcl_shift = {
          BarycentricLerp(a.hcl_shift[0], b.hcl_shift[0], c.hcl_shift[0], t),
          BarycentricLerp(a.hcl_shift[1], b.hcl_shift[1], c.hcl_shift[1], t),
          BarycentricLerp(a.hcl_shift[2], b.hcl_shift[2], c.hcl_shift[2], t)},
      .side_label =
          BarycentricLerpLabel(a.side_label, b.side_label, c.side_label, t),
      .forward_label = BarycentricLerpLabel(a.forward_label, b.forward_label,
                                            c.forward_label, t),
      .surface_uv =
          BarycentricLerp(a.surface_uv, b.surface_uv, c.surface_uv, t),
      .paint_animation_offset = a.paint_animation_offset,
  };
}

}  // namespace ink::strokes_internal

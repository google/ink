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

#include "ink/rendering/skia/common_internal/mesh_specification_data.h"

#include <array>
#include <optional>

#include "absl/container/inlined_vector.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/types/span.h"
#include "ink/brush/brush_paint.h"
#include "ink/geometry/mesh_format.h"
#include "ink/rendering/common/stroke_attribute_helpers.h"
#include "ink/rendering/skia/common_internal/sksl_common_shader_helper_functions.h"
#include "ink/rendering/skia/common_internal/sksl_fragment_shader_helper_functions.h"
#include "ink/rendering/skia/common_internal/sksl_vertex_shader_helper_functions.h"
#include "ink/strokes/internal/stroke_vertex.h"
#include "ink/types/small_array.h"

namespace ink::skia_common_internal {
namespace {

using ::ink::rendering::GetValidatedStrokeAttributeTypesAndOffsets;
using ::ink::rendering::StrokeAttributeTypesAndOffsets;
using ::ink::strokes_internal::StrokeVertex;

using Attribute = MeshSpecificationData::Attribute;
using Uniform = MeshSpecificationData::Uniform;
using UniformId = MeshSpecificationData::UniformId;
using UniformType = MeshSpecificationData::UniformType;
using VaryingType = MeshSpecificationData::VaryingType;

// Uniform names for each `MeshSpecificationData::UniformId`.
constexpr AsciiLiteral kObjectToCanvasLinearComponentName =
    "uObjectToCanvasLinearComponent";
constexpr AsciiLiteral kUniformBrushColorOklabName = "uBrushColorOklab";
constexpr AsciiLiteral kUniformPositionUnpackingTransformName =
    "uPositionUnpackingTransform";
constexpr AsciiLiteral kUniformSideDerivativeUnpackingTransformName =
    "uSideUnpackingTransform";
constexpr AsciiLiteral kUniformForwardDerivativeUnpackingTransformName =
    "uForwardUnpackingTransform";
constexpr AsciiLiteral kTextureMappingName = "uTextureMapping";
constexpr AsciiLiteral kTextureAnimationProgressName =
    "uTextureAnimationProgress";
constexpr AsciiLiteral kNumTextureAnimationFramesName =
    "uNumTextureAnimationFrames";
constexpr AsciiLiteral kNumTextureAnimationRowsName =
    "uNumTextureAnimationRows";
constexpr AsciiLiteral kNumTextureAnimationColumnsName =
    "uNumTextureAnimationColumns";
constexpr AsciiLiteral kAnimationRepeatModeName = "uAnimationRepeatMode";
constexpr AsciiLiteral kNumTextureLayersName = "uNumTextureLayers";
constexpr AsciiLiteral kTextureMappingsName = "uTextureMappings";
constexpr AsciiLiteral kTextureBlendModesName = "uTextureBlendModes";

// LINT.IfChange(max_texture_layers)
constexpr std::array<AsciiLiteral, MeshSpecificationData::kMaxChildShaders>
    kChildShaderNames = {"uTexture0", "uTexture1", "uTexture2", "uTexture3"};
// LINT.ThenChange(mesh_specification_data.h:max_texture_layers)

// Inserted between the `*BeforeMapping` and `*AfterMapping` vertex shader
// chunks below for homogeneous shaders; omitted for child-shader specs, which
// use per-layer `uTextureMappings` in the fragment shader instead.
constexpr AsciiLiteral kVertexMainTextureMappingUniform =
    "      uniform int uTextureMapping;\n";

void AppendTextureUniforms(
    bool use_child_shaders,
    absl::InlinedVector<Uniform, MeshSpecificationData::kMaxUniforms>&
        uniforms) {
  if (!use_child_shaders) {
    uniforms.push_back(
        {.type = UniformType::kInt, .id = UniformId::kTextureMapping});
  }
  uniforms.push_back({.type = UniformType::kFloat,
                      .id = UniformId::kTextureAnimationProgress});
  uniforms.push_back(
      {.type = UniformType::kInt, .id = UniformId::kNumTextureAnimationFrames});
  uniforms.push_back(
      {.type = UniformType::kInt, .id = UniformId::kNumTextureAnimationRows});
  uniforms.push_back({.type = UniformType::kInt,
                      .id = UniformId::kNumTextureAnimationColumns});
  uniforms.push_back(
      {.type = UniformType::kInt, .id = UniformId::kAnimationRepeatMode});
  if (use_child_shaders) {
    uniforms.push_back(
        {.type = UniformType::kInt, .id = UniformId::kNumTextureLayers});
    uniforms.push_back(
        {.type = UniformType::kInt4, .id = UniformId::kTextureMappings});
    uniforms.push_back(
        {.type = UniformType::kInt4, .id = UniformId::kTextureBlendModes});
  }
}

// Fragment shader used when `varyings.color` holds unpremultiplied Oklab color
// (used whenever the mesh format includes `hclShift`).
constexpr AsciiLiteral kFragmentMain = R"(
  float2 main(const Varyings varyings, out float4 color) {
    float4 rgba = convertOklabToLinearSrgb(varyings.color);
    rgba.a *= simulatedPixelCoverage(varyings.pixelsPerDimension,
                                     varyings.normalizedToEdgeLRFB,
                                     varyings.outsetPixelsLRFB);
    color = float4(rgba.rgb * rgba.a, rgba.a);
    return varyings.textureCoords;
  })";

// Fragment shader used when the stroke format omits `hclShift`, so the vertex
// shader already converted the draw-call-constant RGB from Oklab to
// unpremultiplied linear sRGB in `varyings.color`.
constexpr AsciiLiteral kFragmentMainLinearColor = R"(
  float2 main(const Varyings varyings, out float4 color) {
    float4 rgba = varyings.color;
    rgba.a *= simulatedPixelCoverage(varyings.pixelsPerDimension,
                                     varyings.normalizedToEdgeLRFB,
                                     varyings.outsetPixelsLRFB);
    color = float4(rgba.rgb * rgba.a, rgba.a);
    return varyings.textureCoords;
  })";

// Child-shader fragment declarations and `blendTextureColors()` helper.
//
// Each active child shader is expected to return premultiplied linear sRGB
// (wrapped by the caller on color-managed targets because Skia evaluates mesh
// child shaders in the destination color space and forbids `toLinearSrgb()` in
// mesh fragment shaders).
static_assert(MeshSpecificationData::kMaxChildShaders == 4);
static_assert(kChildShaderNames[0] == "uTexture0");
static_assert(kChildShaderNames[1] == "uTexture1");
static_assert(kChildShaderNames[2] == "uTexture2");
static_assert(kChildShaderNames[3] == "uTexture3");
static_assert(kNumTextureLayersName == "uNumTextureLayers");
static_assert(kTextureMappingsName == "uTextureMappings");
static_assert(kTextureBlendModesName == "uTextureBlendModes");
static_assert(BrushPaint::TextureLayer{BrushPaint::TilingTexture{}}.index() ==
              0);
static_assert(BrushPaint::TextureLayer{BrushPaint::StampingTexture{}}.index() ==
              1);
// LINT.IfChange(blend_mode)
static_assert(static_cast<int>(BrushPaint::BlendMode::kModulate) == 0);
static_assert(static_cast<int>(BrushPaint::BlendMode::kDstIn) == 1);
static_assert(static_cast<int>(BrushPaint::BlendMode::kDstOut) == 2);
static_assert(static_cast<int>(BrushPaint::BlendMode::kSrcAtop) == 3);
static_assert(static_cast<int>(BrushPaint::BlendMode::kSrcIn) == 4);
static_assert(static_cast<int>(BrushPaint::BlendMode::kSrcOver) == 5);
static_assert(static_cast<int>(BrushPaint::BlendMode::kDstOver) == 6);
static_assert(static_cast<int>(BrushPaint::BlendMode::kSrc) == 7);
static_assert(static_cast<int>(BrushPaint::BlendMode::kDst) == 8);
static_assert(static_cast<int>(BrushPaint::BlendMode::kSrcOut) == 9);
static_assert(static_cast<int>(BrushPaint::BlendMode::kDstAtop) == 10);
static_assert(static_cast<int>(BrushPaint::BlendMode::kXor) == 11);
constexpr AsciiLiteral kFragmentChildShaderHelpers = R"(
  uniform shader uTexture0;
  uniform shader uTexture1;
  uniform shader uTexture2;
  uniform shader uTexture3;
  uniform int uNumTextureLayers;
  uniform int4 uTextureMappings;
  uniform int4 uTextureBlendModes;

  float4 blendTextureColors(float4 src, float4 dst, int mode) {
    if (mode == 0) return src * dst;
    if (mode == 1) return dst * src.a;
    if (mode == 2) return dst * (1.0 - src.a);
    if (mode == 3) return src * dst.a + dst * (1.0 - src.a);
    if (mode == 4) return src * dst.a;
    if (mode == 5) return src + dst * (1.0 - src.a);
    if (mode == 6) return dst + src * (1.0 - dst.a);
    if (mode == 7) return src;
    if (mode == 8) return dst;
    if (mode == 9) return src * (1.0 - dst.a);
    if (mode == 10) return dst * src.a + src * (1.0 - dst.a);
    return src * (1.0 - dst.a) + dst * (1.0 - src.a);
  }
)";
// LINT.ThenChange(../../../brush/brush_paint.h:blend_mode)

constexpr AsciiLiteral kFragmentChildShaderMainWithHclShiftStart = R"(
  float2 main(const Varyings varyings, out float4 color) {
    float4 rgba = convertOklabToLinearSrgb(varyings.color);
)";

constexpr AsciiLiteral kFragmentChildShaderMainLinearColorStart = R"(
  float2 main(const Varyings varyings, out float4 color) {
    float4 rgba = varyings.color;
)";

// Body of child-shader `main()` after `float4 rgba = ...;`.
constexpr AsciiLiteral kFragmentChildShaderMainAfterRgba =
    R"(    rgba.a *= simulatedPixelCoverage(varyings.pixelsPerDimension,
                                     varyings.normalizedToEdgeLRFB,
                                     varyings.outsetPixelsLRFB);
    float4 brushColor = float4(rgba.rgb * rgba.a, rgba.a);
    if (uNumTextureLayers <= 0) {
      color = brushColor;
    } else {
      // Promote `half4` returned by `eval()` to `float4` to preserve precision
      // when blending low-luminance linear-sRGB values.
      float4 texColor = float4(uTexture0.eval(
          uTextureMappings.x == 1 ? varyings.textureCoords
                                  : varyings.position));
      int finalBlendMode = uTextureBlendModes.x;
      if (uNumTextureLayers > 1) {
        float4 layer1 = float4(uTexture1.eval(
            uTextureMappings.y == 1 ? varyings.textureCoords
                                    : varyings.position));
        texColor = blendTextureColors(texColor, layer1, uTextureBlendModes.x);
        finalBlendMode = uTextureBlendModes.y;
      }
      if (uNumTextureLayers > 2) {
        float4 layer2 = float4(uTexture2.eval(
            uTextureMappings.z == 1 ? varyings.textureCoords
                                    : varyings.position));
        texColor = blendTextureColors(texColor, layer2, uTextureBlendModes.y);
        finalBlendMode = uTextureBlendModes.z;
      }
      if (uNumTextureLayers > 3) {
        float4 layer3 = float4(uTexture3.eval(
            uTextureMappings.w == 1 ? varyings.textureCoords
                                    : varyings.position));
        texColor = blendTextureColors(texColor, layer3, uTextureBlendModes.z);
        finalBlendMode = uTextureBlendModes.w;
      }
      color = blendTextureColors(texColor, brushColor, finalBlendMode);
    }
    return varyings.position;
  })";

}  // namespace

AsciiLiteral MeshSpecificationData::GetUniformName(UniformId uniform_id) {
  switch (uniform_id) {
    case UniformId::kObjectToCanvasLinearComponent:
      return kObjectToCanvasLinearComponentName;
    case UniformId::kBrushColorOklab:
      return kUniformBrushColorOklabName;
    case UniformId::kPositionUnpackingTransform:
      return kUniformPositionUnpackingTransformName;
    case UniformId::kSideDerivativeUnpackingTransform:
      return kUniformSideDerivativeUnpackingTransformName;
    case UniformId::kForwardDerivativeUnpackingTransform:
      return kUniformForwardDerivativeUnpackingTransformName;
    case UniformId::kTextureMapping:
      return kTextureMappingName;
    case UniformId::kTextureAnimationProgress:
      return kTextureAnimationProgressName;
    case UniformId::kNumTextureAnimationFrames:
      return kNumTextureAnimationFramesName;
    case UniformId::kNumTextureAnimationRows:
      return kNumTextureAnimationRowsName;
    case UniformId::kNumTextureAnimationColumns:
      return kNumTextureAnimationColumnsName;
    case UniformId::kAnimationRepeatMode:
      return kAnimationRepeatModeName;
    case UniformId::kNumTextureLayers:
      return kNumTextureLayersName;
    case UniformId::kTextureMappings:
      return kTextureMappingsName;
    case UniformId::kTextureBlendModes:
      return kTextureBlendModesName;
  }
  return "";
}

AsciiLiteral MeshSpecificationData::GetChildShaderName(int index) {
  if (index < 0 || index >= kMaxChildShaders) {
    return "";
  }
  return kChildShaderNames[index];
}

absl::StatusOr<MeshSpecificationData>
MeshSpecificationData::CreateForInProgressStroke(
    const MeshFormat& mesh_format) {
  if (mesh_format != StrokeVertex::FullMeshFormat()) {
    return absl::InvalidArgumentError(absl::StrCat(
        "Got a `mesh_format` not from an `InProgressStroke`: ", mesh_format));
  }
  return CreateForInProgressStroke();
}

namespace {

MeshSpecificationData CreateForInProgressStrokeImpl(bool use_child_shaders) {
  static_assert(kUniformBrushColorOklabName == "uBrushColorOklab");
  static_assert(kObjectToCanvasLinearComponentName ==
                "uObjectToCanvasLinearComponent");
  static_assert(kTextureMappingName == "uTextureMapping");
  static_assert(kTextureAnimationProgressName == "uTextureAnimationProgress");
  static_assert(kNumTextureAnimationFramesName == "uNumTextureAnimationFrames");
  static_assert(kNumTextureAnimationRowsName == "uNumTextureAnimationRows");
  static_assert(kNumTextureAnimationColumnsName ==
                "uNumTextureAnimationColumns");
  static_assert(kAnimationRepeatModeName == "uAnimationRepeatMode");
  // Do not use `layout(color)` for `uBrushColorOklab`, as the color is being
  // converted into its color space (Oklab) manually rather than relying on any
  // implicit conversion of `setColorUniform`.
  //
  // `kVertexMainTextureMappingUniform` (`uniform int uTextureMapping;`) is
  // inserted between `kVertexMainBeforeMapping` and `kVertexMainAfterMapping`
  // when `!use_child_shaders`, and omitted when `use_child_shaders` (where
  // per-layer `uTextureMappings` is declared in the fragment shader instead).
  constexpr AsciiLiteral kVertexMainBeforeMapping = R"(
      uniform float4 uObjectToCanvasLinearComponent;
      uniform float4 uBrushColorOklab;
)";
  constexpr AsciiLiteral kVertexMainAfterMapping =
      R"(      uniform float uTextureAnimationProgress;
      uniform int uNumTextureAnimationFrames;
      uniform int uNumTextureAnimationRows;
      uniform int uNumTextureAnimationColumns;
      uniform int uAnimationRepeatMode;

      Varyings main(const Attributes attributes) {
        Varyings varyings;
        varyings.position = attributes.positionAndOpacityShift.xy;

        varyings.position += calculateAntialiasingAndPositionOutset(
            attributes.sideDerivativeAndLabel,
            attributes.forwardDerivativeAndLabel,
            mat2FromFloat4ColumnMajor(uObjectToCanvasLinearComponent),
            varyings.pixelsPerDimension,
            varyings.normalizedToEdgeLRFB,
            varyings.outsetPixelsLRFB);

        varyings.color = applyHCLAndOpacityShift(
            attributes.hclShift, attributes.positionAndOpacityShift.z,
            uBrushColorOklab);

)";
  constexpr AsciiLiteral kVertexMainTextureUvDynamic =
      R"(        if (uTextureMapping == 1) {
          varyings.textureCoords = calculateStampingTextureUv(
              unpackSurfaceUv(attributes.surfaceUvAndPaintAnimationOffset.xy),
              unpackPaintAnimationOffset(attributes.surfaceUvAndPaintAnimationOffset.z),
              uTextureAnimationProgress,
              uNumTextureAnimationFrames,
              uNumTextureAnimationRows,
              uNumTextureAnimationColumns,
              uAnimationRepeatMode);
        } else {
          varyings.textureCoords = varyings.position;
        }
)";
  constexpr AsciiLiteral kVertexMainTextureUvStamping =
      R"(        varyings.textureCoords = calculateStampingTextureUv(
            unpackSurfaceUv(attributes.surfaceUvAndPaintAnimationOffset.xy),
            unpackPaintAnimationOffset(attributes.surfaceUvAndPaintAnimationOffset.z),
            uTextureAnimationProgress,
            uNumTextureAnimationFrames,
            uNumTextureAnimationRows,
            uNumTextureAnimationColumns,
            uAnimationRepeatMode);
)";
  constexpr AsciiLiteral kVertexMainEnd = R"(
        return varyings;
      }
  )";
  static_assert(
      BrushPaint::TextureLayer{BrushPaint::StampingTexture{}}.index() == 1);

  // Translate from `MeshFormat` to `MeshSpecificationData` attributes. Where
  // applicable below, multiple `MeshFormat` attributes are combined into one
  // attribute for rendering.

  const MeshFormat kInProgressStrokeFormat = StrokeVertex::FullMeshFormat();
  constexpr StrokeVertex::FormatAttributeIndices kAttributeIndices =
      StrokeVertex::kFullFormatAttributeIndices;

  auto types_and_offsets =
      ink::rendering::GetInProgressStrokeAttributeTypesAndOffsets(
          kInProgressStrokeFormat, kAttributeIndices);

  constexpr int kRenderingAttributeCount = 5;
  SmallArray<Attribute, MeshSpecificationData::kMaxAttributes>
      rendering_attributes(kRenderingAttributeCount);

  rendering_attributes[0] = {
      .type = types_and_offsets.position_and_opacity_shift.type,
      .offset = types_and_offsets.position_and_opacity_shift.offset,
      .name = "positionAndOpacityShift"};

  rendering_attributes[1] = {.type = types_and_offsets.hcl_shift->type,
                             .offset = types_and_offsets.hcl_shift->offset,
                             .name = "hclShift"};

  rendering_attributes[2] = {
      .type = types_and_offsets.side_derivative_and_label->type,
      .offset = types_and_offsets.side_derivative_and_label->offset,
      .name = "sideDerivativeAndLabel"};

  rendering_attributes[3] = {
      .type = types_and_offsets.forward_derivative_and_label->type,
      .offset = types_and_offsets.forward_derivative_and_label->offset,
      .name = "forwardDerivativeAndLabel"};

  rendering_attributes[4] = {
      .type = types_and_offsets.surface_uv_and_paint_animation_offset->type,
      .offset = types_and_offsets.surface_uv_and_paint_animation_offset->offset,
      .name = "surfaceUvAndPaintAnimationOffset"};

  absl::InlinedVector<Uniform, MeshSpecificationData::kMaxUniforms> uniforms = {
      {.type = UniformType::kFloat4,
       .id = UniformId::kObjectToCanvasLinearComponent},
      {.type = UniformType::kFloat4, .id = UniformId::kBrushColorOklab}};
  AppendTextureUniforms(use_child_shaders, uniforms);

  return MeshSpecificationData{
      .attributes = rendering_attributes,
      .vertex_stride = kInProgressStrokeFormat.UnpackedVertexStride(),
      .varyings = {
          {.type = VaryingType::kFloat4, .name = "color"},
          {.type = VaryingType::kFloat2, .name = "textureCoords"},
          {.type = VaryingType::kFloat2, .name = "pixelsPerDimension"},
          {.type = VaryingType::kFloat4, .name = "normalizedToEdgeLRFB"},
          {.type = VaryingType::kFloat4, .name = "outsetPixelsLRFB"}},
      .uniforms = SmallArray<Uniform, MeshSpecificationData::kMaxUniforms>(
          absl::MakeSpan(uniforms)),
      .child_shader_names =
          use_child_shaders
              ? SmallArray<AsciiLiteral,
                           MeshSpecificationData::kMaxChildShaders>(
                    absl::MakeConstSpan(kChildShaderNames))
              : SmallArray<AsciiLiteral,
                           MeshSpecificationData::kMaxChildShaders>(),
      .vertex_shader_source = {
          kSkSLCommonShaderHelpers, kSkSLVertexShaderHelpers,
          kVertexMainBeforeMapping,
          use_child_shaders ? AsciiLiteral() : kVertexMainTextureMappingUniform,
          kVertexMainAfterMapping,
          use_child_shaders ? kVertexMainTextureUvStamping
                            : kVertexMainTextureUvDynamic,
          kVertexMainEnd},
      .fragment_shader_source =
          use_child_shaders
              ? AsciiString{kSkSLCommonShaderHelpers,
                            kSkSLFragmentShaderHelpers,
                            kFragmentChildShaderHelpers,
                            kFragmentChildShaderMainWithHclShiftStart,
                            kFragmentChildShaderMainAfterRgba}
              : AsciiString{kSkSLCommonShaderHelpers,
                            kSkSLFragmentShaderHelpers, kFragmentMain},
  };
}

}  // namespace

MeshSpecificationData MeshSpecificationData::CreateForInProgressStroke() {
  return CreateForInProgressStrokeImpl(/*use_child_shaders=*/false);
}

namespace {

absl::StatusOr<MeshSpecificationData> CreateForStrokeImpl(
    const MeshFormat& mesh_format, bool use_child_shaders) {
  StrokeVertex::FormatAttributeIndices attribute_indices =
      StrokeVertex::FindAttributeIndices(mesh_format);
  if (attribute_indices.opacity_shift == -1 ||
      attribute_indices.side_derivative == -1 ||
      attribute_indices.side_label == -1 ||
      attribute_indices.forward_derivative == -1 ||
      attribute_indices.forward_label == -1) {
    return absl::InvalidArgumentError(
        absl::StrCat("Attributes with id `kOpacityShift`, `kSideDerivative`, "
                     "`kSideLabel`, `kForwardDerivative`, and `kForwardLabel` "
                     "are required. Got `mesh_format`: ",
                     mesh_format));
  }
  ABSL_ASSIGN_OR_RETURN(StrokeAttributeTypesAndOffsets types_and_offsets,
                        GetValidatedStrokeAttributeTypesAndOffsets(
                            mesh_format, attribute_indices));

  static_assert(kUniformBrushColorOklabName == "uBrushColorOklab");
  static_assert(kUniformPositionUnpackingTransformName ==
                "uPositionUnpackingTransform");
  static_assert(kObjectToCanvasLinearComponentName ==
                "uObjectToCanvasLinearComponent");
  static_assert(kUniformSideDerivativeUnpackingTransformName ==
                "uSideUnpackingTransform");
  static_assert(kUniformForwardDerivativeUnpackingTransformName ==
                "uForwardUnpackingTransform");
  static_assert(kTextureMappingName == "uTextureMapping");
  static_assert(kTextureAnimationProgressName == "uTextureAnimationProgress");
  static_assert(kNumTextureAnimationFramesName == "uNumTextureAnimationFrames");
  static_assert(kNumTextureAnimationRowsName == "uNumTextureAnimationRows");
  static_assert(kNumTextureAnimationColumnsName ==
                "uNumTextureAnimationColumns");
  static_assert(kAnimationRepeatModeName == "uAnimationRepeatMode");
  // Do not use `layout(color)` for `uBrushColorOklab`, as the color is being
  // converted into its color space (Oklab) manually rather than relying on any
  // implicit conversion of `setColorUniform`.
  //
  // `kVertexMainTextureMappingUniform` (`uniform int uTextureMapping;`) is
  // inserted between `kVertexMainStartBeforeMapping` and
  // `kVertexMainStartAfterMapping` when `!use_child_shaders`, and omitted when
  // `use_child_shaders` (where per-layer `uTextureMappings` is declared in the
  // fragment shader instead).
  constexpr AsciiLiteral kVertexMainStartBeforeMapping = R"(
      uniform float4 uObjectToCanvasLinearComponent;
      uniform float4 uBrushColorOklab;
      uniform float4 uPositionUnpackingTransform;
      uniform float4 uSideUnpackingTransform;
      uniform float4 uForwardUnpackingTransform;
)";
  constexpr AsciiLiteral kVertexMainStartAfterMapping =
      R"(      uniform float uTextureAnimationProgress;
      uniform int uNumTextureAnimationFrames;
      uniform int uNumTextureAnimationRows;
      uniform int uNumTextureAnimationColumns;
      uniform int uAnimationRepeatMode;

      Varyings main(const Attributes attributes) {
        Varyings varyings;

        float3 positionAndOpacityShift = unpackPositionAndOpacityShift(
            uPositionUnpackingTransform, attributes.positionAndOpacityShift);
        varyings.position = positionAndOpacityShift.xy;

        varyings.position += calculateAntialiasingAndPositionOutset(
            unpackDerivativeAndLabel(uSideUnpackingTransform,
                                     attributes.sideDerivativeAndLabel),
            unpackDerivativeAndLabel(uForwardUnpackingTransform,
                                     attributes.forwardDerivativeAndLabel),
            mat2FromFloat4ColumnMajor(uObjectToCanvasLinearComponent),
            varyings.pixelsPerDimension,
            varyings.normalizedToEdgeLRFB,
            varyings.outsetPixelsLRFB);
  )";
  // `varyings.color` holds unpremultiplied Oklab when `hclShift` is present
  // (converted in `kFragmentMain`), and unpremultiplied linear sRGB otherwise
  // (consumed directly by `kFragmentMainLinearColor`).
  constexpr AsciiLiteral kVertexMainColorWithHclShift = R"(
        varyings.color = applyHCLAndOpacityShift(
            unpackHCLColorShift(attributes.hclShift),
            positionAndOpacityShift.z,
            uBrushColorOklab);
  )";
  constexpr AsciiLiteral kVertexMainColorWithoutHclShift = R"(
        varyings.color = float4(
            convertOklabToLinearSrgb(uBrushColorOklab).rgb,
            applyOpacityShift(positionAndOpacityShift.z, uBrushColorOklab.a));
  )";

  // There are three cases for computing texture coordinates in the shader.
  //
  // Case 1: 12-bit surface U and V and 8-bit paint animation offset. This is
  // used for particle-based meshes to support (potentially-animated) "stamping"
  // textured particles.
  static_assert(
      BrushPaint::TextureLayer{BrushPaint::StampingTexture{}}.index() == 1);
  constexpr AsciiLiteral
      kVertexMainTextureUvWithSurfaceUvAndPaintAnimationOffset = R"(
        if (uTextureMapping == 1) {
          varyings.textureCoords = calculateStampingTextureUv(
              unpackSurfaceUv(attributes.surfaceUvAndPaintAnimationOffset.xyz),
              unpackPaintAnimationOffset(
                  attributes.surfaceUvAndPaintAnimationOffset.w),
              uTextureAnimationProgress,
              uNumTextureAnimationFrames,
              uNumTextureAnimationRows,
              uNumTextureAnimationColumns,
              uAnimationRepeatMode);
        } else {
          varyings.textureCoords = varyings.position;
        }
  )";
  constexpr AsciiLiteral kVertexMainTextureUvStampingWithSurfaceUv = R"(
        varyings.textureCoords = calculateStampingTextureUv(
            unpackSurfaceUv(attributes.surfaceUvAndPaintAnimationOffset.xyz),
            unpackPaintAnimationOffset(
                attributes.surfaceUvAndPaintAnimationOffset.w),
            uTextureAnimationProgress,
            uNumTextureAnimationFrames,
            uNumTextureAnimationRows,
            uNumTextureAnimationColumns,
            uAnimationRepeatMode);
  )";
  // Case 2: 12-bit surface U, 20-bit surface V, and no paint animation
  // offset. This is used for extruded (non-particle-based) meshes to support
  // winding textured extruded strokes.
  //
  // TODO: b/330511293 - Support this case.
  //
  // Case 3: No surface UV or paint animation offset attribute is available at
  // all; stamping/winding textures are not supported for this mesh.
  constexpr AsciiLiteral kVertexMainTextureUvWithoutSurfaceUv = R"(
        varyings.textureCoords = varyings.position;
  )";

  constexpr AsciiLiteral kVertexMainEnd = R"(
        return varyings;
      }
  )";

  absl::InlinedVector<Attribute, 5> mesh_specification_attributes = {
      {.type = types_and_offsets.position_and_opacity_shift.type,
       .offset = types_and_offsets.position_and_opacity_shift.offset,
       .name = "positionAndOpacityShift"},
      {.type = types_and_offsets.side_derivative_and_label->type,
       .offset = types_and_offsets.side_derivative_and_label->offset,
       .name = "sideDerivativeAndLabel"},
      {.type = types_and_offsets.forward_derivative_and_label->type,
       .offset = types_and_offsets.forward_derivative_and_label->offset,
       .name = "forwardDerivativeAndLabel"}};

  if (types_and_offsets.hcl_shift.has_value()) {
    mesh_specification_attributes.push_back(
        {.type = types_and_offsets.hcl_shift->type,
         .offset = types_and_offsets.hcl_shift->offset,
         .name = "hclShift"});
  }
  if (types_and_offsets.surface_uv_and_paint_animation_offset.has_value()) {
    mesh_specification_attributes.push_back(
        {.type = types_and_offsets.surface_uv_and_paint_animation_offset->type,
         .offset =
             types_and_offsets.surface_uv_and_paint_animation_offset->offset,
         .name = "surfaceUvAndPaintAnimationOffset"});
  }

  bool has_hcl_shift = types_and_offsets.hcl_shift.has_value();
  bool has_surface_uv =
      types_and_offsets.surface_uv_and_paint_animation_offset.has_value();

  absl::InlinedVector<Uniform, MeshSpecificationData::kMaxUniforms> uniforms = {
      {.type = UniformType::kFloat4,
       .id = UniformId::kObjectToCanvasLinearComponent},
      {.type = UniformType::kFloat4, .id = UniformId::kBrushColorOklab},
      {.type = UniformType::kFloat4,
       .id = UniformId::kPositionUnpackingTransform,
       .unpacking_attribute_index = attribute_indices.position},
      {.type = UniformType::kFloat4,
       .id = UniformId::kSideDerivativeUnpackingTransform,
       .unpacking_attribute_index = attribute_indices.side_derivative},
      {.type = UniformType::kFloat4,
       .id = UniformId::kForwardDerivativeUnpackingTransform,
       .unpacking_attribute_index = attribute_indices.forward_derivative}};
  AppendTextureUniforms(use_child_shaders, uniforms);

  AsciiLiteral vertex_texture_uv = kVertexMainTextureUvWithoutSurfaceUv;
  if (has_surface_uv) {
    // TODO: b/330511293 - If there's a surface UV, but no paint animation
    // offset, use `kVertexMainTextureUvWithSurfaceUvOnly` here.
    vertex_texture_uv =
        use_child_shaders
            ? kVertexMainTextureUvStampingWithSurfaceUv
            : kVertexMainTextureUvWithSurfaceUvAndPaintAnimationOffset;
  }

  return MeshSpecificationData{
      .attributes =
          SmallArray<Attribute, MeshSpecificationData::kMaxAttributes>(
              absl::MakeSpan(mesh_specification_attributes)),
      .vertex_stride = mesh_format.PackedVertexStride(),
      .varyings = {
          // Holds unpremultiplied Oklab when `hclShift` is present, or
          // unpremultiplied linear sRGB otherwise.
          {.type = VaryingType::kFloat4, .name = "color"},
          {.type = VaryingType::kFloat2, .name = "pixelsPerDimension"},
          {.type = VaryingType::kFloat4, .name = "normalizedToEdgeLRFB"},
          {.type = VaryingType::kFloat4, .name = "outsetPixelsLRFB"},
          {.type = VaryingType::kFloat2, .name = "textureCoords"}},
      .uniforms = SmallArray<Uniform, MeshSpecificationData::kMaxUniforms>(
          absl::MakeSpan(uniforms)),
      .child_shader_names =
          use_child_shaders
              ? SmallArray<AsciiLiteral,
                           MeshSpecificationData::kMaxChildShaders>(
                    absl::MakeConstSpan(kChildShaderNames))
              : SmallArray<AsciiLiteral,
                           MeshSpecificationData::kMaxChildShaders>(),
      .vertex_shader_source = {
          kSkSLCommonShaderHelpers, kSkSLVertexShaderHelpers,
          kVertexMainStartBeforeMapping,
          use_child_shaders ? AsciiLiteral() : kVertexMainTextureMappingUniform,
          kVertexMainStartAfterMapping,
          has_hcl_shift ? kVertexMainColorWithHclShift
                        : kVertexMainColorWithoutHclShift,
          vertex_texture_uv, kVertexMainEnd},
      .fragment_shader_source =
          use_child_shaders
              ? AsciiString{kSkSLCommonShaderHelpers,
                            kSkSLFragmentShaderHelpers,
                            kFragmentChildShaderHelpers,
                            has_hcl_shift
                                ? kFragmentChildShaderMainWithHclShiftStart
                                : kFragmentChildShaderMainLinearColorStart,
                            kFragmentChildShaderMainAfterRgba}
              : AsciiString{kSkSLCommonShaderHelpers,
                            kSkSLFragmentShaderHelpers,
                            has_hcl_shift ? kFragmentMain
                                          : kFragmentMainLinearColor},
  };
}

}  // namespace

absl::StatusOr<MeshSpecificationData> MeshSpecificationData::CreateForStroke(
    const MeshFormat& mesh_format) {
  return CreateForStrokeImpl(mesh_format, /*use_child_shaders=*/false);
}

MeshSpecificationData
MeshSpecificationData::CreateForInProgressStrokeWithChildShaders() {
  return CreateForInProgressStrokeImpl(/*use_child_shaders=*/true);
}

absl::StatusOr<MeshSpecificationData>
MeshSpecificationData::CreateForInProgressStrokeWithChildShaders(
    const MeshFormat& mesh_format) {
  if (mesh_format != StrokeVertex::FullMeshFormat()) {
    return absl::InvalidArgumentError(absl::StrCat(
        "Got a `mesh_format` not from an `InProgressStroke`: ", mesh_format));
  }
  return CreateForInProgressStrokeWithChildShaders();
}

absl::StatusOr<MeshSpecificationData>
MeshSpecificationData::CreateForStrokeWithChildShaders(
    const MeshFormat& mesh_format) {
  return CreateForStrokeImpl(mesh_format, /*use_child_shaders=*/true);
}

}  // namespace ink::skia_common_internal

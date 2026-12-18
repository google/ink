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

#ifndef INK_RENDERING_SKIA_COMMON_INTERNAL_MESH_SPECIFICATION_DATA_
#define INK_RENDERING_SKIA_COMMON_INTERNAL_MESH_SPECIFICATION_DATA_

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>

#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "ink/geometry/mesh_format.h"
#include "ink/rendering/common/stroke_attribute_helpers.h"
#include "ink/types/small_array.h"

namespace ink::skia_common_internal {

// A wrapper around a string view that is guaranteed to contain only ASCII
// characters. This can only be default-constructed as an empty string
// or initialized from a string literal with a consteval constructor that
// asserts the contents are constexpr ASCII).
class AsciiLiteral {
 public:
  constexpr AsciiLiteral() = default;

  // This constructor is not explicit to allow this to be initialized via
  // the more standard idioms for initializing string literals, like:
  // constexpr AsciiLiteral kMyLiteral = "some ASCII string";
  // Or:
  // {.ascii_literal_field = "some ASCII string"};
  template <size_t N>
  // NOLINTNEXTLINE(google-explicit-constructor)
  consteval AsciiLiteral(const char (&str)[N]) : view_(str) {
    for (size_t i = 0; i < N - 1; ++i) {
      // Cast to unsigned char for numeric comparison.
      if (static_cast<unsigned char>(str[i]) > 0x7F || str[i] == '\0') {
        compile_time_error("String literal must contain only ASCII characters");
      }
    }
  }

  friend constexpr bool operator==(const AsciiLiteral& lhs,
                                   const AsciiLiteral& rhs) = default;

  constexpr const char* ascii_c_str() const { return view_.data(); }
  constexpr bool empty() const { return view_.empty(); }
  constexpr size_t size() const { return view_.size(); }

 private:
  // Not defined, an error to call in a consteval context.
  void compile_time_error(const char* message);

  absl::string_view view_ = "";
};

// A wrapper around a string that is guaranteed to contain only ASCII
// characters. Can only be initialized to empty or with a concatenated
// initializer list of `AsciiLiteral`s (or literal strings containing only
// ASCII characters).
class AsciiString {
 public:
  AsciiString() = default;

  AsciiString(std::initializer_list<AsciiLiteral> args) {
    for (const AsciiLiteral& literal : args) {
      str_ += literal.ascii_c_str();
    }
  }

  const char* ascii_c_str() const { return str_.c_str(); }
  bool empty() const { return str_.empty(); }
  size_t size() const { return str_.size(); }

 private:
  std::string str_;
};

// Platform-independent data that roughly mirrors, and can be used to create, an
// Android `graphics.MeshSpecification` or a C++ `SkMeshSpecification`.
//
// This type also includes information about uniforms, which can be used after
// construction of the platform-specific specification. On Android, this
// information is needed because the `graphics.MeshSpecification` API does not
// include a way to query for available uniforms.
//
// These enums and constants should match CanvasMeshRenderer.kt.
//
// TODO: b/284117747 - Use this type in place of `ink::SkiaMeshFormat`.
struct MeshSpecificationData {
  //
  // Skia limits the number of attributes to 8 and the number of varyings to 6
  // (see https://api.skia.org/classSkMeshSpecification.html).
  static constexpr int kMaxAttributes = 8;
  static constexpr int kMaxVaryings = 6;
  // Skia doesn't seem to place any clear limit on the number of uniforms, so
  // this value is just the size we choose to use for our array. Currently it is
  // set to the actual number of uniforms we happen to use right now.
  static constexpr int kMaxUniforms = 13;

  // Maximum number of `uniform shader` children (`uTexture0`..`uTexture3`)
  // declared by child-shader mesh fragment shaders. Matches
  // `BrushPaint::MaxTextureLayers()`.
  // LINT.IfChange(max_texture_layers)
  static constexpr int kMaxChildShaders = 4;
  // LINT.ThenChange(
  //   ../../../brush/brush_paint.cc:max_texture_layers,
  //   mesh_specification_data.cc:max_texture_layers
  // )

  // Subsets of shader variable types for attributes, varyings, and uniforms
  // that are used by Ink and available across platforms.
  //
  // Note that enumerators with equivalent names are given the same underlying
  // value to simplify passing the values across the JNI boundary.
  using AttributeType = ink::rendering::AttributeType;
  enum class VaryingType {
    kFloat2 = 1,
    kFloat4 = 3,
  };
  enum class UniformType {
    kFloat = 0,
    kFloat4 = 3,
    kInt = 5,
    kInt4 = 6,
  };

  enum class UniformId {
    // The 2D linear component of an `AffineTransform` that describes the
    // complete transformation from "object" coordinates to canvas coordinates.
    // This requires that the object-to-canvas matrix used during drawing is an
    // affine transform.
    kObjectToCanvasLinearComponent = 0,
    // `Brush::GetColor()` converted into (unpremultiplied) Oklab space.
    kBrushColorOklab = 1,
    // Transform parameters used to convert packed attribute values to back to
    // their original values. See `Mesh::VertexAttributeUnpackingParams()`.
    kPositionUnpackingTransform = 2,
    kSideDerivativeUnpackingTransform = 3,
    kForwardDerivativeUnpackingTransform = 4,
    // The `std::variant::index()` of the `BrushPaint::TextureLayer` being used.
    // TODO: b/375203215 - Get rid of this uniform once we are able to mix
    // different texture mapping modes in a single `BrushPaint`.
    kTextureMapping = 5,
    // The current progress, a float in [0, 1], of the texture animation.
    //
    // We must pass both animation progress and number of frames to the shader,
    // rather than computing a frame index from these on the CPU and passing
    // only that. Why? Each particle in a stroke can have a different progress
    // offset, and these offsets are not quantized to animation frame
    // boundaries. Therefore the conversion to frame indices depends on both the
    // stroke-wide progress and the per-particle offset, the latter of which is
    // only available in the vertex shader.
    kTextureAnimationProgress = 6,
    // The number of frames in the texture animation, as an int (1 or greater).
    kNumTextureAnimationFrames = 7,
    kNumTextureAnimationRows = 8,
    kNumTextureAnimationColumns = 9,
    // Specifies what should happen when a texture animation repeats.  This is
    // an int, and must either be 0 for "restart" mode or 1 for "reverse" mode.
    kAnimationRepeatMode = 10,
    // Number of active child texture layers (`uTexture0`..`uTexture{n-1}`) in a
    // child-shader mesh fragment shader, as an int in `[0, kMaxChildShaders]`.
    kNumTextureLayers = 11,
    // Per-layer texture mapping mode (`int4`) for child texture layers 0..3,
    // where each component is the `std::variant::index()` of the corresponding
    // `BrushPaint::TextureLayer` (0 for tiling via `varyings.position`, 1 for
    // stamping via `varyings.textureCoords`).
    kTextureMappings = 12,
    // Per-layer `BrushPaint::BlendMode` enum value (`int4`) for child texture
    // layers 0..3. Component `i` blends the accumulated result of layers
    // `[0..i]` (src) with layer `i + 1` (dst), or with the premultiplied brush
    // color for the last active layer (`uNumTextureLayers - 1`).
    kTextureBlendModes = 13,
  };

  struct Attribute {
    AttributeType type;
    int32_t offset;
    AsciiLiteral name;
  };

  struct Varying {
    VaryingType type;
    AsciiLiteral name;
  };

  struct Uniform {
    UniformType type;
    UniformId id;
    // If the uniform represents an attribute unpacking transform, this value
    // gives the index of the associated vertex attribute in the `Mesh`.
    std::optional<int> unpacking_attribute_index;
  };

  // Returns the uniform name for a given `id`.
  //
  // It will return an empty `AsciiLiteral` if `id` is not one of the named
  // enumerators of `UniformId`.
  static AsciiLiteral GetUniformName(UniformId id);

  // Returns the child shader uniform name (`uTexture0`..`uTexture3`) for a
  // zero-based `index`, or an empty `AsciiLiteral` if `index` is outside
  // `[0, kMaxChildShaders)`.
  static AsciiLiteral GetChildShaderName(int index);

  // TODO: b/284117747 - The following factory functions for strokes will need a
  // `const BrushFamily&` parameter to determine texture mapping and other
  // rendering options that may use two identical `MeshFormat`s differently.

  // Returns the mesh specification data for an `InProgressStroke`.
  //
  // This function should be the preferred way to get the specification data for
  // native C++ Skia rendering, where we will be sure that we are drawing an
  // `InProgressStroke`.
  static MeshSpecificationData CreateForInProgressStroke();

  // Returns data for rendering a `MutableMesh` created by an
  // `InProgressStroke`.
  //
  // This function is useful for JNI code that may not receive a complete
  // `InProgressStroke` object as part of its API, and may not be certain that a
  // `MeshFormat` or `MutableMesh` came from an `InProgressStroke`.
  //
  // Returns an invalid argument error if `mesh_format` is not the format used
  // by `InProgressStroke`.
  static absl::StatusOr<MeshSpecificationData> CreateForInProgressStroke(
      const MeshFormat& mesh_format);

  // Returns data for rendering a `PartitionedMesh` created for a `Stroke`.
  //
  // Unlike the two overloads for `InProgressStroke`, this function accepting a
  // `MeshFormat` is the only way to get specification data for a `Stroke`.
  // This is because a `Stroke` may be constructed with a deserialized
  // `PartitionedMesh`, in which case there is no guarantee for the rendering
  // compatibility of the `MeshFormat` it contains.
  //
  // Returns an invalid argument error if `mesh_format` is not supported.
  // Support requirements:
  //   * The format must contain all properties of an `InProgressStroke` vertex
  //     with the exception of HCL color shift, which is optional.
  //   * The following `MeshFormat::Attribute`s must be at adjacent indices in
  //     the format:
  //       a. position immediately followed by opacity-shift
  //       b. side-derivative immediately followed by side-label
  //       c. forward-derivative immediately followed by forward-label
  //   * The packed `MeshFormat::AttributeType` must be supported, including the
  //     combination of types for each tuple of named `MeshFormat::Attribute`s
  //     above.
  //
  // The packed representation of the `MeshFormat` used by `InProgressStroke`
  // will always be supported.
  static absl::StatusOr<MeshSpecificationData> CreateForStroke(
      const MeshFormat& mesh_format);

  // Like `CreateForInProgressStroke()`, except the fragment shader declares
  // `kMaxChildShaders` child shaders (`uTexture0`..`uTexture3`, recorded in
  // `child_shader_names`) and composites the first `uNumTextureLayers` layers
  // in order using `uTextureBlendModes`, then blends the combined texture with
  // the premultiplied brush color into `out float4 color`. Each active layer
  // samples `varyings.position` when its `uTextureMappings` component is 0
  // (tiling) or `varyings.textureCoords` when it is 1 (stamping). Omits
  // `UniformId::kTextureMapping`; the vertex shader unconditionally populates
  // `varyings.textureCoords` with stamping UVs so stamping layers can read it
  // while tiling layers read `varyings.position`.
  //
  // The fragment shader outputs premultiplied linear sRGB and expects every
  // active child shader to return premultiplied linear sRGB. Because Skia
  // evaluates mesh child shaders in the destination color space (and forbids
  // color transform intrinsics such as `toLinearSrgb()` in mesh fragment
  // shaders) while converting `out float4 color` from linear sRGB to the
  // destination color space, callers must wrap active child shaders so they
  // yield premultiplied linear sRGB on color-managed targets (for example,
  // `SkShader::makeWithWorkingColorSpace(SkColorSpace::MakeSRGBLinear(),
  // dst_cs)` in C++ Skia when `dst_cs != nullptr`, or a linearizing
  // `RuntimeShader` on Android) to avoid double-gamma-encoding on sRGB
  // surfaces. Callers pass `kMaxChildShaders` child pointers (using null
  // `SkMesh::ChildPtr{}` for unused trailing slots `>= uNumTextureLayers`) and
  // draw with no paint shader and a `DST` mesh blend mode so `out float4 color`
  // is not blended again with the paint color.
  static MeshSpecificationData CreateForInProgressStrokeWithChildShaders();

  // Like `CreateForInProgressStroke(mesh_format)`, with child-shader sampling
  // and blending as described by
  // `CreateForInProgressStrokeWithChildShaders()`.
  static absl::StatusOr<MeshSpecificationData>
  CreateForInProgressStrokeWithChildShaders(const MeshFormat& mesh_format);

  // Like `CreateForStroke(mesh_format)`, with child-shader sampling and
  // blending as described by `CreateForInProgressStrokeWithChildShaders()`.
  // When `mesh_format` includes `MeshFormat::AttributeId::kSurfaceUv`, the
  // vertex shader unconditionally populates `varyings.textureCoords` with
  // stamping UVs; otherwise it sets `varyings.textureCoords` to
  // `varyings.position`.
  static absl::StatusOr<MeshSpecificationData> CreateForStrokeWithChildShaders(
      const MeshFormat& mesh_format);

  SmallArray<Attribute, kMaxAttributes> attributes;
  int32_t vertex_stride;
  SmallArray<Varying, kMaxVaryings> varyings;
  SmallArray<Uniform, kMaxUniforms> uniforms;
  // Ordered names of `uniform shader` children declared in
  // `fragment_shader_source` (`uTexture0`..`uTexture3`). Empty when no child
  // shaders are used.
  SmallArray<AsciiLiteral, kMaxChildShaders> child_shader_names;
  AsciiString vertex_shader_source;
  AsciiString fragment_shader_source;
};

}  // namespace ink::skia_common_internal

#endif  // INK_RENDERING_SKIA_COMMON_INTERNAL_MESH_SPECIFICATION_DATA_

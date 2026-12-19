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

#ifndef INK_RENDERING_SKIA_COMMON_INTERNAL_SKSL_COMMON_SHADER_HELPER_FUNCTIONS_H_
#define INK_RENDERING_SKIA_COMMON_INTERNAL_SKSL_COMMON_SHADER_HELPER_FUNCTIONS_H_

#include "ink/rendering/skia/common_internal/mesh_specification_data.h"

namespace ink::skia_common_internal {

// SkSL source code for shader helper functions used by both vertex and fragment
// shader stages.
//
// The functions in this file should be pure and not directly depend on the
// definitions of the mesh SkSL `Attributes` or `Varyings` structs.
//
// The source is held in a single `AsciiLiteral` made of adjacent raw string
// literals concatenated by the compiler, which allows insertion of
// documentation comments for each function.
inline constexpr AsciiLiteral kSkSLCommonShaderHelpers =
    // Returns the target vertex outset in pixels based on the `widthInPixels`
    // of the current triangle.
    //
    // The pixel outset is calculated by the
    // `calculateAntialiasingAndPositionOutset()` vertex shader helper to
    // increase the size of triangles so that they do not visibly shrink when
    // calculating `simulatedPixelCoverage()` in the fragment shader.
    //
    // The goal of the outset is to make the triangle contain the center of any
    // pixel it intersects so that we get a fragment shader run at that pixel.
    // The shortest distance from the center of a pixel to one of its edges is
    // 0.5 px, but the distance to a corner is sqrt(2)/2 = 0.707106... px. This
    // larger distance produces smoother edges at widths greater than or equal
    // to a single pixel, but produces a greater amount of luminosity flicker
    // below that. So we compromise and transition back to a target outset of
    // 0.5 px when `widthInPixels` begins to drop below 1 px.
    //
    R"(
    // LINT.IfChange(target_antialiasing_pixel_outset)
    float targetAntialiasingPixelOutset(const float widthInPixels) {
      return mix(0.5, 0.707107, saturate(2.0 * (widthInPixels - 0.5)));
    }
    // LINT.ThenChange(../../webgpu/StrokeShader.wgsl:target_antialiasing_pixel_outset)
)"

    // Converts an (unpremultiplied) color in Oklab to linear sRGB.  For details
    // on the conversion formula, see https://bottosson.github.io/posts/oklab/
    // and/or https://en.wikipedia.org/wiki/Oklab_color_space.
    //
    // LINT.IfChange(oklab_transform)
    R"(
    float4 convertOklabToLinearSrgb(float4 oklabUnpremul) {
      float3 lab = oklabUnpremul.xyz;

      float3 lms_cbrt = float3(
          dot(lab, float3(1.0,  0.3963377774,  0.2158037573)),
          dot(lab, float3(1.0, -0.1055613458, -0.0638541728)),
          dot(lab, float3(1.0, -0.0894841775, -1.2914855480)));
      float3 lms = lms_cbrt * lms_cbrt * lms_cbrt;

      return float4(
          dot(lms, float3( 4.0767416621, -3.3077115913,  0.2309699292)),
          dot(lms, float3(-1.2684380046,  2.6097574011, -0.3413193965)),
          dot(lms, float3(-0.0041960863, -0.7034186147,  1.7076147010)),
          oklabUnpremul.a);
    })"
    // LINT.ThenChange(
    //     ../../../color/color.cc:oklab_transform,
    //     ../../webgpu/StrokeShader.wgsl:oklab_transform,
    // )
    "";

}  // namespace ink::skia_common_internal

#endif  // INK_RENDERING_SKIA_COMMON_INTERNAL_SKSL_COMMON_SHADER_HELPER_FUNCTIONS_H_

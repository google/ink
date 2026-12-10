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

// WGSL shaders that are used by Ink's non-Skia renderers.
//
// This file is based on the Skia shaders in the following files:
// - ../skia/common_internal/mesh_specification_data.cc
// - ../skia/common_internal/sksl_common_shader_helper_functions.h
// - ../skia/common_internal/sksl_vertex_shader_helper_functions.h
// - ../skia/common_internal/sksl_fragment_shader_helper_functions.h
//
// The WGSL spec differs from SkSL in some cases, so the logic in this file
// can't always be a direct match of the SkSL logic. But this code is structured
// to make it as easy as possible to keep the logic in sync. For more
// explanation on the logic in this file, see the comments in the Skia shader
// files listed above, as those comments are not duplicated here.

// The varyings passed from the vertex shader to the fragment shader.
//
// Grouped into 16 byte chunks, as some rendering backends copy varyings data in
// 16-byte increments.
struct VertexOut {
  // ===========================================================================
  // 16 bytes each
  // ===========================================================================
  @builtin(position) position: vec4<f32>,
  @location(0) color: vec4<f32>,

  // ===========================================================================
  // 16 bytes total
  // ===========================================================================
  // Separate from `position`, since that is in clip space, but we need the
  // position in stroke coordinates for texture mapping.
  @location(1) positionInStrokeCoords: vec2<f32>,
  // Note that this is not the same as the `textureCoords` varying in the
  // Skia shaders. The Skia shaders branch on the texture mapping mode in the
  // vertex shader because its fragment shader isn't responsible for texture
  // sampling, so its `textureCoords` varying may contain either the `surfaceUV`
  // vertex data (in normalized texture coordinates) or the vertex position (in
  // stroke coordinates). But in WGSL, the fragment shader is responsible for
  // texture sampling, so we always use normalized texture coordinates here, and
  // branch on the texture mapping mode in the fragment shader.
  @location(2) surfaceUV: vec2<f32>,

  // ===========================================================================
  // ********* Only 12 bytes used, padding added to make 16 bytes total ********
  // ===========================================================================
  // If anti-aliasing is enabled according to isAAEnabled() below, the following
  // values are valid.
  @location(3) aaPixelsPerDimension: vec2<f32>,
  @location(4) particleAnimationOffset: f32,
  // Padding to make the struct 16-byte aligned.
  @location(5) unusedPadding: f32,

  // ===========================================================================
  // 16 bytes each
  // ===========================================================================
  @location(6) aaNormalizedToEdgeLRFB: vec4<f32>,
  @location(7) aaOutsetPixelsLRFB: vec4<f32>,
}

// LINT.IfChange(texture_layer)
struct TextureLayer {
  // ===========================================================================
  // 16 bytes total
  // ===========================================================================
  mappingMode: u32,
  blendMode: u32,
  tilingOrigin: u32,
  tilingSizeUnit: u32,

  // ===========================================================================
  // 16 bytes total
  // ===========================================================================
  tilingSize: vec2<f32>,
  tilingOffset: vec2<f32>,

  // ===========================================================================
  // 16 bytes total
  // ===========================================================================
  tilingRotation: f32,
  stampingAnimationFrames: u32,
  stampingAnimationRows: u32,
  stampingAnimationColumns: u32,

  // ===========================================================================
  // ********* Only 4 bytes used, padding added to make 16 bytes total *********
  // ===========================================================================
  stampingAnimationRepeatMode: u32,
  padding0: u32,
  padding1: u32,
  padding2: u32,
};
// LINT.ThenChange(
//   ../metal/metal_renderer.h:texture_layer,
//   ../opengl/shader_uniforms.h:texture_layer,
//   webgpu_renderer.h:texture_layer
// )

// LINT.IfChange(max_texture_layers)
const MAX_TEXTURE_LAYERS = 4u;
// LINT.ThenChange(
//   :texture_layer_bindings,
//   ../metal/metal_renderer.h:max_texture_layers,
//   ../opengl/scoped_gl_state.h:max_texture_layers,
//   ../opengl/shader_uniforms.h:max_texture_layers,
//   webgpu_renderer.h:max_texture_layers,
//   ../../brush/brush_paint.cc:max_texture_layers
// )

// The uniforms passed to the vertex and fragment shaders.
//
// Grouped into 16 byte chunks, as some rendering backends copy uniform data in
// 16-byte increments.
// LINT.IfChange(uniforms)
struct Uniforms {
  // ===========================================================================
  // 16 byte multiples each
  // ===========================================================================
  objectToNdcTransform: mat4x4<f32>,
  // Column-major upper-left 2x2 of the affine object-to-canvas transform:
  // (m00, m01, m10, m11).
  objectToCanvasLinear: vec4<f32>,

  // ===========================================================================
  // 16 bytes each
  // ===========================================================================
  colorOklab: vec4<f32>,
  positionUnpackingTransform: vec4<f32>,
  sideDerivativeUnpackingTransform: vec4<f32>,
  forwardDerivativeUnpackingTransform: vec4<f32>,

  // ===========================================================================
  // 16 bytes total
  // ===========================================================================
  // Stride in bytes. This is positive for packed vertex data and negative for
  // unpacked vertex data.
  vertexStride: i32,

  // Offsets of each renderer vertex attribute in bytes.
  // A negative value means the attribute is not present.
  positionAndOpacityShiftOffset: u32,
  hclShiftOffset: i32,
  sideDerivativeAndLabelOffset: i32,

  // ===========================================================================
  // 16 bytes total
  // ===========================================================================
  forwardDerivativeAndLabelOffset: i32,
  surfaceUvAndPaintAnimationOffsetOffset: i32,
  brushSize: f32,
  textureLayerCount: u32,

  // ===========================================================================
  // 16 bytes total
  // ===========================================================================
  firstInputPos: vec2<f32>,
  lastInputPos: vec2<f32>,

  // ===========================================================================
  // ********* Only 8 bytes used, padding added to make 16 bytes total *********
  // ===========================================================================
  paintAnimationProgress: f32,
  // Non-zero when rendering to a non-sRGB framebuffer (e.g., an OpenGL ES 3.0+
  // `GL_RGBA8` default surface) so the fragment shader applies linear-to-sRGB
  // encoding before output. Zero for sRGB render targets (WebGPU, Metal, and
  // OpenGL `GL_SRGB8_ALPHA8` framebuffers).
  encodeOutputAsSrgb: u32,
  padding1: u32,
  padding2: u32,

  // ===========================================================================
  // Multiples of 16 bytes each
  // ===========================================================================
  layers: array<TextureLayer, MAX_TEXTURE_LAYERS>,
}
// LINT.ThenChange(
//   ../metal/metal_renderer.h:uniforms,
//   ../opengl/shader_uniforms.h:uniforms,
//   webgpu_renderer.h:uniforms
// )

@group(0) @binding(0) var<uniform> uniforms: Uniforms;
@group(0) @binding(1) var<storage, read> vertices: array<f32>;
// LINT.IfChange(texture_layer_bindings)
@group(0) @binding(2) var texture0: texture_2d<f32>;
@group(0) @binding(3) var texture1: texture_2d<f32>;
@group(0) @binding(4) var texture2: texture_2d<f32>;
@group(0) @binding(5) var texture3: texture_2d<f32>;
@group(0) @binding(6) var sampler0: sampler;
@group(0) @binding(7) var sampler1: sampler;
@group(0) @binding(8) var sampler2: sampler;
@group(0) @binding(9) var sampler3: sampler;
// LINT.ThenChange(:max_texture_layers)

// LINT.IfChange(texture_origins)
const TEXTURE_ORIGIN_STROKE_SPACE_ORIGIN: u32 = 0u;
const TEXTURE_ORIGIN_FIRST_STROKE_INPUT: u32 = 1u;
const TEXTURE_ORIGIN_LAST_STROKE_INPUT: u32 = 2u;
// LINT.ThenChange(//depot/google3/inputmethod/ink/ios/brush/INKTextureLayer.h:texture_origins)

// LINT.IfChange(texture_size_units)
const TEXTURE_SIZE_UNIT_BRUSH_SIZE: u32 = 0u;
const TEXTURE_SIZE_UNIT_STROKE_COORDINATES: u32 = 1u;
// LINT.ThenChange(//depot/google3/inputmethod/ink/ios/brush/INKTextureLayer.h:texture_size_units)

// LINT.IfChange(texture_mapping_modes)
const TEXTURE_MAPPING_MODE_TILING: u32 = 0u;
const TEXTURE_MAPPING_MODE_STAMPING: u32 = 1u;
// LINT.ThenChange(
//   ../metal/metal_renderer.cc:texture_mapping_modes,
//   ../opengl/shader_uniforms.cc:texture_mapping_modes,
//   webgpu_renderer.cc:texture_mapping_modes
// )

// LINT.IfChange(animation_repeat_mode)
const ANIMATION_REPEAT_MODE_RESTART: u32 = 0u;
const ANIMATION_REPEAT_MODE_REVERSE: u32 = 1u;
// LINT.ThenChange(//depot/google3/inputmethod/ink/ios/brush/INKTextureLayer.h:animation_repeat_mode)

// LINT.IfChange(blend_modes)
const BLEND_MODE_MODULATE: u32 = 0u;
const BLEND_MODE_DST_IN: u32 = 1u;
const BLEND_MODE_DST_OUT: u32 = 2u;
const BLEND_MODE_SRC_ATOP: u32 = 3u;
const BLEND_MODE_SRC_IN: u32 = 4u;
const BLEND_MODE_SRC_OVER: u32 = 5u;
const BLEND_MODE_DST_OVER: u32 = 6u;
const BLEND_MODE_SRC: u32 = 7u;
const BLEND_MODE_DST: u32 = 8u;
const BLEND_MODE_SRC_OUT: u32 = 9u;
const BLEND_MODE_DST_ATOP: u32 = 10u;
const BLEND_MODE_XOR: u32 = 11u;

fn blend(src: vec4<f32>, dst: vec4<f32>, mode: u32) -> vec4<f32> {
  // Assign and return after the switch so Tint's MSL SwitchReturn workaround
  // does not guard every arm with a volatile zero check.
  var result: vec4<f32>;
  switch (mode) {
    case BLEND_MODE_MODULATE: {
      result = src * dst;
    }
    case BLEND_MODE_DST_IN: {
      result = dst * src.a;
    }
    case BLEND_MODE_DST_OUT: {
      result = dst * (1.0 - src.a);
    }
    case BLEND_MODE_SRC_ATOP: {
      result = src * dst.a + dst * (1.0 - src.a);
    }
    case BLEND_MODE_SRC_IN: {
      result = src * dst.a;
    }
    case BLEND_MODE_SRC_OVER: {
      result = src + dst * (1.0 - src.a);
    }
    case BLEND_MODE_DST_OVER: {
      result = dst + src * (1.0 - dst.a);
    }
    case BLEND_MODE_SRC: {
      result = src;
    }
    case BLEND_MODE_DST: {
      result = dst;
    }
    case BLEND_MODE_SRC_OUT: {
      result = src * (1.0 - dst.a);
    }
    case BLEND_MODE_DST_ATOP: {
      result = dst * src.a + src * (1.0 - dst.a);
    }
    case BLEND_MODE_XOR: {
      result = src * (1.0 - dst.a) + dst * (1.0 - src.a);
    }
    default: {
      result = src;
    }
  }
  return result;
}
// LINT.ThenChange(//depot/google3/inputmethod/ink/ios/brush/INKTextureLayer.h:blend_modes)

// LINT.IfChange(apply_opacity_shift)
fn applyOpacityShift(opacityShift: f32, baseOpacity: f32) -> f32 {
  return saturate((opacityShift + 1.0) * baseOpacity);
}
// LINT.ThenChange(../skia/common_internal/sksl_vertex_shader_helper_functions.h:apply_opacity_shift)

// LINT.IfChange(unpack_float2_packed_into_ubyte3)
fn unpackFloat2PackedIntoUByte3(unpackingTransform: vec4<f32>,
                                packedValue0To255: vec3<f32>) -> vec2<f32> {
  let mixedXY = packedValue0To255.y / 16.0;
  let unpacked = vec2<f32>(
    16.0 * packedValue0To255.x + floor(mixedXY),
    4096.0 * fract(mixedXY) + packedValue0To255.z
  );
  return unpackingTransform.yw * unpacked + unpackingTransform.xz;
}
// LINT.ThenChange(../skia/common_internal/sksl_vertex_shader_helper_functions.h:unpack_float2_packed_into_ubyte3)

// LINT.IfChange(surface_uv_unpacking)
fn unpackSurfaceUvAndPaintAnimationOffset(packedValue0To255: vec4<f32>) -> vec3<f32> {
  return vec3<f32>(
    vec2<f32>(
      (16.0 * packedValue0To255.x + floor(packedValue0To255.y / 16.0)),
      (4096.0 * fract(packedValue0To255.y / 16.0) + packedValue0To255.z)
    ) / 4095.0,
    packedValue0To255.w / 240.0
  );
}
// LINT.ThenChange(
//     ../skia/common_internal/sksl_vertex_shader_helper_functions.h:surface_uv_unpacking,
//     ../skia/common_internal/sksl_vertex_shader_helper_functions.h:anim_unpacking,
//     ../../strokes/internal/stroke_vertex.h:anim_packing)

// LINT.IfChange(calculate_animation_frame_index)
fn calculateAnimationRestartModeFrameIndex(progress: f32,
                                           numFrames: f32) -> f32 {
  return floor(fract(progress) * numFrames);
}

fn calculateAnimationReverseModeFrameIndex(progress: f32,
                                           numFrames: f32) -> f32 {
  let zigzag = abs(2.0 * fract(progress + 0.5) - 1.0);
  return floor(zigzag * (numFrames - 1.0) + 0.5);
}
// LINT.ThenChange(../skia/common_internal/sksl_vertex_shader_helper_functions.h:calculate_animation_frame_index)

// LINT.IfChange(calculate_stamping_texture_uv)
fn calculateStampingTextureUv(surfaceUv: vec2<f32>,
                              particleAnimationOffset: f32,
                              textureAnimationProgress: f32,
                              numTextureAnimationFrames: u32,
                              numTextureAnimationRows: u32,
                              numTextureAnimationColumns: u32,
                              animationRepeatMode: u32) -> vec2<f32> {
  if (numTextureAnimationFrames <= 1u ||
      numTextureAnimationRows == 0u ||
      numTextureAnimationColumns == 0u) {
    return surfaceUv;
  }
  let rawProgress = textureAnimationProgress + particleAnimationOffset;
  let numFrames = f32(numTextureAnimationFrames);
  var frameIndex = 0.0;
  if (animationRepeatMode == ANIMATION_REPEAT_MODE_REVERSE) {
    frameIndex =
      calculateAnimationReverseModeFrameIndex(rawProgress, numFrames);
  } else {
    frameIndex =
      calculateAnimationRestartModeFrameIndex(rawProgress, numFrames);
  }
  let numRows = f32(numTextureAnimationRows);
  let numColumns = f32(numTextureAnimationColumns);
  let frameRow = floor(frameIndex / numColumns);
  // Keep `floor()` (and avoid `u32` division, whose `tint_div_u32` helper
  // collides when linking separately translated Metal stages) so Metal's
  // default fast-math does not reassociate
  // `surfaceUv.x + (frameIndex - frameRow * numColumns)` and drop `surfaceUv.x`
  // mantissa precision at higher frame indices.
  let frameColumn = floor(frameIndex - frameRow * numColumns + 0.5);
  return (surfaceUv + vec2<f32>(frameColumn, frameRow)) /
         vec2<f32>(numColumns, numRows);
}
// LINT.ThenChange(../skia/common_internal/sksl_vertex_shader_helper_functions.h:calculate_stamping_texture_uv)

// LINT.IfChange(position_and_opacity_unpacking)
fn unpackPositionAndOpacityShift(unpackingTransform: vec4<f32>,
                                 packedValue0To255: vec4<f32>) -> vec3<f32> {
  return vec3<f32>(
    unpackFloat2PackedIntoUByte3(unpackingTransform, packedValue0To255.xyz),
    packedValue0To255.w / 127.0 - 1.0
  );
}
// LINT.ThenChange(../skia/common_internal/sksl_vertex_shader_helper_functions.h:position_and_opacity_unpacking)

// LINT.IfChange(derivative_and_label_unpacking)
fn unpackDerivativeAndLabel(unpackingTransform: vec4<f32>,
                            packedValue0To255: vec4<f32>) -> vec3<f32> {
  return vec3<f32>(
      unpackFloat2PackedIntoUByte3(unpackingTransform, packedValue0To255.xyz),
      packedValue0To255.w - 128.0
  );
}
// LINT.ThenChange(../skia/common_internal/sksl_vertex_shader_helper_functions.h:label_packing)

// LINT.IfChange(hcl_shift_unpacking)
fn unpackHCLColorShift(packedValue0To255: vec4<f32>) -> vec3<f32> {
  return vec3<f32>(
    4.0 * packedValue0To255.x + floor(packedValue0To255.y / 64.0),
    1024.0 * fract(packedValue0To255.y / 64.0) + floor(packedValue0To255.z / 16.0),
    1024.0 * fract(packedValue0To255.z / 16.0) + packedValue0To255.w / 4.0
  ) / 511.0 - vec3<f32>(1.0);
}
// LINT.ThenChange(../skia/common_internal/sksl_vertex_shader_helper_functions.h:hcl_shift_unpacking)

// LINT.IfChange(oklab_transform)
fn convertOklabToLinearSrgb(oklabUnpremul: vec4<f32>) -> vec4<f32> {
  let lab = oklabUnpremul.xyz;

  let lms_cbrt = vec3<f32>(
    dot(lab, vec3<f32>(1.0,  0.3963377774,  0.2158037573)),
    dot(lab, vec3<f32>(1.0, -0.1055613458, -0.0638541728)),
    dot(lab, vec3<f32>(1.0, -0.0894841775, -1.2914855480))
  );
  let lms = lms_cbrt * lms_cbrt * lms_cbrt;

  return vec4<f32>(
    dot(lms, vec3<f32>( 4.0767416621, -3.3077115913,  0.2309699292)),
    dot(lms, vec3<f32>(-1.2684380046,  2.6097574011, -0.3413193965)),
    dot(lms, vec3<f32>(-0.0041960863, -0.7034186147,  1.7076147010)),
    oklabUnpremul.a
  );
}
// LINT.ThenChange(
//     ../../color/color.cc:oklab_transform,
//     ../skia/common_internal/sksl_fragment_shader_helper_functions.h:oklab_transform,
// )

// LINT.IfChange(apply_hcl_and_opacity_shift)
fn applyHCLAndOpacityShift(hclShift: vec3<f32>,
                           opacityShift: f32,
                           oklabUnpremul: vec4<f32>) -> vec4<f32> {
  var L = oklabUnpremul.x;
  var ab = oklabUnpremul.yz;

  let hueOffsetRadians = hclShift.x * radians(360.0);
  let hueOffsetSin = sin(hueOffsetRadians);
  let hueOffsetCos = cos(hueOffsetRadians);
  let chromaMultiplier = hclShift.y + 1.0;
  let lightnessOffset = hclShift.z;

  ab = mat2x2f(hueOffsetCos, hueOffsetSin, -hueOffsetSin, hueOffsetCos) * ab;
  ab *= chromaMultiplier;
  L += lightnessOffset;

  return vec4<f32>(L, ab, applyOpacityShift(opacityShift, oklabUnpremul.a));
}
// LINT.ThenChange(../skia/common_internal/sksl_vertex_shader_helper_functions.h:apply_hcl_and_opacity_shift)

// LINT.IfChange(decode_margins)
fn decodeMargins(labels: vec2<f32>) -> vec2<f32> {
  return (4.0 / 126.0) * max(abs(labels) - vec2<f32>(1.0), vec2<f32>(0.0));
}
// LINT.ThenChange(../skia/common_internal/sksl_vertex_shader_helper_functions.h:margin_encoding)

// LINT.IfChange(orthogonal)
fn orthogonal(v: vec2<f32>) -> vec2<f32> {
  return vec2<f32>(-v.y, v.x);
}
// LINT.ThenChange(../skia/common_internal/sksl_vertex_shader_helper_functions.h:orthogonal)

// LINT.IfChange(calculate_antialiasing_and_position_outset)
fn calculateAntialiasingAndPositionOutset(
    sideDerivativeAndLabel: vec3<f32>,
    forwardDerivativeAndLabel: vec3<f32>,
    objectToCanvasLinearComponent: mat2x2<f32>,
    pixelsPerDimension: ptr<function, vec2<f32>>,
    normalizedToEdgeLRFB: ptr<function, vec4<f32>>,
    outsetPixelsLRFB: ptr<function, vec4<f32>>) -> vec2<f32> {
  let sideDerivative = sideDerivativeAndLabel.xy;
  let forwardDerivative = forwardDerivativeAndLabel.xy;

  *pixelsPerDimension =
    abs(determinant(objectToCanvasLinearComponent)) *
    vec2<f32>(dot(sideDerivative, sideDerivative),
              dot(forwardDerivative, forwardDerivative)) /
      max(vec2<f32>(0.000001), vec2<f32>(length(objectToCanvasLinearComponent *
                                                orthogonal(sideDerivative)),
                                         length(objectToCanvasLinearComponent *
                                                orthogonal(forwardDerivative))));

  let labels = vec2<f32>(sideDerivativeAndLabel.z,
                         forwardDerivativeAndLabel.z);

  *normalizedToEdgeLRFB = vec4<f32>(f32(labels.x > -0.005),
                                    f32(labels.x < 0.005),
                                    f32(labels.y > -0.005),
                                    f32(labels.y < 0.005));

  let pixelOutsetTarget =
    targetAntialiasingPixelOutset((*pixelsPerDimension).x);
  let outsetTargets =
    vec2<f32>(pixelOutsetTarget) /
    max(vec2<f32>(0.000001), *pixelsPerDimension);
  var outsets = min(outsetTargets, decodeMargins(labels));
  outsets.x = mix(outsetTargets.x, outsets.x,
                  saturate(4.0 * (*pixelsPerDimension).x - 1.0));
  let fromEdge = vec4<f32>(1.0) - *normalizedToEdgeLRFB;
  *outsetPixelsLRFB =
    pixelOutsetTarget * fromEdge * (outsets / outsetTargets).xxyy;

  let sideOutset = sign(labels.x) * outsets.x * sideDerivative;
  let forwardOutset = sign(labels.y) * outsets.y * forwardDerivative;
  let commonForwardMagnitude =
    saturate(dot(sideOutset, forwardOutset) /
             max(0.000001, dot(forwardOutset, forwardOutset)));

  return sideOutset + (1.0 - commonForwardMagnitude) * forwardOutset;
}
// LINT.ThenChange(../skia/common_internal/sksl_vertex_shader_helper_functions.h:calculate_antialiasing_and_position_outset)

// LINT.IfChange(target_antialiasing_pixel_outset)
fn targetAntialiasingPixelOutset(widthInPixels: f32) -> f32 {
  return mix(0.5, 0.707107, saturate(2.0 * (widthInPixels - 0.5)));
}

// Duplicate of the above function, but with a different name, so that we can
// use it in the fragment shader without causing a redefinition error.
fn targetAntialiasingPixelOutsetFrag(widthInPixels: f32) -> f32 {
  return mix(0.5, 0.707107, saturate(2.0 * (widthInPixels - 0.5)));
}
// LINT.ThenChange(../skia/common_internal/sksl_common_shader_helper_functions.h:target_antialiasing_pixel_outset_frag)

// LINT.IfChange(simulated_pixel_coverage)
fn simulatedPixelCoverage(pixelsPerDimension: vec2<f32>,
                          normalizedToEdgeLRFB: vec4<f32>,
                          outsetPixelsLRFB: vec4<f32>) -> f32 {
  let targetOutset = targetAntialiasingPixelOutsetFrag(pixelsPerDimension.x);
  let fromEdge = vec4<f32>(1.0) - normalizedToEdgeLRFB;
  let outset = min(outsetPixelsLRFB / max(fromEdge, vec4<f32>(0.000001)), vec4<f32>(targetOutset));
  let adjustedPixels = pixelsPerDimension + outset.xz + outset.yw;
  let pixelsToEdge = saturate((adjustedPixels.xxyy * normalizedToEdgeLRFB) / (2.0 * targetOutset));
  let isInterior = step(vec2<f32>(1.9999), normalizedToEdgeLRFB.xz + normalizedToEdgeLRFB.yw);
  let coverage = mix(
    max(
      pixelsToEdge.xz + pixelsToEdge.yw - vec2<f32>(1.0),
      vec2<f32>(0.0)
    ),
    vec2<f32>(1.0),
    isInterior
  );
  return coverage.x * coverage.y;
}
// LINT.ThenChange(../skia/common_internal/sksl_fragment_shader_helper_functions.h:simulated_pixel_coverage)

// Returns a vec4<f32> that represents each of the 4 bytes in the input f32, as
// values in [0, 255].
//
// Although Skia automatically converts a ubyte4 vertex attribute to a half4
// with values in [0, 1], and a goal of these WGSL shaders is to match the
// behavior of the Skia shaders, the Skia shaders need to convert the [0, 1]
// value back to [0, 255] before doing further math. We skip that step here as
// we are able to get the values in [0, 255] more directly, which saves some
// computation and the potential for floating point inaccuracies.
//
// While there is an f16 type in WGSL, it's not supported on all GPUs, which is
// why we don't return that even though it would have sufficient precision to
// represent the values.
fn ubyte4AsF32To4xF32In0To255(ubyte4AsF32: f32) -> vec4<f32> {
  let ubyte4AsU32 = bitcast<u32>(ubyte4AsF32);
  let ubyte4As4xU8 = unpack4xU8(ubyte4AsU32);
  return vec4<f32>(ubyte4As4xU8);
}

// LINT.IfChange(srgb_transfer_function)
// Encodes linear RGB channel values in [0, 1] using the IEC 61966-2-1 sRGB OETF
// (inverse of the EOTF defined by `kSrgbA`..`kSrgbG` in
// `../../color/color_space.cc`):
//   OETF(c) = 12.92 * c                     if c <= 0.0031308
//             1.055 * c^(1 / 2.4) - 0.055   if c >  0.0031308
// The linear toe avoids an infinite derivative at 0. `SRGB_LINEAR_THRESHOLD`
// (`kSrgbC * kSrgbD` ~= 0.04045 / 12.92) is the crossover between the linear
// segment (slope 12.92 = 1 / kSrgbC) and the power segment (scale 1.055 =
// 1 / kSrgbA, offset 0.055 = kSrgbB / kSrgbA, inverse gamma 1 / 2.4 =
// 1 / kSrgbG).
fn linearRgbToSrgb(rgb: vec3<f32>) -> vec3<f32> {
  const SRGB_LINEAR_THRESHOLD: f32 = 0.0031308;
  let clamped = clamp(rgb, vec3<f32>(0.0), vec3<f32>(1.0));
  let threshold = vec3<f32>(SRGB_LINEAR_THRESHOLD);
  // Clamp the pow() base away from zero so GLSL ES 3.00 drivers that lower
  // pow(x, y) via exp2(y * log2(x)) cannot produce NaN in the discarded lane.
  let safeBase = max(clamped, threshold);
  let low = clamped * 12.92;
  let high = 1.055 * pow(safeBase, vec3<f32>(1.0 / 2.4)) - 0.055;
  return select(high, low, clamped <= threshold);
}
// LINT.ThenChange(../../color/color_space.cc:srgb_gamma_encode)

fn encodePremulLinearToSrgb(premulLinear: vec4<f32>) -> vec4<f32> {
  if (premulLinear.a <= 0.0) {
    return vec4<f32>(0.0, 0.0, 0.0, 0.0);
  }
  let straight = premulLinear.rgb / premulLinear.a;
  return vec4<f32>(linearRgbToSrgb(straight) * premulLinear.a, premulLinear.a);
}

fn finalizeVertexOut(
    posIn: vec2<f32>,
    opacityShift: f32,
    sideDerivativeAndLabel: vec3<f32>,
    forwardDerivativeAndLabel: vec3<f32>,
    hclShift: vec3<f32>,
    surfaceUV: vec2<f32>,
    particleAnimationOffset: f32,
    aaEnabled: bool) -> VertexOut {
  var out: VertexOut;
  var pos = posIn;
  var pixelsPerDimension = vec2<f32>(0.0, 0.0);
  var normalizedToEdgeLRFB = vec4<f32>(0.0, 0.0, 0.0, 0.0);
  var outsetPixelsLRFB = vec4<f32>(0.0, 0.0, 0.0, 0.0);

  if (aaEnabled) {
    let objectToCanvasLinearComponent = mat2x2<f32>(
      uniforms.objectToCanvasLinear.xy,
      uniforms.objectToCanvasLinear.zw
    );

    pos += calculateAntialiasingAndPositionOutset(
      sideDerivativeAndLabel,
      forwardDerivativeAndLabel,
      objectToCanvasLinearComponent,
      &pixelsPerDimension,
      &normalizedToEdgeLRFB,
      &outsetPixelsLRFB
    );
  }

  out.aaPixelsPerDimension = pixelsPerDimension;
  out.particleAnimationOffset = particleAnimationOffset;
  out.unusedPadding = 0.0;
  out.aaNormalizedToEdgeLRFB = normalizedToEdgeLRFB;
  out.aaOutsetPixelsLRFB = outsetPixelsLRFB;

  out.positionInStrokeCoords = pos;
  out.surfaceUV = surfaceUV;
  out.position = uniforms.objectToNdcTransform * vec4<f32>(pos, 0.0, 1.0);

  out.color =
      applyHCLAndOpacityShift(hclShift, opacityShift, uniforms.colorOklab);

  return out;
}

// Vertex entry point for the WebGPU and Metal renderers (reads from the
// `vertices` storage buffer).
@vertex
fn vertexMainWebGpuAndMetal(@builtin(vertex_index) vertexID: u32) -> VertexOut {
  let isPackedVertexData = uniforms.vertexStride > 0;
  let aaEnabled =
      uniforms.sideDerivativeAndLabelOffset >= 0 &&
      uniforms.forwardDerivativeAndLabelOffset >= 0;
  let surfaceUvEnabled = uniforms.surfaceUvAndPaintAnimationOffsetOffset >= 0;
  let hclShiftEnabled = uniforms.hclShiftOffset >= 0;
  let stride = u32(abs(uniforms.vertexStride));
  let floatOffset = (vertexID * stride) / 4u;
  let positionAndOpacityShiftFloatOffset = uniforms.positionAndOpacityShiftOffset / 4u;

  var sideDerivativeAndLabelFloatOffset = 0xffffffffu;
  var forwardDerivativeAndLabelFloatOffset = 0xffffffffu;
  if (aaEnabled) {
    sideDerivativeAndLabelFloatOffset = u32(uniforms.sideDerivativeAndLabelOffset) / 4u;
    forwardDerivativeAndLabelFloatOffset = u32(uniforms.forwardDerivativeAndLabelOffset) / 4u;
  }

  var surfaceUvFloatOffset = 0xffffffffu;
  if (surfaceUvEnabled) {
    surfaceUvFloatOffset = u32(uniforms.surfaceUvAndPaintAnimationOffsetOffset) / 4u;
  }

  var hclShiftFloatOffset = 0xffffffffu;
  if (hclShiftEnabled) {
    hclShiftFloatOffset = u32(uniforms.hclShiftOffset) / 4u;
  }

  var pos = vec2<f32>(0.0, 0.0);
  var opacityShift = 0.0;
  var sideDerivativeAndLabel = vec3<f32>(0.0, 0.0, 0.0);
  var forwardDerivativeAndLabel = vec3<f32>(0.0, 0.0, 0.0);
  var hclShift = vec3<f32>(0.0, 0.0, 0.0);
  var surfaceUV = vec2<f32>(0.0, 0.0);
  var particleAnimationOffset = 0.0;

  if (isPackedVertexData) {
    let positionAndOpacityShift = unpackPositionAndOpacityShift(
      uniforms.positionUnpackingTransform,
      ubyte4AsF32To4xF32In0To255(vertices[floatOffset + positionAndOpacityShiftFloatOffset]));
    pos = positionAndOpacityShift.xy;
    opacityShift = positionAndOpacityShift.z;

    if (aaEnabled) {
      sideDerivativeAndLabel = unpackDerivativeAndLabel(
        uniforms.sideDerivativeUnpackingTransform,
        ubyte4AsF32To4xF32In0To255(vertices[floatOffset + sideDerivativeAndLabelFloatOffset]));
      forwardDerivativeAndLabel = unpackDerivativeAndLabel(
        uniforms.forwardDerivativeUnpackingTransform,
        ubyte4AsF32To4xF32In0To255(vertices[floatOffset + forwardDerivativeAndLabelFloatOffset]));
    }

    if (hclShiftEnabled) {
      hclShift = unpackHCLColorShift(
        ubyte4AsF32To4xF32In0To255(vertices[floatOffset + hclShiftFloatOffset]));
    }
    if (surfaceUvEnabled) {
      let surfaceUvAndPaintAnimationOffset = unpackSurfaceUvAndPaintAnimationOffset(
        ubyte4AsF32To4xF32In0To255(vertices[floatOffset + surfaceUvFloatOffset])
      );
      surfaceUV = surfaceUvAndPaintAnimationOffset.xy;
      particleAnimationOffset = surfaceUvAndPaintAnimationOffset.z;
    }
  } else {
    pos = vec2<f32>(
      vertices[floatOffset + positionAndOpacityShiftFloatOffset],
      vertices[floatOffset + positionAndOpacityShiftFloatOffset + 1u]
    );
    opacityShift = vertices[floatOffset + positionAndOpacityShiftFloatOffset + 2u];

    if (aaEnabled) {
      sideDerivativeAndLabel = vec3<f32>(
        vertices[floatOffset + sideDerivativeAndLabelFloatOffset],
        vertices[floatOffset + sideDerivativeAndLabelFloatOffset + 1u],
        vertices[floatOffset + sideDerivativeAndLabelFloatOffset + 2u]);
      forwardDerivativeAndLabel = vec3<f32>(
        vertices[floatOffset + forwardDerivativeAndLabelFloatOffset],
        vertices[floatOffset + forwardDerivativeAndLabelFloatOffset + 1u],
        vertices[floatOffset + forwardDerivativeAndLabelFloatOffset + 2u]);
    }
    if (surfaceUvEnabled) {
      surfaceUV = vec2<f32>(
        vertices[floatOffset + surfaceUvFloatOffset],
        vertices[floatOffset + surfaceUvFloatOffset + 1u]
      );
      particleAnimationOffset = vertices[floatOffset + surfaceUvFloatOffset + 2u];
    }

    if (hclShiftEnabled) {
      hclShift = vec3<f32>(
        vertices[floatOffset + hclShiftFloatOffset],
        vertices[floatOffset + hclShiftFloatOffset + 1u],
        vertices[floatOffset + hclShiftFloatOffset + 2u]);
    }
  }

  return finalizeVertexOut(
    pos,
    opacityShift,
    sideDerivativeAndLabel,
    forwardDerivativeAndLabel,
    hclShift,
    surfaceUV,
    particleAnimationOffset,
    aaEnabled
  );
}

// Vertex input layout for OpenGL ES 3.0+. Uses VAO vertex attributes rather
// than shader storage buffers (`var<storage, read> vertices`) because OpenGL ES
// 3.0 does not support SSBOs (and `GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS` has a
// spec minimum of 0 in OpenGL ES 3.1). Attributes are bound via VAOs at fixed
// locations 0..4: packed `kUByte4` attributes use `GL_UNSIGNED_BYTE` with
// `normalized = GL_FALSE` (delivering `[0, 255]` floats directly), and unpacked
// `kFloat3` attributes use `GL_FLOAT` with `size = 3`.
struct GlVertexIn {
  @location(0) positionAndOpacityShift: vec4<f32>,
  @location(1) hclShift: vec4<f32>,
  @location(2) sideDerivativeAndLabel: vec4<f32>,
  @location(3) forwardDerivativeAndLabel: vec4<f32>,
  @location(4) surfaceUvAndPaintAnimationOffset: vec4<f32>,
}

@vertex
fn vertexMainGl(in: GlVertexIn) -> VertexOut {
  let isPackedVertexData = uniforms.vertexStride > 0;
  let aaEnabled =
      uniforms.sideDerivativeAndLabelOffset >= 0 &&
      uniforms.forwardDerivativeAndLabelOffset >= 0;
  let surfaceUvEnabled = uniforms.surfaceUvAndPaintAnimationOffsetOffset >= 0;
  let hclShiftEnabled = uniforms.hclShiftOffset >= 0;

  var pos = vec2<f32>(0.0, 0.0);
  var opacityShift = 0.0;
  var sideDerivativeAndLabel = vec3<f32>(0.0, 0.0, 0.0);
  var forwardDerivativeAndLabel = vec3<f32>(0.0, 0.0, 0.0);
  var hclShift = vec3<f32>(0.0, 0.0, 0.0);
  var surfaceUV = vec2<f32>(0.0, 0.0);
  var particleAnimationOffset = 0.0;

  if (isPackedVertexData) {
    let positionAndOpacityShift = unpackPositionAndOpacityShift(
      uniforms.positionUnpackingTransform,
      in.positionAndOpacityShift);
    pos = positionAndOpacityShift.xy;
    opacityShift = positionAndOpacityShift.z;

    if (aaEnabled) {
      sideDerivativeAndLabel = unpackDerivativeAndLabel(
        uniforms.sideDerivativeUnpackingTransform,
        in.sideDerivativeAndLabel);
      forwardDerivativeAndLabel = unpackDerivativeAndLabel(
        uniforms.forwardDerivativeUnpackingTransform,
        in.forwardDerivativeAndLabel);
    }

    if (hclShiftEnabled) {
      hclShift = unpackHCLColorShift(in.hclShift);
    }
    if (surfaceUvEnabled) {
      let surfaceUvAndPaintAnimationOffset =
        unpackSurfaceUvAndPaintAnimationOffset(
          in.surfaceUvAndPaintAnimationOffset);
      surfaceUV = surfaceUvAndPaintAnimationOffset.xy;
      particleAnimationOffset = surfaceUvAndPaintAnimationOffset.z;
    }
  } else {
    pos = in.positionAndOpacityShift.xy;
    opacityShift = in.positionAndOpacityShift.z;

    if (aaEnabled) {
      sideDerivativeAndLabel = in.sideDerivativeAndLabel.xyz;
      forwardDerivativeAndLabel = in.forwardDerivativeAndLabel.xyz;
    }
    if (surfaceUvEnabled) {
      surfaceUV = in.surfaceUvAndPaintAnimationOffset.xy;
      particleAnimationOffset = in.surfaceUvAndPaintAnimationOffset.z;
    }
    if (hclShiftEnabled) {
      hclShift = in.hclShift.xyz;
    }
  }

  return finalizeVertexOut(
    pos,
    opacityShift,
    sideDerivativeAndLabel,
    forwardDerivativeAndLabel,
    hclShift,
    surfaceUV,
    particleAnimationOffset,
    aaEnabled
  );
}

// Shared fragment entry point used by the WebGPU, Metal, and OpenGL renderers.
@fragment
fn fragmentMain(in: VertexOut) -> @location(0) vec4<f32> {
  let aaEnabled =
      uniforms.sideDerivativeAndLabelOffset >= 0 &&
      uniforms.forwardDerivativeAndLabelOffset >= 0;

  let straightColor = convertOklabToLinearSrgb(in.color);
  var alpha = straightColor.a;
  if (aaEnabled) {
    alpha *= simulatedPixelCoverage(in.aaPixelsPerDimension,
                                    in.aaNormalizedToEdgeLRFB,
                                    in.aaOutsetPixelsLRFB);
  }

  if (uniforms.textureLayerCount == 0u) {
    if (uniforms.encodeOutputAsSrgb != 0u) {
      let encoded = vec4<f32>(linearRgbToSrgb(straightColor.rgb) * alpha, alpha);
      // WGSL requires `textureSample()` (called in the textured loop below) to
      // execute in uniform control flow so implicit screen-space derivatives
      // stay valid across 2x2 pixel quads. Because `alpha` varies per fragment,
      // writing `if (alpha <= 0.0) { return ...; }` causes WGSL static
      // uniformity analysis to reject the `textureSample()` calls below, even
      // though this `textureLayerCount == 0u` block returns on all paths. The
      // other early `return` immediately below is accepted because it is only
      // gated on the uniform `textureLayerCount` and `encodeOutputAsSrgb`
      // fields (and `encodePremulLinearToSrgb()` runs after all sampling).
      // `select()` avoids branching on `alpha` for control flow.
      return select(vec4<f32>(0.0, 0.0, 0.0, 0.0), encoded, alpha > 0.0);
    }
    return vec4<f32>(straightColor.rgb * alpha, alpha);
  }
  let color = vec4<f32>(straightColor.rgb * alpha, alpha);

  var blendedTexColor: vec4<f32>;
  for (var layerIndex = 0u; layerIndex < uniforms.textureLayerCount; layerIndex++) {
    let layer = uniforms.layers[layerIndex];
    var normalizedTextureCoords: vec2<f32>;
    switch(layer.mappingMode) {
      case TEXTURE_MAPPING_MODE_TILING: {
        var texturePositionStrokeCoordsOffset: vec2<f32>;
        switch (layer.tilingOrigin) {
          case TEXTURE_ORIGIN_STROKE_SPACE_ORIGIN: {
            texturePositionStrokeCoordsOffset = vec2<f32>(0.0, 0.0);
          }
          case TEXTURE_ORIGIN_FIRST_STROKE_INPUT: {
            texturePositionStrokeCoordsOffset = -uniforms.firstInputPos;
          }
          case TEXTURE_ORIGIN_LAST_STROKE_INPUT: {
            texturePositionStrokeCoordsOffset = -uniforms.lastInputPos;
          }
          default: {
            texturePositionStrokeCoordsOffset = vec2<f32>(0.0, 0.0);
          }
        }
        var sizeUnitScale: f32;
        switch (layer.tilingSizeUnit) {
          case TEXTURE_SIZE_UNIT_BRUSH_SIZE: {
            sizeUnitScale = uniforms.brushSize;
          }
          case TEXTURE_SIZE_UNIT_STROKE_COORDINATES: {
            sizeUnitScale = 1.0;
          }
          default: {
            sizeUnitScale = 1.0;
          }
        }
        // Invert the UV -> stroke transform:
        //   T(origin) * S(scale) * T(pivot) * R(rotation) * T(-pivot) * T(offset)
        // to map stroke coordinates to normalized texture UV coordinates:
        //   T(-offset) * T(pivot) * R(-rotation) * T(-pivot) * S(1 / scale) * T(-origin)
        let scale = layer.tilingSize * sizeUnitScale;
        let s = sin(layer.tilingRotation);
        let c = cos(layer.tilingRotation);
        // Column-major mat2x2(c, -s, s, c) applies R(-rotation).
        let rotationMat = mat2x2(c, -s, s, c);
        let scaledCoords =
          (in.positionInStrokeCoords + texturePositionStrokeCoordsOffset) /
          scale;
        let pivot = vec2<f32>(0.5, 0.5);
        normalizedTextureCoords =
          rotationMat * (scaledCoords - pivot) + pivot - layer.tilingOffset;
      }
      case TEXTURE_MAPPING_MODE_STAMPING: {
        normalizedTextureCoords = calculateStampingTextureUv(
          in.surfaceUV,
          in.particleAnimationOffset,
          uniforms.paintAnimationProgress,
          layer.stampingAnimationFrames,
          layer.stampingAnimationRows,
          layer.stampingAnimationColumns,
          layer.stampingAnimationRepeatMode
        );
      }
      default: {
        normalizedTextureCoords = vec2<f32>(0.0, 0.0);
      }
    }

    var texColor: vec4<f32>;
    switch (layerIndex) {
      case 0u: {
        texColor = textureSample(texture0, sampler0, normalizedTextureCoords);
      }
      case 1u: {
        texColor = textureSample(texture1, sampler1, normalizedTextureCoords);
      }
      case 2u: {
        texColor = textureSample(texture2, sampler2, normalizedTextureCoords);
      }
      case 3u: {
        texColor = textureSample(texture3, sampler3, normalizedTextureCoords);
      }
      default: {
        texColor = vec4<f32>(0.0, 0.0, 0.0, 0.0);
      }
    }

    if (layerIndex == 0u) {
      blendedTexColor = texColor;
    } else {
      blendedTexColor = blend(
        blendedTexColor,
        texColor,
        uniforms.layers[layerIndex - 1u].blendMode
      );
    }
  }

  let result = blend(
    blendedTexColor,
    color,
    uniforms.layers[uniforms.textureLayerCount - 1u].blendMode
  );
  if (uniforms.encodeOutputAsSrgb != 0u) {
    return encodePremulLinearToSrgb(result);
  }
  return result;
}

// Full-screen triangle vertex and fragment entry points used only by the WebGPU
// renderer to clear the stencil buffer mid-render-pass before
// `SelfOverlap::kDiscard` coats. WebGPU only supports `LoadOp::Clear` at the
// start of a render pass and bakes depth/stencil state and color write masks
// into the immutable `RenderPipeline` (unlike Metal, which swaps
// `MTLDepthStencilState` dynamically on the command encoder and reuses its main
// stroke pipeline), so WebGPU uses a dedicated stencil-clear pipeline with
// these minimal entry points.
@vertex
fn clearVertexMainWebGpu(
  @builtin(vertex_index) vertexIndex: u32
) -> @builtin(position) vec4<f32> {
  let pos = array<vec2<f32>, 3>(
    vec2<f32>(-1.0, -1.0),
    vec2<f32>(3.0, -1.0),
    vec2<f32>(-1.0, 3.0)
  );
  return vec4<f32>(pos[vertexIndex], 0.0, 1.0);
}

@fragment
fn clearFragmentMainWebGpu() {}

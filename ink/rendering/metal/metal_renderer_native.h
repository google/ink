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

#ifndef INK_RENDERING_METAL_METAL_RENDERER_NATIVE_H_
#define INK_RENDERING_METAL_METAL_RENDERER_NATIVE_H_

// C-compatible library header for Kotlin-native bindings.

#include <stdint.h>

#include "ink/jni/internal/status_native.h"

#ifdef __cplusplus
extern "C" {
#endif

// Callback used to retrieve textures for given texture ID strings.
// `pass_through` is the opaque `texture_store_pass_through` pointer supplied to
// `MetalRendererNative_create`. Returns a nullable +1 retained (e.g., via
// `CFBridgingRetain`) raw pointer to a `UIImage`; ownership of a non-null
// returned pointer is transferred to the caller, which releases it.
typedef void* (*MetalRendererNativeTextureForIdFn)(void* pass_through,
                                                   const char* texture_id);

// Creates a heap-allocated `ink::rendering::MetalRenderer`, returning a raw
// pointer to it. `device` is a pointer to a MTLDevice to use for rendering.
// `color_pixel_format` and `stencil_pixel_format` are the `MTLPixelFormat` of
// the color and stencil textures to render to. `sample_count` is the number of
// samples per pixel for MSAA. If -1, shader-based antialiasing will be used
// instead.
//
// `texture_store_pass_through` is an opaque caller-owned pointer (for example,
// a Kotlin/Native `StableRef`) forwarded to `texture_for_id_callback` during
// draw calls. If `texture_for_id_callback` is non-null, it must remain valid
// until `MetalRendererNative_free` completes (or until this call fails).
int64_t MetalRendererNative_create(
    void* device, uint64_t color_pixel_format, uint64_t stencil_pixel_format,
    int sample_count, void* texture_store_pass_through,
    MetalRendererNativeTextureForIdFn texture_for_id_callback,
    StatusNativeThrowFromStatusFn throw_from_status_callback);

// Draws an in-progress stroke using the given render encoder. `render_encoder`
// is a pointer to a MTLRenderCommandEncoder. `in_progress_stroke_native_ptr` is
// a raw pointer to a native `ink::InProgressStroke`. `texture_width` and
// `texture_height` are the width and height of the texture the render encoder
// is drawing to, used to compute the projection transform, since the texture
// size can't be read from the render encoder. The remaining parameters are the
// elements of the stroke-to-screen affine transform (used to populate the
// object-to-canvas transform matrix in the Metal renderer) and the state of the
// animation clock in milliseconds.
void MetalRendererNative_drawInProgressStroke(
    int64_t native_ptr, void* render_encoder,
    int64_t in_progress_stroke_native_ptr, double texture_width,
    double texture_height, float stroke_to_screen_transform_m00,
    float stroke_to_screen_transform_m10, float stroke_to_screen_transform_m20,
    float stroke_to_screen_transform_m01, float stroke_to_screen_transform_m11,
    float stroke_to_screen_transform_m21, int64_t animator_clock_state_millis);

// Draws a completed stroke using the given render encoder. `render_encoder`
// is a pointer to a MTLRenderCommandEncoder. `stroke_native_ptr` is a raw
// pointer to a native `ink::Stroke`. The remaining parameters are the same as
// for `MetalRendererNative_drawInProgressStroke`.
void MetalRendererNative_drawStroke(
    int64_t native_ptr, void* render_encoder, int64_t stroke_native_ptr,
    double texture_width, double texture_height,
    float stroke_to_screen_transform_m00, float stroke_to_screen_transform_m10,
    float stroke_to_screen_transform_m20, float stroke_to_screen_transform_m01,
    float stroke_to_screen_transform_m11, float stroke_to_screen_transform_m21,
    int64_t animator_clock_state_millis);

// Deletes the heap-allocated `ink::rendering::MetalRenderer`.
void MetalRendererNative_free(int64_t native_ptr);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // INK_RENDERING_METAL_METAL_RENDERER_NATIVE_H_

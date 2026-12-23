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

#import "ink/rendering/metal/metal_renderer_objc_helper.h"

#import <CoreFoundation/CFBase.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreImage/CIImage.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <UIKit/UIKit.h>

#include <cstddef>
#include <cstdint>
#import <functional>
#include <limits>
#include <memory>
#include <vector>

#include "absl/base/nullability.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/types/span.h"
#include "ink/brush/brush_paint.h"
#include "ink/geometry/mesh.h"
#include "ink/rendering/common/srgb_texture_helpers.h"
#import "ink/rendering/metal/INKTextureImageSource.h"
#include "ink/rendering/metal/embedded_shaders.h"

__attribute__((objc_subclassing_restricted))
@interface INKMeshBuffers : NSObject

@property(nonatomic, readonly, nonnull) id<MTLBuffer> vertexBuffer;
@property(nonatomic, readonly, nonnull) id<MTLBuffer> indexBuffer;

- (instancetype)initWithVertexBuffer:(id<MTLBuffer>)vertexBuffer
                         indexBuffer:(id<MTLBuffer>)indexBuffer NS_DESIGNATED_INITIALIZER;

- (instancetype)init NS_UNAVAILABLE;

@end

@implementation INKMeshBuffers

- (instancetype)initWithVertexBuffer:(id<MTLBuffer>)vertexBuffer
                         indexBuffer:(id<MTLBuffer>)indexBuffer {
  self = [super init];
  if (self) {
    _vertexBuffer = vertexBuffer;
    _indexBuffer = indexBuffer;
  }
  return self;
}

@end

__attribute__((objc_subclassing_restricted))
@interface KotlinTextureStoreWrapper : NSObject<INKTextureImageSource>

// Initializes the wrapper with a callback function that retrieves textures from Kotlin, forwarding
// `passThrough` on each invocation.
//
// @param passThrough Opaque caller-owned context pointer forwarded to `textureForIdCallback`.
// @param textureForIdCallback The callback function to retrieve textures. Must return a nullable
//   +1 retained raw pointer to a `UIImage`; ownership of a non-null result is transferred to this
//   wrapper.
// @return The initialized wrapper.
- (instancetype)initWithPassThrough:(void* absl_nullable)passThrough
               textureForIdCallback:(void* absl_nullable (*absl_nonnull)(void* absl_nullable,
                                                                         const char* absl_nonnull))
                                        textureForIdCallback NS_DESIGNATED_INITIALIZER;

- (instancetype)init NS_UNAVAILABLE;

@end

@implementation KotlinTextureStoreWrapper {
  void* absl_nullable _passThrough;
  void* absl_nullable (*absl_nonnull _textureForIdCallback)(void* absl_nullable,
                                                            const char* absl_nonnull);
}

- (instancetype)initWithPassThrough:(void* absl_nullable)passThrough
               textureForIdCallback:(void* absl_nullable (*absl_nonnull)(void* absl_nullable,
                                                                         const char* absl_nonnull))
                                        textureForIdCallback {
  self = [super init];
  if (self) {
    _passThrough = passThrough;
    _textureForIdCallback = textureForIdCallback;
  }
  return self;
}

- (UIImage*)textureForID:(NSString*)textureId {
  if (_textureForIdCallback == nullptr) return nullptr;
  const char* c_texture_id = [textureId UTF8String];
  if (c_texture_id == nullptr) return nil;
  return (__bridge_transfer UIImage*)(*_textureForIdCallback)(_passThrough, c_texture_id);
}

@end

// Objective-C class holding Metal rendering pipeline state objects by value.
__attribute__((objc_subclassing_restricted))
@interface INKMetalRendererState : NSObject

@property(nonatomic, readonly, nonnull) id<MTLDevice> device;
@property(nonatomic, readonly, nonnull) id<MTLRenderPipelineState> pipelineState;
@property(nonatomic, readonly, nonnull) id<MTLDepthStencilState> discardSelfOverlapStencilState;
@property(nonatomic, readonly, nonnull) id<MTLDepthStencilState> clearStencilBufferStencilState;
@property(nonatomic, readonly, nonnull) id<MTLDepthStencilState> noOpStencilState;
@property(nonatomic, readonly, nullable) id<INKTextureImageSource> textureBitmapStore;
@property(nonatomic, readonly, nonnull)
    NSMutableDictionary<NSString*, id<MTLTexture>>* textureCache;
@property(nonatomic, readonly, nonnull)
    NSMutableArray<NSMutableArray<id<MTLSamplerState>>*>* samplerCache;
@property(nonatomic, readwrite, nullable) CIContext* ciContext;

- (instancetype)init NS_UNAVAILABLE;

- (nullable instancetype)
                    initWithDevice:(nonnull id<MTLDevice>)device
                     pipelineState:(nonnull id<MTLRenderPipelineState>)pipelineState
    discardSelfOverlapStencilState:(nullable id<MTLDepthStencilState>)discardSelfOverlapStencilState
    clearStencilBufferStencilState:(nullable id<MTLDepthStencilState>)clearStencilBufferStencilState
                  noOpStencilState:(nullable id<MTLDepthStencilState>)noOpStencilState
                textureBitmapStore:(nullable id<INKTextureImageSource>)textureBitmapStore
    NS_DESIGNATED_INITIALIZER;

@end

@implementation INKMetalRendererState

- (nullable instancetype)
                    initWithDevice:(nonnull id<MTLDevice>)device
                     pipelineState:(nonnull id<MTLRenderPipelineState>)pipelineState
    discardSelfOverlapStencilState:(nullable id<MTLDepthStencilState>)discardSelfOverlapStencilState
    clearStencilBufferStencilState:(nullable id<MTLDepthStencilState>)clearStencilBufferStencilState
                  noOpStencilState:(nullable id<MTLDepthStencilState>)noOpStencilState
                textureBitmapStore:(nullable id<INKTextureImageSource>)textureBitmapStore {
  self = [super init];
  if (self) {
    _device = device;
    _pipelineState = pipelineState;
    _discardSelfOverlapStencilState = discardSelfOverlapStencilState;
    _clearStencilBufferStencilState = clearStencilBufferStencilState;
    _noOpStencilState = noOpStencilState;
    _textureBitmapStore = textureBitmapStore;
    _textureCache = [[NSMutableDictionary<NSString*, id<MTLTexture>> alloc] init];
    _samplerCache =
        [[NSMutableArray<NSMutableArray<id<MTLSamplerState>>*> alloc] initWithCapacity:3];
    for (int i = 0; i < 3; ++i) {
      NSMutableArray<id<MTLSamplerState>>* row =
          [[NSMutableArray<id<MTLSamplerState>> alloc] initWithCapacity:3];
      for (int j = 0; j < 3; ++j) {
        [row addObject:(id<MTLSamplerState>)[NSNull null]];
      }
      [_samplerCache addObject:row];
    }
  }
  return self;
}

@end

namespace ink::rendering::metal_objc {

namespace {

MTLSamplerAddressMode TextureWrapToMTLSamplerAddressMode(BrushPaint::TextureWrap wrap) {
  switch (wrap) {
    case BrushPaint::TextureWrap::kRepeat:
      return MTLSamplerAddressModeRepeat;
    case BrushPaint::TextureWrap::kMirror:
      return MTLSamplerAddressModeMirrorRepeat;
    case BrushPaint::TextureWrap::kClamp:
      return MTLSamplerAddressModeClampToEdge;
    default:
      return MTLSamplerAddressModeRepeat;
  }
}

absl::StatusOr<id<MTLFunction>> LoadShaderFunction(id<MTLDevice> device,
                                                   absl::Span<const uint8_t> shader_bytes,
                                                   NSString* function_name) {
  dispatch_data_t shader_data = dispatch_data_create(shader_bytes.data(), shader_bytes.size(),
                                                     /*queue=*/nullptr,
                                                     /*destructor=*/nullptr);
  NSError* error = nil;
  id<MTLLibrary> library = [device newLibraryWithData:shader_data error:&error];
  if (library == nil) {
    return absl::InternalError(absl::StrCat(
        "Failed to create Metal shader library for ", function_name.UTF8String,
        error != nil ? ": " : "", error != nil ? error.localizedDescription.UTF8String : ""));
  }
  id<MTLFunction> function = [library newFunctionWithName:function_name];
  if (function == nil) {
    return absl::InternalError(
        absl::StrCat("Failed to load Metal shader function ", function_name.UTF8String));
  }
  return function;
}

absl::StatusOr<std::unique_ptr<void, std::function<void(void*)>>> CreateINKMetalRendererState(
    id<MTLDevice> device, MTLPixelFormat color_pixel_format, MTLPixelFormat stencil_pixel_format,
    std::optional<int> sample_count, id<INKTextureImageSource> texture_bitmap_store) {
  if (!device) {
    return absl::InvalidArgumentError("Device cannot be nil");
  }

  ABSL_ASSIGN_OR_RETURN(
      id<MTLFunction> vertex_function,
      LoadShaderFunction(device, kCompiledMetalVertexShaderBytes, @"vertexMainWebGpuAndMetal"));
  ABSL_ASSIGN_OR_RETURN(
      id<MTLFunction> fragment_function,
      LoadShaderFunction(device, kCompiledMetalFragmentShaderBytes, @"fragmentMain"));

  MTLRenderPipelineDescriptor* pipeline_descriptor = [[MTLRenderPipelineDescriptor alloc] init];
  pipeline_descriptor.vertexFunction = vertex_function;
  pipeline_descriptor.fragmentFunction = fragment_function;
  pipeline_descriptor.colorAttachments[0].pixelFormat = color_pixel_format;

  // These blending settings are appropriate for colors with pre-multiplied alpha, which are
  // output by the shaders.
  pipeline_descriptor.colorAttachments[0].blendingEnabled = YES;
  pipeline_descriptor.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorOne;
  pipeline_descriptor.colorAttachments[0].destinationRGBBlendFactor =
      MTLBlendFactorOneMinusSourceAlpha;
  pipeline_descriptor.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorOne;
  pipeline_descriptor.colorAttachments[0].destinationAlphaBlendFactor =
      MTLBlendFactorOneMinusSourceAlpha;
  pipeline_descriptor.stencilAttachmentPixelFormat = stencil_pixel_format;
  if (sample_count.has_value()) {
    pipeline_descriptor.rasterSampleCount = sample_count.value();
  }

  NSError* error = nil;
  id<MTLRenderPipelineState> pipeline_state =
      [device newRenderPipelineStateWithDescriptor:pipeline_descriptor error:&error];
  if (!pipeline_state) {
    return absl::InternalError(error ? error.localizedDescription.UTF8String
                                     : "Failed to create render pipeline state");
  }

  // Discard self-overlapping areas of a stroke by incrementing the stencil buffer for each
  // fragment, and discarding any fragment where the stencil buffer is greater than the
  // reference value of 0.
  MTLStencilDescriptor* stencil_pass = [[MTLStencilDescriptor alloc] init];
  stencil_pass.stencilCompareFunction = MTLCompareFunctionEqual;
  stencil_pass.stencilFailureOperation = MTLStencilOperationKeep;
  stencil_pass.depthFailureOperation = MTLStencilOperationKeep;
  stencil_pass.depthStencilPassOperation = MTLStencilOperationIncrementClamp;

  MTLDepthStencilDescriptor* discard_descriptor = [[MTLDepthStencilDescriptor alloc] init];
  discard_descriptor.frontFaceStencil = stencil_pass;
  discard_descriptor.backFaceStencil = stencil_pass;
  id<MTLDepthStencilState> discard_self_overlap_stencil_state =
      [device newDepthStencilStateWithDescriptor:discard_descriptor];

  // Clear the stencil buffer by replacing the stencil value with the reference value of 0 for
  // all fragments. This must be used with a mesh that covers the entire viewport.
  MTLStencilDescriptor* clear_pass = [[MTLStencilDescriptor alloc] init];
  clear_pass.stencilCompareFunction = MTLCompareFunctionAlways;
  clear_pass.stencilFailureOperation = MTLStencilOperationZero;
  clear_pass.depthFailureOperation = MTLStencilOperationZero;
  clear_pass.depthStencilPassOperation = MTLStencilOperationZero;

  MTLDepthStencilDescriptor* clear_descriptor = [[MTLDepthStencilDescriptor alloc] init];
  clear_descriptor.frontFaceStencil = clear_pass;
  clear_descriptor.backFaceStencil = clear_pass;
  id<MTLDepthStencilState> clear_stencil_buffer_stencil_state =
      [device newDepthStencilStateWithDescriptor:clear_descriptor];

  MTLDepthStencilDescriptor* no_op_descriptor = [[MTLDepthStencilDescriptor alloc] init];
  id<MTLDepthStencilState> no_op_stencil_state =
      [device newDepthStencilStateWithDescriptor:no_op_descriptor];

  INKMetalRendererState* renderer_state =
      [[INKMetalRendererState alloc] initWithDevice:device
                                      pipelineState:pipeline_state
                     discardSelfOverlapStencilState:discard_self_overlap_stencil_state
                     clearStencilBufferStencilState:clear_stencil_buffer_stencil_state
                                   noOpStencilState:no_op_stencil_state
                                 textureBitmapStore:texture_bitmap_store];

  return std::unique_ptr<void, std::function<void(void*)>>((__bridge_retained void*)renderer_state,
                                                           &CFRelease);
}

absl_nullable std::shared_ptr<void> CreateINKMeshBuffers(INKMetalRendererState* state,
                                                         const void* vertex_data,
                                                         size_t vertex_data_bytes,
                                                         const void* index_data,
                                                         size_t index_data_bytes) {
  id<MTLBuffer> vertex_buffer = [state.device newBufferWithBytes:vertex_data
                                                          length:vertex_data_bytes
                                                         options:MTLResourceStorageModeShared];
  id<MTLBuffer> index_buffer = [state.device newBufferWithBytes:index_data
                                                         length:index_data_bytes
                                                        options:MTLResourceStorageModeShared];
  if (!vertex_buffer || !index_buffer) {
    return nullptr;
  }
  INKMeshBuffers* buffers = [[INKMeshBuffers alloc] initWithVertexBuffer:vertex_buffer
                                                             indexBuffer:index_buffer];
  return std::shared_ptr<void>((__bridge_retained void*)buffers, &CFRelease);
}

void SetRenderPipelineState(id<MTLRenderCommandEncoder> render_encoder,
                            INKMetalRendererState* renderer_state) {
  [render_encoder setRenderPipelineState:renderer_state.pipelineState];
}

void SetDepthStencilState(id<MTLRenderCommandEncoder> render_encoder,
                          id<MTLDepthStencilState> depth_stencil_state) {
  [render_encoder setDepthStencilState:depth_stencil_state];
  [render_encoder setStencilReferenceValue:0];
}

void SetClearStencilBufferStencilState(id<MTLRenderCommandEncoder> render_encoder,
                                       INKMetalRendererState* renderer_state) {
  SetDepthStencilState(render_encoder, renderer_state.clearStencilBufferStencilState);
}

void SetDiscardSelfOverlapStencilState(id<MTLRenderCommandEncoder> render_encoder,
                                       INKMetalRendererState* renderer_state) {
  SetDepthStencilState(render_encoder, renderer_state.discardSelfOverlapStencilState);
}

void SetNoOpStencilState(id<MTLRenderCommandEncoder> render_encoder,
                         INKMetalRendererState* renderer_state) {
  SetDepthStencilState(render_encoder, renderer_state.noOpStencilState);
}

void SetFragmentTextureAndSampler(id<MTLRenderCommandEncoder> render_encoder,
                                  id<MTLTexture> texture, id<MTLSamplerState> sampler,
                                  uint32_t index) {
  [render_encoder setFragmentTexture:texture atIndex:index];
  [render_encoder setFragmentSamplerState:sampler atIndex:index];
}

void DrawIndexedTriangles(id<MTLRenderCommandEncoder> render_encoder, const void* uniforms_data,
                          size_t uniforms_data_bytes, uint32_t triangle_count, size_t index_stride,
                          INKMeshBuffers* absl_nullable mesh_buffers) {
  if (!render_encoder || !uniforms_data || triangle_count == 0 || !mesh_buffers) {
    return;
  }

  // Provide the same uniforms data to the vertex and fragment shaders.
  [render_encoder setVertexBytes:uniforms_data length:uniforms_data_bytes atIndex:0];
  [render_encoder setFragmentBytes:uniforms_data length:uniforms_data_bytes atIndex:0];

  MTLIndexType index_type = (index_stride == 2) ? MTLIndexTypeUInt16 : MTLIndexTypeUInt32;
  [render_encoder setVertexBuffer:mesh_buffers.vertexBuffer offset:0 atIndex:1];
  [render_encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                             indexCount:triangle_count * 3
                              indexType:index_type
                            indexBuffer:mesh_buffers.indexBuffer
                      indexBufferOffset:0];
}

id<MTLTexture> CreateMTLTextureFromCGImage(id<MTLDevice> device, CGImageRef cg_image) {
  size_t width = CGImageGetWidth(cg_image);
  size_t height = CGImageGetHeight(cg_image);
  if (width == 0 || height == 0) {
    return nil;
  }
  constexpr size_t kChannelsPerPixel = 4;
  constexpr size_t kBytesPerLinearPixel = kChannelsPerPixel * sizeof(float);
  if (width > std::numeric_limits<size_t>::max() / kBytesPerLinearPixel ||
      height > std::numeric_limits<size_t>::max() / (width * kBytesPerLinearPixel)) {
    return nil;
  }

  // Draw into a 32-bit float linear sRGB premultiplied bitmap context so
  // CoreGraphics decodes sRGB, wide-gamut, and indexed sources and
  // premultiplies RGB by alpha in linear light (matching `StrokeShader.wgsl`
  // and `OpenGlRenderer`). Not using `MTKTextureLoader` because it
  // premultiplies straight-alpha sRGB PNGs in gamma-encoded sRGB, darkening
  // semi-transparent texels once hardware sRGB sampling decodes them (e.g.,
  // 128/255 -> 0.216 instead of 0.502).
  std::unique_ptr<CGColorSpace, decltype(&CGColorSpaceRelease)> linear_color_space(
      CGColorSpaceCreateWithName(kCGColorSpaceLinearSRGB), &CGColorSpaceRelease);
  if (!linear_color_space) {
    return nil;
  }

  std::vector<float> linear_rgba(width * height * kChannelsPerPixel, 0.0f);
  uint32_t bitmap_info = static_cast<uint32_t>(kCGImageAlphaPremultipliedLast) |
                         static_cast<uint32_t>(kCGBitmapFloatComponents) |
                         static_cast<uint32_t>(kCGBitmapByteOrder32Host);
  std::unique_ptr<CGContext, decltype(&CGContextRelease)> context(
      CGBitmapContextCreate(linear_rgba.data(), width, height, /*bitsPerComponent=*/32,
                            /*bytesPerRow=*/width * kBytesPerLinearPixel, linear_color_space.get(),
                            bitmap_info),
      &CGContextRelease);
  if (!context) {
    return nil;
  }
  CGContextSetBlendMode(context.get(), kCGBlendModeCopy);
  CGContextDrawImage(context.get(),
                     CGRectMake(0, 0, static_cast<CGFloat>(width), static_cast<CGFloat>(height)),
                     cg_image);

  std::vector<uint8_t> srgb_rgba8 = EncodePremultipliedLinearRgbaToSrgbRgba8(linear_rgba);

  MTLTextureDescriptor* descriptor =
      [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm_sRGB
                                                         width:width
                                                        height:height
                                                     mipmapped:NO];
  descriptor.usage = MTLTextureUsageShaderRead;
  descriptor.storageMode = MTLStorageModeShared;
  id<MTLTexture> texture = [device newTextureWithDescriptor:descriptor];
  if (!texture) {
    return nil;
  }
  [texture replaceRegion:MTLRegionMake2D(0, 0, width, height)
             mipmapLevel:0
               withBytes:srgb_rgba8.data()
             bytesPerRow:width * kChannelsPerPixel];
  return texture;
}

id<MTLTexture> GetOrLoadMTLTexture(INKMetalRendererState* state, const char* client_texture_id) {
  if (!client_texture_id) return nullptr;
  id<INKTextureImageSource> texture_bitmap_store = state.textureBitmapStore;
  if (!texture_bitmap_store) return nullptr;

  NSMutableDictionary<NSString*, id<MTLTexture>>* texture_cache = state.textureCache;

  NSString* ns_texture_id = [NSString stringWithUTF8String:client_texture_id];
  if (ns_texture_id == nil) return nil;
  id<MTLTexture> texture = texture_cache[ns_texture_id];
  if (!texture && texture_bitmap_store) {
    UIImage* ui_image = [texture_bitmap_store textureForID:ns_texture_id];
    bool owns_cg_image = false;
    CGImageRef cg_image = ui_image.CGImage ?: ui_image.CIImage.CGImage;
    if (!cg_image && ui_image.CIImage) {
      if (!state.ciContext) {
        state.ciContext = [CIContext contextWithOptions:nil];
      }
      std::unique_ptr<CGColorSpace, decltype(&CGColorSpaceRelease)> color_space(
          CGColorSpaceCreateWithName(kCGColorSpaceLinearSRGB), &CGColorSpaceRelease);
      if (color_space) {
        cg_image = [state.ciContext createCGImage:ui_image.CIImage
                                         fromRect:[ui_image.CIImage extent]
                                           format:kCIFormatRGBAf
                                       colorSpace:color_space.get()];
        owns_cg_image = (cg_image != nil);
      }
    }
    if (cg_image) {
      texture = CreateMTLTextureFromCGImage(state.device, cg_image);
      if (owns_cg_image) {
        CGImageRelease(cg_image);
      }
      if (texture) {
        texture_cache[ns_texture_id] = texture;
      }
    }
  }
  return texture;
}

id<MTLSamplerState> GetOrCreateMTLSamplerState(INKMetalRendererState* state,
                                               BrushPaint::TextureWrap wrap_x,
                                               BrushPaint::TextureWrap wrap_y) {
  if (!state || !state.samplerCache) return nullptr;

  int x_idx = static_cast<int>(wrap_x);
  int y_idx = static_cast<int>(wrap_y);
  if (x_idx < 0 || x_idx >= 3 || y_idx < 0 || y_idx >= 3) {
    return nullptr;
  }

  NSMutableArray<id<MTLSamplerState>>* row = state.samplerCache[x_idx];
  id existing = row[y_idx];
  if (existing != [NSNull null] && existing != nil) {
    return existing;
  }

  MTLSamplerDescriptor* descriptor = [[MTLSamplerDescriptor alloc] init];
  descriptor.sAddressMode = TextureWrapToMTLSamplerAddressMode(wrap_x);
  descriptor.tAddressMode = TextureWrapToMTLSamplerAddressMode(wrap_y);
  descriptor.minFilter = MTLSamplerMinMagFilterLinear;
  descriptor.magFilter = MTLSamplerMinMagFilterLinear;
  descriptor.mipFilter = MTLSamplerMipFilterNotMipmapped;

  id<MTLSamplerState> sampler = [state.device newSamplerStateWithDescriptor:descriptor];
  if (sampler != nil) {
    row[y_idx] = sampler;
  }
  return sampler;
}

bool SupportsSelfOverlapDiscard(INKMetalRendererState* state) {
  return state.discardSelfOverlapStencilState != nil && state.clearStencilBufferStencilState != nil;
}

bool SupportsTextureLookup(INKMetalRendererState* state) { return state.textureBitmapStore != nil; }

}  // namespace

absl::StatusOr<std::unique_ptr<void, std::function<void(void* absl_nonnull)>>>
CreateINKMetalRendererState(void* absl_nonnull device_ptr, uint64_t color_pixel_format_val,
                            uint64_t stencil_pixel_format_val, std::optional<int> sample_count,
                            void* absl_nullable texture_bitmap_store_ptr) {
  return CreateINKMetalRendererState(
      (__bridge id<MTLDevice>)device_ptr, static_cast<MTLPixelFormat>(color_pixel_format_val),
      static_cast<MTLPixelFormat>(stencil_pixel_format_val), sample_count,
      (__bridge id<INKTextureImageSource>)texture_bitmap_store_ptr);
}

std::shared_ptr<void> CreateKotlinTextureStoreWrapper(
    void* absl_nullable pass_through,
    void* absl_nullable (*absl_nonnull texture_for_id_callback)(
        void* absl_nullable pass_through, const char* absl_nonnull texture_id)) {
  KotlinTextureStoreWrapper* wrapper =
      [[KotlinTextureStoreWrapper alloc] initWithPassThrough:pass_through
                                        textureForIdCallback:texture_for_id_callback];
  return std::shared_ptr<void>((__bridge_retained void*)wrapper, &CFRelease);
}

absl_nullable std::shared_ptr<void> CreateINKMeshBuffers(void* absl_nonnull renderer_state_ptr,
                                                         const void* absl_nonnull vertex_data,
                                                         size_t vertex_data_bytes,
                                                         const void* absl_nonnull index_data,
                                                         size_t index_data_bytes) {
  return CreateINKMeshBuffers((__bridge INKMetalRendererState*)renderer_state_ptr, vertex_data,
                              vertex_data_bytes, index_data, index_data_bytes);
}

void SetRenderPipelineState(void* absl_nonnull render_encoder_ptr,
                            void* absl_nonnull renderer_state_ptr) {
  SetRenderPipelineState((__bridge id<MTLRenderCommandEncoder>)render_encoder_ptr,
                         (__bridge INKMetalRendererState*)renderer_state_ptr);
}

void SetClearStencilBufferStencilState(void* absl_nonnull render_encoder_ptr,
                                       void* absl_nonnull renderer_state_ptr) {
  SetClearStencilBufferStencilState((__bridge id<MTLRenderCommandEncoder>)render_encoder_ptr,
                                    (__bridge INKMetalRendererState*)renderer_state_ptr);
}

void SetDiscardSelfOverlapStencilState(void* absl_nonnull render_encoder_ptr,
                                       void* absl_nonnull renderer_state_ptr) {
  SetDiscardSelfOverlapStencilState((__bridge id<MTLRenderCommandEncoder>)render_encoder_ptr,
                                    (__bridge INKMetalRendererState*)renderer_state_ptr);
}

void SetNoOpStencilState(void* absl_nonnull render_encoder_ptr,
                         void* absl_nonnull renderer_state_ptr) {
  SetNoOpStencilState((__bridge id<MTLRenderCommandEncoder>)render_encoder_ptr,
                      (__bridge INKMetalRendererState*)renderer_state_ptr);
}

void SetFragmentTextureAndSampler(void* absl_nonnull render_encoder_ptr,
                                  void* absl_nonnull texture_ptr, void* absl_nonnull sampler_ptr,
                                  uint32_t index) {
  SetFragmentTextureAndSampler((__bridge id<MTLRenderCommandEncoder>)render_encoder_ptr,
                               (__bridge id<MTLTexture>)texture_ptr,
                               (__bridge id<MTLSamplerState>)sampler_ptr, index);
}

void DrawIndexedTriangles(void* absl_nonnull render_encoder_ptr,
                          const void* absl_nonnull uniforms_data, size_t uniforms_data_bytes,
                          uint32_t triangle_count, size_t index_stride,
                          void* absl_nullable mesh_buffers_ptr) {
  DrawIndexedTriangles((__bridge id<MTLRenderCommandEncoder>)render_encoder_ptr, uniforms_data,
                       uniforms_data_bytes, triangle_count, index_stride,
                       (__bridge INKMeshBuffers*)mesh_buffers_ptr);
}

void* absl_nullable GetOrLoadMTLTexture(void* absl_nonnull renderer_state_ptr,
                                        const char* absl_nonnull client_texture_id) {
  return (__bridge void*)GetOrLoadMTLTexture((__bridge INKMetalRendererState*)renderer_state_ptr,
                                             client_texture_id);
}

void* absl_nullable GetOrCreateMTLSamplerState(void* absl_nonnull renderer_state_ptr,
                                               BrushPaint::TextureWrap wrap_x,
                                               BrushPaint::TextureWrap wrap_y) {
  return (__bridge void*)GetOrCreateMTLSamplerState(
      (__bridge INKMetalRendererState*)renderer_state_ptr, wrap_x, wrap_y);
}

bool SupportsSelfOverlapDiscard(void* absl_nonnull renderer_state_ptr) {
  return SupportsSelfOverlapDiscard((__bridge INKMetalRendererState*)renderer_state_ptr);
}

bool SupportsTextureLookup(void* absl_nonnull renderer_state_ptr) {
  return SupportsTextureLookup((__bridge INKMetalRendererState*)renderer_state_ptr);
}

bool NeedsSrgbOutputEncoding(uint64_t color_pixel_format_val) {
  switch (static_cast<MTLPixelFormat>(color_pixel_format_val)) {
    case MTLPixelFormatBGRA8Unorm:
    case MTLPixelFormatRGBA8Unorm:
      return true;
    default:
      return false;
  }
}

}  // namespace ink::rendering::metal_objc

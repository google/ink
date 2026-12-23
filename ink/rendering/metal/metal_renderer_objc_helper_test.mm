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

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <UIKit/UIKit.h>
#import <XCTest/XCTest.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "absl/base/nullability.h"
#include "absl/status/statusor.h"
#import "ink/rendering/metal/INKTextureImageSource.h"
#include "ink/rendering/metal/metal_renderer_objc_helper.h"

namespace {

struct TextureCallbackRecord {
  int call_count = 0;
  std::string last_texture_id;
};

void* absl_nullable RecordingTextureCallback(void* absl_nullable pass_through,
                                             const char* absl_nonnull texture_id) {
  auto* record = static_cast<TextureCallbackRecord*>(pass_through);
  ++record->call_count;
  record->last_texture_id = texture_id;
  return nullptr;
}

}  // namespace

@interface INKMetalRendererObjcHelperTest : XCTestCase
@end

@implementation INKMetalRendererObjcHelperTest

- (void)testKotlinTextureStoreWrapperIgnoresNilTextureID {
  TextureCallbackRecord record;
  std::shared_ptr<void> wrapper_ptr = ink::rendering::metal_objc::CreateKotlinTextureStoreWrapper(
      &record, &RecordingTextureCallback);
  XCTAssertNotEqual(wrapper_ptr, nullptr);

  id<INKTextureImageSource> wrapper = (__bridge id<INKTextureImageSource>)wrapper_ptr.get();
  // Simulate an Objective-C caller passing `nil` across the nonnull boundary.
  NSString* nil_texture_id = nil;
  UIImage* image = [wrapper textureForID:(NSString* _Nonnull)nil_texture_id];
  XCTAssertNil(image);
  XCTAssertEqual(record.call_count, 0);
}

- (void)testGetOrLoadMTLTextureIgnoresInvalidUTF8TextureID {
  id<MTLDevice> device = MTLCreateSystemDefaultDevice();
  XCTAssertNotNil(device, @"Failed to create Metal device");
  if (device == nil) return;

  TextureCallbackRecord record;
  std::shared_ptr<void> wrapper_ptr = ink::rendering::metal_objc::CreateKotlinTextureStoreWrapper(
      &record, &RecordingTextureCallback);
  absl::StatusOr<std::unique_ptr<void, std::function<void(void* absl_nonnull)>>> state =
      ink::rendering::metal_objc::CreateINKMetalRendererState(
          (__bridge void*)device, static_cast<uint64_t>(MTLPixelFormatBGRA8Unorm_sRGB),
          static_cast<uint64_t>(MTLPixelFormatDepth32Float_Stencil8),
          /*sample_count=*/std::nullopt, wrapper_ptr.get());
  XCTAssertTrue(state.ok());
  if (!state.ok()) return;

  // Invalid UTF-8 bytes cause `[NSString stringWithUTF8String:]` to return `nil`.
  void* invalid_texture = ink::rendering::metal_objc::GetOrLoadMTLTexture(state->get(), "\xFF\xFE");
  XCTAssertEqual(invalid_texture, nullptr);
  XCTAssertEqual(record.call_count, 0);

  // Valid UTF-8 still delegates to the texture store callback.
  void* valid_texture =
      ink::rendering::metal_objc::GetOrLoadMTLTexture(state->get(), "valid_texture");
  XCTAssertEqual(valid_texture, nullptr);
  XCTAssertEqual(record.call_count, 1);
  XCTAssertEqual(record.last_texture_id, "valid_texture");
}

@end

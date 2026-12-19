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

#ifndef INK_STORAGE_INTERNAL_JNI_BRUSH_FAMILY_SERIALIZATION_NATIVE_H_
#define INK_STORAGE_INTERNAL_JNI_BRUSH_FAMILY_SERIALIZATION_NATIVE_H_

#include <stdint.h>

#include "ink/jni/internal/status_native.h"
#include "ink/storage/internal/jni/storage_types_native.h"

#ifdef __cplusplus
extern "C" {
#endif

// Callback invoked during brush family deserialization for each texture in the
// serialized proto. `pass_through` is the opaque
// `on_decode_texture_pass_through` pointer, `encoded_id` is the texture ID
// stored in the proto, and `bitmap` / `bitmap_size` are the PNG bytes of the
// texture (if present). Returns the client texture ID to associate with the
// texture (remaining valid until the next callback invocation or until
// deserialization finishes), or null if an error occurred.
typedef const char* (*BrushFamilySerializationNativeOnDecodeTextureFn)(
    void* pass_through, const char* encoded_id, const int8_t* bitmap,
    int bitmap_size);

int64_t BrushFamilySerializationNative_createFromProto(
    void* throw_from_status_pass_through, void* on_decode_texture_pass_through,
    const int8_t* byte_array, int size, int max_version,
    StatusNativeThrowFromStatusFn throw_from_status_callback,
    BrushFamilySerializationNativeOnDecodeTextureFn on_decode_texture_callback);

// Serializes the native brush family to a byte array allocated with
// `alloc_native_array_callback`. `texture_ids`, `bitmaps`, and `bitmap_lengths`
// are parallel arrays of size `num_textures` that map client texture IDs to PNG
// bytes. `encoded_texture_id_map_keys` and `encoded_texture_id_map_values` are
// parallel arrays of size `encoded_texture_id_map_size` that map client texture
// IDs to the texture IDs to write in their place; client texture IDs that are
// not in that map are written unchanged.
int8_t* BrushFamilySerializationNative_encode(
    void* alloc_native_array_pass_through, int64_t native_pointer,
    const char** texture_ids, const int8_t** bitmaps, const int* bitmap_lengths,
    int num_textures, const char** encoded_texture_id_map_keys,
    const char** encoded_texture_id_map_values, int encoded_texture_id_map_size,
    StorageNativeAllocByteArrayFn alloc_native_array_callback);

// Like `BrushFamilySerializationNative_encode`, but serializes multiple native
// brush families together.
int8_t* BrushFamilySerializationNative_encodeMultiple(
    void* alloc_native_array_pass_through, int64_t* native_pointers,
    int num_brush_families, const char** texture_ids, const int8_t** bitmaps,
    const int* bitmap_lengths, int num_textures,
    const char** encoded_texture_id_map_keys,
    const char** encoded_texture_id_map_values, int encoded_texture_id_map_size,
    StorageNativeAllocByteArrayFn alloc_native_array_callback);

int64_t MultipleBrushFamiliesNative_createFromProto(
    void* throw_from_status_pass_through, void* on_decode_texture_pass_through,
    const int8_t* byte_array, int size, int max_version,
    StatusNativeThrowFromStatusFn throw_from_status_callback,
    BrushFamilySerializationNativeOnDecodeTextureFn on_decode_texture_callback);

int MultipleBrushFamiliesNative_getBrushFamilyCount(int64_t native_pointer);

int64_t MultipleBrushFamiliesNative_releaseBrushFamily(int64_t native_pointer,
                                                       int index);

void MultipleBrushFamiliesNative_free(int64_t native_pointer);

#ifdef __cplusplus
}
#endif

#endif  // INK_STORAGE_INTERNAL_JNI_BRUSH_FAMILY_SERIALIZATION_NATIVE_H_

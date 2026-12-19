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

#ifndef INK_STORAGE_INTERNAL_JNI_STORAGE_TYPES_NATIVE_H_
#define INK_STORAGE_INTERNAL_JNI_STORAGE_TYPES_NATIVE_H_

#include <stdint.h>

// Shared C-ABI storage types for Kotlin-native and JNI bindings.

#ifdef __cplusplus
extern "C" {
#endif

// Callback responsible for synchronously allocating a byte array of `size`
// bytes and returning a pointer to the first element in a context that is later
// read and cleaned up by the caller. `pass_through` is the opaque caller-owned
// context pointer (for example, a Kotlin/Native `StableRef<ByteArrayAlloc>` or
// JNI `ink::jni::JvmByteArrayNativeAlloc*`). Returns null if `size` is 0.
typedef int8_t* (*StorageNativeAllocByteArrayFn)(void* pass_through, int size);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // INK_STORAGE_INTERNAL_JNI_STORAGE_TYPES_NATIVE_H_

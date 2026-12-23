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

#include <jni.h>

#include <cstddef>

#include "absl/base/nullability.h"
#include "absl/log/absl_check.h"
#include "absl/types/span.h"
#include "ink/geometry/internal/jni/box_jni_helper.h"
#include "ink/geometry/internal/jni/mesh_native.h"
#include "ink/geometry/internal/jni/vec_jni_helper.h"
#include "ink/geometry/mesh.h"
#include "ink/jni/internal/jni_buffer_util.h"
#include "ink/jni/internal/jni_defines.h"
#include "ink/jni/internal/native_object_helper.h"

namespace {

using ::ink::Mesh;
using ::ink::jni::ByteSpanToUnsafelyMutableDirectByteBuffer;
using ::ink::jni::FillJFloatArrayFromBoxOrThrow;
using ::ink::jni::PackVecToJLong;
using ::ink::native::CastToObject;

// The maximum supported number of attribute unpacking components.
//
// This should equal `ink::MeshAttributeCodingParams::components.MaxSize()`, but
// we keep a separate copy here while `SmallArray::MaxSize()` is not
// `constexpr`.
//
// This should match the attribute max components value in Mesh.kt.
constexpr int kMaxAttributeUnpackingParamComponents = 4;

}  // namespace

extern "C" {

// Free the given `Mesh`.
JNI_METHOD(geometry, MeshNative, void, free)
(JNIEnv* env, jobject object, jlong native_pointer) {
  MeshNative_free(native_pointer);
}

// Create a newly allocated empty `Mesh`.
JNI_METHOD(geometry, MeshNative, jlong, createEmpty)
(JNIEnv* env, jobject object) { return MeshNative_createEmpty(); }

JNI_METHOD(geometry, MeshNative, jlong, newCopy)
(JNIEnv* env, jobject object, jlong mesh_native_pointer) {
  return MeshNative_newCopy(mesh_native_pointer);
}

// Returns a direct [ByteBuffer] wrapped around the contents of
// `ink::Mesh::RawVertexData`. It will be writeable, so be sure to only expose a
// read-only wrapper of it.
JNI_METHOD(geometry, JvmMeshNative, absl_nullable jobject,
           createUnsafelyMutableMeshOwnedRawVertexBuffer)
(JNIEnv* env, jobject object, jlong native_pointer) {
  const Mesh& mesh = CastToObject<Mesh>(native_pointer);
  const absl::Span<const std::byte> raw_vertex_data = mesh.RawVertexData();
  // The resulting buffer will be writeable, but it will be wrapped at the
  // Kotlin layer in a read-only buffer that delegates to this one.
  return ByteSpanToUnsafelyMutableDirectByteBuffer(env, raw_vertex_data);
}

// Return the number of bytes per vertex in `createRawVertexBuffer`.
JNI_METHOD(geometry, MeshNative, jint, getVertexStride)
(JNIEnv* env, jobject object, jlong native_pointer) {
  return MeshNative_getVertexStride(native_pointer);
}

// Return the number of vertices in the mesh.
JNI_METHOD(geometry, MeshNative, jint, getVertexCount)
(JNIEnv* env, jobject object, jlong native_pointer) {
  return MeshNative_getVertexCount(native_pointer);
}

// Returns a direct [ByteBuffer] wrapped around the contents of
// `ink::Mesh::RawIndexData`. It will be writeable, so be sure to only expose a
// read-only wrapper of it.
JNI_METHOD(geometry, JvmMeshNative, jobject,
           createUnsafelyMutableMeshOwnedRawTriangleIndexBuffer)
(JNIEnv* env, jobject object, jlong native_pointer) {
  const Mesh& mesh = CastToObject<Mesh>(native_pointer);
  // `Mesh`'s indices should always be two bytes each.
  ABSL_CHECK_EQ(mesh.IndexStride(), 2u);
  const absl::Span<const std::byte> raw_triangle_index_data =
      mesh.RawIndexData();
  return ByteSpanToUnsafelyMutableDirectByteBuffer(env,
                                                   raw_triangle_index_data);
}

// Return the number of triangles represented in `createRawTriangleIndexBuffer`.
JNI_METHOD(geometry, MeshNative, jint, getTriangleCount)
(JNIEnv* env, jobject object, jlong native_pointer) {
  return MeshNative_getTriangleCount(native_pointer);
}

JNI_METHOD(geometry, MeshNative, jint, getAttributeCount)
(JNIEnv* env, jobject object, jlong native_pointer) {
  return MeshNative_getAttributeCount(native_pointer);
}

JNI_METHOD(geometry, MeshNative, jboolean, fillBoundsValues)
(JNIEnv* env, jobject object, jlong native_pointer, jfloatArray out_bounds) {
  if (MeshNative_isEmpty(native_pointer)) {
    return false;
  }
  FillJFloatArrayFromBoxOrThrow(env, MeshNative_getBounds(native_pointer),
                                out_bounds);
  return true;
}

JNI_METHOD(geometry, MeshNative, jint, fillAttributeUnpackingParams)
(JNIEnv* env, jobject object, jlong native_pointer, jint attribute_index,
 jfloatArray offsets, jfloatArray scales) {
  float offset_values[kMaxAttributeUnpackingParamComponents];
  float scale_values[kMaxAttributeUnpackingParamComponents];
  int count = MeshNative_fillAttributeUnpackingParams(
      native_pointer, attribute_index, offset_values, scale_values);
  env->SetFloatArrayRegion(offsets, 0, count, offset_values);
  env->SetFloatArrayRegion(scales, 0, count, scale_values);
  return count;
}

// Return a newly allocated copy of the given `Mesh`'s `MeshFormat`.
JNI_METHOD(geometry, MeshNative, jlong, newCopyOfFormat)
(JNIEnv* env, jobject object, jlong native_pointer) {
  return MeshNative_newCopyOfFormat(native_pointer);
}

JNI_METHOD(geometry, MeshNative, jlong, packedPosition)
(JNIEnv* env, jobject object, jlong native_pointer, jint vertex_index) {
  return PackVecToJLong(
      MeshNative_getVertexPosition(native_pointer, vertex_index));
}

}  // extern "C"

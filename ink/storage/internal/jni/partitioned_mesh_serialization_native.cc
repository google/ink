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

#include "ink/storage/internal/jni/partitioned_mesh_serialization_native.h"

#include <cstdint>
#include <utility>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "ink/geometry/partitioned_mesh.h"
#include "ink/jni/internal/native_object_helper.h"
#include "ink/jni/internal/status_native.h"
#include "ink/storage/internal/jni/byte_array_native_helper.h"
#include "ink/storage/internal/jni/storage_types_native.h"
#include "ink/storage/partitioned_mesh.h"
#include "ink/storage/proto/mesh.pb.h"

using ::ink::DecodePartitionedMesh;
using ::ink::EncodePartitionedMesh;
using ::ink::PartitionedMesh;
using ::ink::native::CastToObject;
using ::ink::native::NewNativeByteArrayFromProto;
using ::ink::native::NewNativeObject;
using ::ink::proto::CodedModeledShape;

extern "C" {

int64_t PartitionedMeshSerializationNative_createFromProto(
    void* throw_from_status_pass_through, const int8_t* byte_array, int size,
    bool fill_missing_attributes,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  CodedModeledShape coded_shape;
  if (byte_array != nullptr) {
    bool success = coded_shape.ParseFromArray(byte_array, size);
    if (!success) {
      absl::Status status = absl::InvalidArgumentError(
          "Failed to parse ink.proto.CodedModeledShape.");
      throw_from_status_callback(throw_from_status_pass_through, &status);
      return 0;
    }
  }
  absl::StatusOr<PartitionedMesh> shape =
      DecodePartitionedMesh(coded_shape, fill_missing_attributes);
  if (!shape.ok()) {
    throw_from_status_callback(throw_from_status_pass_through, &shape.status());
    return 0;
  }
  return NewNativeObject<PartitionedMesh>(*std::move(shape));
}

int8_t* PartitionedMeshSerializationNative_encode(
    void* alloc_native_array_pass_through, int64_t native_pointer,
    StorageNativeAllocByteArrayFn alloc_native_array_callback) {
  CodedModeledShape coded_shape;
  EncodePartitionedMesh(CastToObject<PartitionedMesh>(native_pointer),
                        coded_shape);
  return NewNativeByteArrayFromProto(alloc_native_array_pass_through,
                                     coded_shape, alloc_native_array_callback);
}

}  // extern "C"

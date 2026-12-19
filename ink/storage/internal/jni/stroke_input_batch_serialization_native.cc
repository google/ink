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

#include "ink/storage/internal/jni/stroke_input_batch_serialization_native.h"

#include <cstdint>
#include <utility>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "ink/jni/internal/native_object_helper.h"
#include "ink/jni/internal/status_native.h"
#include "ink/storage/internal/jni/byte_array_native_helper.h"
#include "ink/storage/internal/jni/storage_types_native.h"
#include "ink/storage/proto/stroke_input_batch.pb.h"
#include "ink/storage/stroke_input_batch.h"
#include "ink/strokes/input/stroke_input_batch.h"

using ::ink::DecodeStrokeInputBatch;
using ::ink::StrokeInputBatch;
using ::ink::native::CastToObject;
using ::ink::native::NewNativeByteArrayFromProto;
using ::ink::native::NewNativeObject;
using ::ink::proto::CodedStrokeInputBatch;

extern "C" {

int64_t StrokeInputBatchSerializationNative_createFromProto(
    void* throw_from_status_pass_through, const int8_t* byte_array, int size,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  CodedStrokeInputBatch coded_input;
  if (byte_array != nullptr) {
    bool success = coded_input.ParseFromArray(byte_array, size);
    if (!success) {
      absl::Status status = absl::InvalidArgumentError(
          "Failed to parse ink.proto.CodedStrokeInputBatch.");
      throw_from_status_callback(throw_from_status_pass_through, &status);
      return 0;
    }
  }
  absl::StatusOr<StrokeInputBatch> input = DecodeStrokeInputBatch(coded_input);
  if (!input.ok()) {
    throw_from_status_callback(throw_from_status_pass_through, &input.status());
    return 0;
  }
  return NewNativeObject<StrokeInputBatch>(*std::move(input));
}

int8_t* StrokeInputBatchSerializationNative_encode(
    void* alloc_native_array_pass_through, int64_t native_pointer,
    StorageNativeAllocByteArrayFn alloc_native_array_callback) {
  CodedStrokeInputBatch coded_input;
  EncodeStrokeInputBatch(CastToObject<StrokeInputBatch>(native_pointer),
                         coded_input);
  return NewNativeByteArrayFromProto(alloc_native_array_pass_through,
                                     coded_input, alloc_native_array_callback);
}

}  // extern "C"

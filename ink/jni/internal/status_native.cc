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

#include "ink/jni/internal/status_native.h"

#include <cstdlib>
#include <cstring>
#include <string>

#include "absl/log/absl_check.h"
#include "absl/status/status.h"

namespace {

void ThrowExceptionFromStatus(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback,
    absl::Status status) {
  throw_from_status_callback(throw_from_status_pass_through, &status);
}

}  // namespace

extern "C" {

int StatusNative_statusCodeOk() {
  return static_cast<int>(absl::StatusCode::kOk);
}

int StatusNative_statusCodeFailedPrecondition() {
  return static_cast<int>(absl::StatusCode::kFailedPrecondition);
}

int StatusNative_statusCodeInvalidArgument() {
  return static_cast<int>(absl::StatusCode::kInvalidArgument);
}

int StatusNative_statusCodeNotFound() {
  return static_cast<int>(absl::StatusCode::kNotFound);
}

int StatusNative_statusCodeOutOfRange() {
  return static_cast<int>(absl::StatusCode::kOutOfRange);
}

int StatusNative_statusCodeUnimplemented() {
  return static_cast<int>(absl::StatusCode::kUnimplemented);
}

int StatusNative_getStatusCode(const void* status) {
  ABSL_CHECK(status != nullptr);
  return static_cast<int>(static_cast<const absl::Status*>(status)->code());
}

const char* StatusNative_allocateStatusString(const void* status) {
  ABSL_CHECK(status != nullptr);
  std::string str = static_cast<const absl::Status*>(status)->ToString(
      absl::StatusToStringMode::kWithEverything);
  char* copy = static_cast<char*>(std::malloc(str.size() + 1));
  ABSL_CHECK(copy != nullptr);
  std::memcpy(copy, str.c_str(), str.size() + 1);
  return copy;
}

void StatusNative_freeStatusString(const char* status_str) {
  std::free(const_cast<char*>(status_str));
}

void StatusNative_throwExceptionFromOkStatusForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback) {
  ThrowExceptionFromStatus(throw_from_status_pass_through,
                           throw_from_status_callback, absl::OkStatus());
}

void StatusNative_throwExceptionFromFailedPreconditionForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback,
    const char* message) {
  ThrowExceptionFromStatus(throw_from_status_pass_through,
                           throw_from_status_callback,
                           absl::FailedPreconditionError(message));
}

void StatusNative_throwExceptionFromInvalidArgumentForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback,
    const char* message) {
  ThrowExceptionFromStatus(throw_from_status_pass_through,
                           throw_from_status_callback,
                           absl::InvalidArgumentError(message));
}

void StatusNative_throwExceptionFromNotFoundForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback,
    const char* message) {
  ThrowExceptionFromStatus(throw_from_status_pass_through,
                           throw_from_status_callback,
                           absl::NotFoundError(message));
}

void StatusNative_throwExceptionFromOutOfRangeForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback,
    const char* message) {
  ThrowExceptionFromStatus(throw_from_status_pass_through,
                           throw_from_status_callback,
                           absl::OutOfRangeError(message));
}

void StatusNative_throwExceptionFromUnimplementedForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback,
    const char* message) {
  ThrowExceptionFromStatus(throw_from_status_pass_through,
                           throw_from_status_callback,
                           absl::UnimplementedError(message));
}

void StatusNative_throwExceptionFromUnknownStatusCodeForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback, int status_code,
    const char* message) {
  ThrowExceptionFromStatus(
      throw_from_status_pass_through, throw_from_status_callback,
      absl::Status(absl::StatusCode(status_code), message));
}

}  // extern "C"

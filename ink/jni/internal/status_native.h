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

#ifndef INK_JNI_INTERNAL_STATUS_NATIVE_H_
#define INK_JNI_INTERNAL_STATUS_NATIVE_H_

#ifdef __cplusplus
extern "C" {
#endif

// Callback invoked with `pass_through` and an opaque `const absl::Status*`
// when a C-ABI function fails with a non-OK status.
typedef void (*StatusNativeThrowFromStatusFn)(void* pass_through,
                                              const void* status);

int StatusNative_statusCodeOk();

int StatusNative_statusCodeFailedPrecondition();

int StatusNative_statusCodeInvalidArgument();

int StatusNative_statusCodeNotFound();

int StatusNative_statusCodeOutOfRange();

int StatusNative_statusCodeUnimplemented();

int StatusNative_getStatusCode(const void* status);

// Returns a newly allocated NUL-terminated string for `status`. The caller
// must free the returned string with `StatusNative_freeStatusString`.
const char* StatusNative_allocateStatusString(const void* status);

// Frees a string returned by `StatusNative_allocateStatusString` (no-op if
// `status_str` is null).
void StatusNative_freeStatusString(const char* status_str);

void StatusNative_throwExceptionFromOkStatusForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback);

void StatusNative_throwExceptionFromFailedPreconditionForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback,
    const char* message);

void StatusNative_throwExceptionFromInvalidArgumentForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback,
    const char* message);

void StatusNative_throwExceptionFromNotFoundForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback,
    const char* message);

void StatusNative_throwExceptionFromOutOfRangeForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback,
    const char* message);

void StatusNative_throwExceptionFromUnimplementedForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback,
    const char* message);

void StatusNative_throwExceptionFromUnknownStatusCodeForTesting(
    void* throw_from_status_pass_through,
    StatusNativeThrowFromStatusFn throw_from_status_callback, int status_code,
    const char* message);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // INK_JNI_INTERNAL_STATUS_NATIVE_H_

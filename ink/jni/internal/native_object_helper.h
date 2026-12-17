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

#ifndef INK_JNI_INTERNAL_NATIVE_OBJECT_HELPER_H_
#define INK_JNI_INTERNAL_NATIVE_OBJECT_HELPER_H_

#include <cstdint>
#include <type_traits>
#include <utility>

#include "absl/log/absl_check.h"

namespace ink::native {

namespace native_object_helper_internal {

template <typename T>
constexpr void CheckValidNativeObjectType() {
  static_assert(std::is_object_v<T> && !std::is_pointer_v<T> &&
                    !std::is_array_v<T> && !std::is_const_v<T> &&
                    !std::is_volatile_v<T>,
                "T must be a non-cv-qualified, non-pointer, non-array object "
                "type");
  static_assert(sizeof(T) > 0, "T must be a complete type");
}

}  // namespace native_object_helper_internal

static_assert(sizeof(std::uintptr_t) <= sizeof(int64_t),
              "Native pointers must fit in int64_t");

// Allocates a new `T` on the heap constructed with `args` and returns its
// address as an `int64_t` suitable for wrapping in a Kotlin/JNI/KMP native
// pointer.
template <typename T, typename... Args>
int64_t NewNativeObject(Args&&... args) {
  native_object_helper_internal::CheckValidNativeObjectType<T>();
  return static_cast<int64_t>(
      reinterpret_cast<std::uintptr_t>(new T(std::forward<Args>(args)...)));
}

// Casts a non-zero native pointer back to a const reference to `T`.
template <typename T>
const T& CastToObject(int64_t native_pointer) {
  native_object_helper_internal::CheckValidNativeObjectType<T>();
  const T* ptr =
      reinterpret_cast<const T*>(static_cast<std::uintptr_t>(native_pointer));
  ABSL_CHECK_NE(ptr, nullptr);
  return *ptr;
}

// Casts a non-zero native pointer back to a mutable reference to `T`.
template <typename T>
T& CastToMutableObject(int64_t native_pointer) {
  native_object_helper_internal::CheckValidNativeObjectType<T>();
  T* ptr = reinterpret_cast<T*>(static_cast<std::uintptr_t>(native_pointer));
  ABSL_CHECK_NE(ptr, nullptr);
  return *ptr;
}

// Frees a native pointer previously allocated by `NewNativeObject<T>`. A zero
// pointer is a no-op.
template <typename T>
void DeleteNativeObject(int64_t native_pointer) {
  native_object_helper_internal::CheckValidNativeObjectType<T>();
  if (native_pointer == 0) return;
  delete reinterpret_cast<T*>(static_cast<std::uintptr_t>(native_pointer));
}

// Non-copyable, non-movable RAII wrapper around a non-zero owning `int64_t`
// native pointer compatible with `NewNativeObject<T>` and
// `DeleteNativeObject<T>`.
template <typename T>
class ScopedNativePointer {
 public:
  // Allocates a new `T` constructed with `args` via `NewNativeObject<T>`.
  template <typename... Args>
  static ScopedNativePointer Create(Args&&... args) {
    return ScopedNativePointer(NewNativeObject<T>(std::forward<Args>(args)...));
  }

  // Takes ownership of an existing non-zero `int64_t` native pointer (for
  // example, one returned by a C-ABI create function or `NewNativeObject<T>`).
  explicit ScopedNativePointer(int64_t native_pointer)
      : native_pointer_(native_pointer) {
    native_object_helper_internal::CheckValidNativeObjectType<T>();
    ABSL_CHECK_NE(native_pointer_, 0);
  }

  ScopedNativePointer() = delete;
  ScopedNativePointer(const ScopedNativePointer&) = delete;
  ScopedNativePointer& operator=(const ScopedNativePointer&) = delete;
  ScopedNativePointer(ScopedNativePointer&&) = delete;
  ScopedNativePointer& operator=(ScopedNativePointer&&) = delete;

  ~ScopedNativePointer() { DeleteNativeObject<T>(native_pointer_); }

  int64_t Get() const { return native_pointer_; }

 private:
  const int64_t native_pointer_;
};

}  // namespace ink::native

#endif  // INK_JNI_INTERNAL_NATIVE_OBJECT_HELPER_H_

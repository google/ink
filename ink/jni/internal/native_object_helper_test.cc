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

#include "ink/jni/internal/native_object_helper.h"

#include <cstdint>
#include <memory>

#include "gtest/gtest.h"

namespace ink::native {
namespace {

struct TrackedObject {
  int value = 0;
  int* destroyed_count = nullptr;

  TrackedObject() = default;
  TrackedObject(int v, int* count) : value(v), destroyed_count(count) {}
  ~TrackedObject() {
    if (destroyed_count != nullptr) {
      ++(*destroyed_count);
    }
  }
};

struct NonMovableObject {
  int value;
  explicit NonMovableObject(int v) : value(v) {}
  NonMovableObject(const NonMovableObject&) = delete;
  NonMovableObject& operator=(const NonMovableObject&) = delete;
  NonMovableObject(NonMovableObject&&) = delete;
  NonMovableObject& operator=(NonMovableObject&&) = delete;
};

TEST(NativeObjectHelperTest, CreateCastMutateAndDelete) {
  int destroyed_count = 0;
  int64_t ptr = NewNativeObject<TrackedObject>(42, &destroyed_count);
  ASSERT_NE(ptr, 0);

  EXPECT_EQ(CastToObject<TrackedObject>(ptr).value, 42);
  CastToMutableObject<TrackedObject>(ptr).value = 99;
  EXPECT_EQ(CastToObject<TrackedObject>(ptr).value, 99);
  EXPECT_EQ(destroyed_count, 0);

  DeleteNativeObject<TrackedObject>(ptr);
  EXPECT_EQ(destroyed_count, 1);
}

TEST(NativeObjectHelperTest, DefaultConstruction) {
  int64_t ptr = NewNativeObject<TrackedObject>();
  ASSERT_NE(ptr, 0);
  EXPECT_EQ(CastToObject<TrackedObject>(ptr).value, 0);
  DeleteNativeObject<TrackedObject>(ptr);
}

TEST(NativeObjectHelperTest, MoveOnlyAndNonMovableTypes) {
  int64_t unique_ptr_handle =
      NewNativeObject<std::unique_ptr<int>>(std::make_unique<int>(7));
  ASSERT_NE(unique_ptr_handle, 0);
  EXPECT_EQ(*CastToObject<std::unique_ptr<int>>(unique_ptr_handle), 7);
  DeleteNativeObject<std::unique_ptr<int>>(unique_ptr_handle);

  int64_t non_movable_handle = NewNativeObject<NonMovableObject>(123);
  ASSERT_NE(non_movable_handle, 0);
  EXPECT_EQ(CastToObject<NonMovableObject>(non_movable_handle).value, 123);
  DeleteNativeObject<NonMovableObject>(non_movable_handle);
}

TEST(NativeObjectHelperTest, DeleteZeroIsNoOp) {
  DeleteNativeObject<TrackedObject>(0);
}

TEST(NativeObjectHelperDeathTest, CastZeroFailsCheck) {
  EXPECT_DEATH_IF_SUPPORTED(CastToObject<TrackedObject>(0), "");
  EXPECT_DEATH_IF_SUPPORTED(CastToMutableObject<TrackedObject>(0), "");
}

TEST(ScopedNativePointerTest, ConstructAndCreate) {
  int destroyed_count = 0;
  {
    auto created =
        ScopedNativePointer<TrackedObject>::Create(42, &destroyed_count);
    EXPECT_NE(created.Get(), 0);
    EXPECT_EQ(CastToObject<TrackedObject>(created.Get()).value, 42);

    ScopedNativePointer<TrackedObject> wrapped(
        NewNativeObject<TrackedObject>(7, &destroyed_count));
    EXPECT_NE(wrapped.Get(), 0);
    EXPECT_EQ(CastToObject<TrackedObject>(wrapped.Get()).value, 7);
    EXPECT_EQ(destroyed_count, 0);
  }
  EXPECT_EQ(destroyed_count, 2);
}

TEST(ScopedNativePointerDeathTest, ZeroPointerFailsCheck) {
  EXPECT_DEATH_IF_SUPPORTED(ScopedNativePointer<TrackedObject>(0), "");
}

}  // namespace
}  // namespace ink::native

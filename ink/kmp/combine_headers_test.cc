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

#include "ink/kmp/combine_headers.h"

#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"

namespace ink::kmp {
namespace {

using ::absl_testing::IsOkAndHolds;
using ::absl_testing::StatusIs;
using ::testing::HasSubstr;

TEST(CombineHeadersTest, TopologicalOrderAndStripInternalIncludes) {
  std::vector<HeaderFile> headers = {
      {.path = "third_party/ink/a.h",
       .content = "#include <stdint.h>\n"
                  "#include \"third_party/ink/b.h\"\n"
                  "#include \"ink/c.h\"\n"
                  "int a();\n"},
      {.path = "third_party/ink/b.h",
       .content = "#include \"third_party/ink/c.h\"\n"
                  "int b();\n"},
      {.path = "third_party/ink/c.h", .content = "int c();\n"},
  };

  EXPECT_THAT(
      CombineHeaders(headers),
      IsOkAndHolds("int c();\nint b();\n#include <stdint.h>\nint a();\n"));
}

TEST(CombineHeadersTest, DeterministicTieBreakingAndDedup) {
  HeaderFile z = {.path = "ink/z.h", .content = "int z();\n"};
  HeaderFile m = {.path = "ink/m.h", .content = "int m();"};
  HeaderFile a = {.path = "ink/a.h",
                  .content = "#include \"ink/z.h\"\nint a();\n"};

  EXPECT_THAT(CombineHeaders({z, a, m, z}),
              IsOkAndHolds("int m();\nint z();\nint a();\n"));
  EXPECT_THAT(CombineHeaders({m, z, a}),
              IsOkAndHolds("int m();\nint z();\nint a();\n"));
}

TEST(CombineHeadersTest, WindowsPathsAndCrLfLineEndings) {
  std::vector<HeaderFile> headers = {
      {.path = "third_party\\ink\\a.h",
       .content = "#include \"third_party/ink/b.h\"\r\nint a();\r\n"},
      {.path = "third_party\\ink\\b.h", .content = "int b();\r\n"},
  };

  EXPECT_THAT(CombineHeaders(headers), IsOkAndHolds("int b();\nint a();\n"));
}

TEST(CombineHeadersTest, IncludeCycleReturnsError) {
  std::vector<HeaderFile> headers = {
      {.path = "ink/a.h", .content = "#include \"ink/b.h\"\nint a();\n"},
      {.path = "ink/b.h", .content = "#include \"ink/a.h\"\nint b();\n"},
  };

  EXPECT_THAT(CombineHeaders(headers),
              StatusIs(absl::StatusCode::kInvalidArgument, HasSubstr("cycle")));
}

}  // namespace
}  // namespace ink::kmp

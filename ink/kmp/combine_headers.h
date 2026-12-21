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

#ifndef INK_KMP_COMBINE_HEADERS_H_
#define INK_KMP_COMBINE_HEADERS_H_

#include <string>

#include "absl/status/statusor.h"
#include "absl/types/span.h"

namespace ink::kmp {

struct HeaderFile {
  std::string path;
  std::string content;
};

// Combines `headers` in topological `#include` order with internal Ink
// `#include` lines removed. Ties among headers with no remaining unmet
// dependencies are broken lexicographically by canonical `ink/...` path.
// Returns an error on duplicate conflicting paths or include cycles.
absl::StatusOr<std::string> CombineHeaders(
    absl::Span<const HeaderFile> headers);

}  // namespace ink::kmp

#endif  // INK_KMP_COMBINE_HEADERS_H_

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

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "absl/status/statusor.h"
#include "ink/kmp/combine_headers.h"

int main(int argc, char* argv[]) {
  if (argc < 2) {
    std::cerr << "Usage: " << argv[0] << " <output_path> [<header>...]\n";
    return 1;
  }

  std::vector<ink::kmp::HeaderFile> headers;
  headers.reserve(argc - 2);
  for (int i = 2; i < argc; ++i) {
    std::ifstream input(argv[i], std::ios::binary);
    if (!input) {
      std::cerr << "Failed to open input header: " << argv[i] << "\n";
      return 1;
    }
    std::string content((std::istreambuf_iterator<char>(input)),
                        std::istreambuf_iterator<char>());
    if (input.bad()) {
      std::cerr << "Failed to read input header: " << argv[i] << "\n";
      return 1;
    }
    headers.push_back({.path = argv[i], .content = std::move(content)});
  }

  absl::StatusOr<std::string> combined = ink::kmp::CombineHeaders(headers);
  if (!combined.ok()) {
    std::cerr << combined.status() << "\n";
    return 1;
  }

  std::ofstream output(argv[1], std::ios::binary | std::ios::trunc);
  if (!output) {
    std::cerr << "Failed to open output file: " << argv[1] << "\n";
    return 1;
  }
  output.write(combined->data(), combined->size());
  if (!output) {
    std::cerr << "Failed to write output file: " << argv[1] << "\n";
    return 1;
  }
  return 0;
}

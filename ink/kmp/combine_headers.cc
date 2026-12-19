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

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <queue>
#include <string>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_set.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "absl/strings/strip.h"
#include "absl/types/span.h"

namespace ink::kmp {
namespace {

std::string CanonicalKey(absl::string_view path) {
  std::string normalized(path);
  std::replace(normalized.begin(), normalized.end(), '\\', '/');
  if (absl::StartsWith(normalized, "ink/")) {
    return normalized;
  }
  if (size_t pos = normalized.rfind("/ink/"); pos != std::string::npos) {
    return normalized.substr(pos + 1);
  }
  return normalized;
}

std::optional<std::string> ParseInternalInclude(absl::string_view line) {
  if (!absl::ConsumePrefix(&line, "#include \"")) {
    return std::nullopt;
  }
  absl::ConsumePrefix(&line, "third_party/");
  if (!absl::StartsWith(line, "ink/")) {
    return std::nullopt;
  }
  size_t end_quote = line.find('"');
  if (end_quote == absl::string_view::npos) {
    return std::nullopt;
  }
  return std::string(line.substr(0, end_quote));
}

struct HeaderNode {
  std::string path;
  std::string filtered_content;
  absl::flat_hash_set<std::string> deps;
  std::vector<std::string> dependents;
  size_t unmet_deps = 0;
};

HeaderNode ParseHeader(const HeaderFile& header) {
  HeaderNode node{.path = header.path};
  node.filtered_content.reserve(header.content.size());
  if (!header.content.empty()) {
    for (absl::string_view line :
         absl::StrSplit(absl::StripSuffix(header.content, "\n"), '\n')) {
      line = absl::StripSuffix(line, "\r");
      if (std::optional<std::string> dep = ParseInternalInclude(line)) {
        node.deps.insert(*std::move(dep));
      } else {
        absl::StrAppend(&node.filtered_content, line, "\n");
      }
    }
  }
  return node;
}

}  // namespace

absl::StatusOr<std::string> CombineHeaders(
    absl::Span<const HeaderFile> headers) {
  std::map<std::string, HeaderNode> nodes;
  for (const HeaderFile& header : headers) {
    std::string key = CanonicalKey(header.path);
    if (auto it = nodes.find(key); it != nodes.end()) {
      if (it->second.path != header.path) {
        return absl::InvalidArgumentError(
            absl::StrCat("Duplicate header key '", key, "' from '",
                         it->second.path, "' and '", header.path, "'."));
      }
      continue;
    }
    nodes.emplace(std::move(key), ParseHeader(header));
  }

  std::priority_queue<std::string, std::vector<std::string>, std::greater<>>
      ready;
  for (auto& [key, node] : nodes) {
    for (const std::string& dep : node.deps) {
      if (auto dep_it = nodes.find(dep); dep_it != nodes.end()) {
        dep_it->second.dependents.push_back(key);
        ++node.unmet_deps;
      }
    }
    if (node.unmet_deps == 0) {
      ready.push(key);
    }
  }

  std::string output;
  size_t emitted = 0;
  while (!ready.empty()) {
    std::string key = ready.top();
    ready.pop();
    const HeaderNode& node = nodes[key];
    output.append(node.filtered_content);
    ++emitted;
    for (const std::string& dependent : node.dependents) {
      if (--nodes[dependent].unmet_deps == 0) {
        ready.push(dependent);
      }
    }
  }

  if (emitted != nodes.size()) {
    std::vector<absl::string_view> remaining;
    for (const auto& [key, node] : nodes) {
      if (node.unmet_deps > 0) {
        remaining.push_back(key);
      }
    }
    return absl::InvalidArgumentError(absl::StrCat(
        "Include cycle detected involving: ", absl::StrJoin(remaining, ", ")));
  }

  return output;
}

}  // namespace ink::kmp

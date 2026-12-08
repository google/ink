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

#include "ink/rendering/opengl/opengl_renderer.h"

#include <memory>
#include <optional>
#include <utility>

#include "absl/base/nullability.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/time/time.h"
#include "ink/geometry/affine_transform.h"
#include "ink/rendering/opengl/opengl_texture_store.h"
#include "ink/strokes/in_progress_stroke.h"
#include "ink/strokes/stroke.h"

namespace ink::rendering::opengl {

struct OpenGlRenderer::Impl {};

OpenGlRenderer::OpenGlRenderer(std::unique_ptr<Impl> impl)
    : impl_(std::move(impl)) {}

OpenGlRenderer::OpenGlRenderer(OpenGlRenderer&&) noexcept = default;
OpenGlRenderer& OpenGlRenderer::operator=(OpenGlRenderer&&) noexcept = default;
OpenGlRenderer::~OpenGlRenderer() = default;

absl::StatusOr<OpenGlRenderer> OpenGlRenderer::Create(
    absl_nullable std::shared_ptr<const OpenGlTextureStore> /*texture_store*/,
    Options /*options*/) {
  return absl::UnimplementedError(
      "OpenGlRenderer::Create is not yet implemented.");
}

void OpenGlRenderer::Destroy() {}

std::optional<int> OpenGlRenderer::GetSampleCount() const {
  return std::nullopt;
}

absl::Status OpenGlRenderer::Draw(
    const InProgressStroke& /*in_progress_stroke*/,
    const AffineTransform& /*object_to_canvas*/,
    const AffineTransform& /*canvas_to_ndc*/,
    absl::Duration /*animator_clock_state*/) {
  return absl::UnimplementedError(
      "OpenGlRenderer::Draw is not yet implemented.");
}

absl::Status OpenGlRenderer::Draw(const Stroke& /*stroke*/,
                                  const AffineTransform& /*object_to_canvas*/,
                                  const AffineTransform& /*canvas_to_ndc*/,
                                  absl::Duration /*animator_clock_state*/) {
  return absl::UnimplementedError(
      "OpenGlRenderer::Draw is not yet implemented.");
}

}  // namespace ink::rendering::opengl

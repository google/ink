// Copyright 2024 Google LLC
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

#include "ink/storage/stroke_input_batch.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/rect.h"
#include "ink/storage/input_batch.h"
#include "ink/storage/proto/coded_numeric_run.pb.h"
#include "ink/storage/proto/stroke_input_batch.pb.h"
#include "ink/strokes/input/stroke_input.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/types/duration.h"
#include "ink/types/iterator_range.h"
#include "ink/types/numbers.h"
#include "ink/types/physical_distance.h"

namespace ink {

using ::ink::proto::CodedNumericRun;
using ::ink::proto::CodedStrokeInputBatch;

// These values were picked out of a hat, and should probably be tuned in the
// future.
constexpr float kInverseEnvelopeXScale = 4096;
constexpr float kInverseEnvelopeYScale = 4096;
constexpr float kDefaultInverseTimeScale = 1e6;  // microsecond resolution
constexpr float kInversePressureScale = 4096;
constexpr float kInverseTiltScale = 4096 / (numbers::kPi / 2);
constexpr float kInverseOrientationScale = 4096 / (2 * numbers::kPi);
constexpr float kInverseBarrelTwistScale = 4096 / (2 * numbers::kPi);

namespace {

CodedStrokeInputBatch::ToolType ToProtoToolType(StrokeInput::ToolType type) {
  switch (type) {
    case StrokeInput::ToolType::kMouse:
      return CodedStrokeInputBatch::MOUSE;
    case StrokeInput::ToolType::kTouch:
      return CodedStrokeInputBatch::TOUCH;
    case StrokeInput::ToolType::kStylus:
      return CodedStrokeInputBatch::STYLUS;
    case StrokeInput::ToolType::kUnknown:
    default:
      return CodedStrokeInputBatch::UNKNOWN_TYPE;
  }
}

// Computes a finite, normal, positive float scale for delta-encoding positions
// in `[min_value, max_value]` with approximately `inverse_envelope_scale`
// steps, while ensuring the decoded maximum stays finite in `float`.
float ComputePositionScale(float min_value, float max_value,
                           float inverse_envelope_scale) {
  const double range =
      static_cast<double>(max_value) - static_cast<double>(min_value);
  if (range == 0.0) {
    return 1.f;
  }
  float scale = std::max(
      static_cast<float>(range / static_cast<double>(inverse_envelope_scale)),
      std::numeric_limits<float>::min());
  // Near `FLT_MAX`, upward float rounding of `scale` can make the decoded
  // maximum `min_value + scale * inverse_envelope_scale` overflow to `+inf`.
  // Stepping down by 1 ULP guarantees the decoded maximum stays finite while
  // `round(range / scale)` still equals `inverse_envelope_scale`.
  if (!std::isfinite(static_cast<float>(
          static_cast<double>(min_value) +
          static_cast<double>(scale) *
              static_cast<double>(inverse_envelope_scale)))) {
    scale = std::nextafter(scale, 0.f);
  }
  return scale;
}

int ToQuantizedInt(float value, float inverse_scale) {
  return static_cast<int>(std::round(value * inverse_scale));
}

int ToQuantizedOffsetInt(float value, float offset, float scale) {
  return static_cast<int>(
      std::round((static_cast<double>(value) - static_cast<double>(offset)) /
                 static_cast<double>(scale)));
}

}  // namespace

void EncodeStrokeInputBatch(const StrokeInputBatch& input_batch,
                            CodedStrokeInputBatch& input_proto) {
  if (input_batch.Size() == 0) {
    input_proto.Clear();
    input_proto.set_noise_seed(input_batch.GetNoiseSeed());
    return;
  }
  // Determine the envelope for the input positions and the maximum input time
  // value.
  Rect stroke_space_bounds =
      Rect::FromCenterAndDimensions(input_batch.First().position, 0, 0);
  float elapsed_time_seconds_max = 0.0f;
  for (auto input : input_batch) {
    stroke_space_bounds.Join(input.position);
    elapsed_time_seconds_max =
        std::fmax(elapsed_time_seconds_max, input.elapsed_time.ToSeconds());
  }

  // The encoded positions are offset and scaled relative to the envelope
  // calculated above, since the envelope's absolute size and position can vary
  // wildly depending on the client's definition of stroke space.
  const float x_offset = stroke_space_bounds.XMin();
  const float x_scale = ComputePositionScale(
      x_offset, stroke_space_bounds.XMax(), kInverseEnvelopeXScale);
  CodedNumericRun* x_stroke_space = input_proto.mutable_x_stroke_space();
  x_stroke_space->set_scale(x_scale);
  x_stroke_space->set_offset(x_offset);
  x_stroke_space->mutable_deltas()->Clear();
  x_stroke_space->mutable_deltas()->Reserve(input_batch.Size());

  const float y_offset = stroke_space_bounds.YMin();
  const float y_scale = ComputePositionScale(
      y_offset, stroke_space_bounds.YMax(), kInverseEnvelopeYScale);
  CodedNumericRun* y_stroke_space = input_proto.mutable_y_stroke_space();
  y_stroke_space->set_scale(y_scale);
  y_stroke_space->set_offset(y_offset);
  y_stroke_space->mutable_deltas()->Clear();
  y_stroke_space->mutable_deltas()->Reserve(input_batch.Size());

  // In most cases, we can use a fixed offset/scale for time, since the
  // stroke-relative input times should always start at zero, and in practice
  // will almost always have an upper bound somewhere within a fraction of a
  // second to a minute (i.e. a variation of a couple of orders of magnitude at
  // most, rather than an arbitrary number).
  //
  // However, if for some reason the maximum time value is larger than expected,
  // we need to calculate a less-precise scaling factor to prevent float-to-int
  // conversion from overflowing.  (Using INT_MAX in the below calculation
  // doesn't prevent the overflow problem because of float rounding, so instead
  // we use INT_MAX/2 to give ourselves some headroom there.)
  float inverse_time_scale =
      elapsed_time_seconds_max > 0.f
          ? std::fmin(
                kDefaultInverseTimeScale,
                static_cast<float>(std::numeric_limits<int32_t>::max() / 2) /
                    elapsed_time_seconds_max)
          : kDefaultInverseTimeScale;
  CodedNumericRun* elapsed_time_seconds =
      input_proto.mutable_elapsed_time_seconds();
  elapsed_time_seconds->set_scale(1.f / inverse_time_scale);
  elapsed_time_seconds->clear_offset();
  elapsed_time_seconds->mutable_deltas()->Clear();
  elapsed_time_seconds->mutable_deltas()->Reserve(input_batch.Size());

  // If the input_batch doesn't have pressure data, then we can omit pressure
  // data from the CodedStrokeInputBatch, clearing possible existing data.
  // Otherwise, set up for recording the pressure data.
  CodedNumericRun* pressure = nullptr;
  if (!input_batch.HasPressure()) {
    input_proto.clear_pressure();
  } else {
    pressure = input_proto.mutable_pressure();
    // Pressure values always range from 0 to 1, so we can just use a fixed
    // offset/scale for the CodedNumericRun.
    pressure->set_scale(1.f / kInversePressureScale);
    pressure->clear_offset();
    pressure->mutable_deltas()->Clear();
    pressure->mutable_deltas()->Reserve(input_batch.Size());
  }

  // If the input_batch doesn't have tilt data, then we can omit tilt
  // data from the CodedStrokeInputBatch, clearing possible existing data.
  // Otherwise, set up for recording the tilt data.
  CodedNumericRun* tilt = nullptr;
  if (!input_batch.HasTilt()) {
    input_proto.clear_tilt();
  } else {
    tilt = input_proto.mutable_tilt();
    // Tilt values always range from 0 to pi/2, so we can just use a fixed
    // offset/scale for the CodedNumericRun.
    tilt->set_scale(1.f / kInverseTiltScale);
    tilt->clear_offset();
    tilt->mutable_deltas()->Clear();
    tilt->mutable_deltas()->Reserve(input_batch.Size());
  }

  // If the input_batch doesn't have orientation data, then we can omit
  // orientation data from the CodedStrokeInputBatch, clearing possible existing
  // data. Otherwise, set up for recording the orientation data.
  CodedNumericRun* orientation = nullptr;
  if (!input_batch.HasOrientation()) {
    input_proto.clear_orientation();
  } else {
    orientation = input_proto.mutable_orientation();
    // Orientation values always range from 0 to 2pi, so we can just use a fixed
    // offset/scale for the CodedNumericRun.
    orientation->set_scale(1.f / kInverseOrientationScale);
    orientation->clear_offset();
    orientation->mutable_deltas()->Clear();
    orientation->mutable_deltas()->Reserve(input_batch.Size());
  }

  // If the input_batch doesn't have barrel twist data, then we can omit
  // barrel twist data from the CodedStrokeInputBatch, clearing possible
  // existing data. Otherwise, set up for recording the barrel twist data.
  CodedNumericRun* barrel_twist = nullptr;
  if (!input_batch.HasBarrelTwist()) {
    input_proto.clear_barrel_twist();
  } else {
    barrel_twist = input_proto.mutable_barrel_twist();
    // Barrel twist values always range from 0 to 2pi, so we can just use a
    // fixed offset/scale for the CodedNumericRun.
    barrel_twist->set_scale(1.f / kInverseBarrelTwistScale);
    barrel_twist->clear_offset();
    barrel_twist->mutable_deltas()->Clear();
    barrel_twist->mutable_deltas()->Reserve(input_batch.Size());
  }

  // Make another pass over the input data, delta-encoding the positions and
  // times for the input points and, where applicable, pressure, tilt,
  // orientation, and barrel twist.
  int last_int_x = 0;
  int last_int_y = 0;
  int32_t last_int_time = 0;
  int last_int_pressure = 0;
  int last_int_tilt = 0;
  int last_int_orientation = 0;
  int last_int_barrel_twist = 0;
  for (auto input : input_batch) {
    int int_x = ToQuantizedOffsetInt(input.position.x, x_offset, x_scale);
    int int_y = ToQuantizedOffsetInt(input.position.y, y_offset, y_scale);
    x_stroke_space->add_deltas(int_x - last_int_x);
    y_stroke_space->add_deltas(int_y - last_int_y);
    last_int_x = int_x;
    last_int_y = int_y;

    int32_t int_time =
        ToQuantizedInt(input.elapsed_time.ToSeconds(), inverse_time_scale);
    elapsed_time_seconds->add_deltas(int_time - last_int_time);
    last_int_time = int_time;

    if (input_batch.HasPressure()) {
      int int_pressure = ToQuantizedInt(input.pressure, kInversePressureScale);
      pressure->add_deltas(int_pressure - last_int_pressure);
      last_int_pressure = int_pressure;
    }
    if (input_batch.HasTilt()) {
      int int_tilt =
          ToQuantizedInt(input.tilt.ValueInRadians(), kInverseTiltScale);
      tilt->add_deltas(int_tilt - last_int_tilt);
      last_int_tilt = int_tilt;
    }
    if (input_batch.HasOrientation()) {
      int int_orientation = ToQuantizedInt(input.orientation.ValueInRadians(),
                                           kInverseOrientationScale);
      orientation->add_deltas(int_orientation - last_int_orientation);
      last_int_orientation = int_orientation;
    }
    if (input_batch.HasBarrelTwist()) {
      int int_barrel_twist = ToQuantizedInt(input.barrel_twist.ValueInRadians(),
                                            kInverseBarrelTwistScale);
      barrel_twist->add_deltas(int_barrel_twist - last_int_barrel_twist);
      last_int_barrel_twist = int_barrel_twist;
    }
  }

  input_proto.set_tool_type(ToProtoToolType(input_batch.GetToolType()));
  if (std::optional<PhysicalDistance> stroke_unit_length =
          input_batch.GetStrokeUnitLength();
      stroke_unit_length.has_value()) {
    input_proto.set_stroke_unit_length_in_centimeters(
        stroke_unit_length->ToCentimeters());
  }
  input_proto.set_noise_seed(input_batch.GetNoiseSeed());
}

absl::StatusOr<StrokeInputBatch> DecodeStrokeInputBatch(
    const CodedStrokeInputBatch& input_proto) {
  ABSL_ASSIGN_OR_RETURN(auto range, DecodeStrokeInputBatchProto(input_proto));
  StrokeInputBatch batch;
  if (!range.empty()) {
    batch.Reserve(input_proto.x_stroke_space().deltas_size(), *range.begin());
  }
  for (const StrokeInput& input : range) {
    if (!batch.IsEmpty()) {
      StrokeInput previous = batch.Last();
      if (input.position == previous.position &&
          input.elapsed_time == previous.elapsed_time) {
        continue;
      }
    }
    ABSL_RETURN_IF_ERROR(batch.Append(input));
  }
  batch.SetNoiseSeed(input_proto.noise_seed());
  return batch;
}

}  // namespace ink

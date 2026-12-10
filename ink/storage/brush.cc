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

#include "ink/storage/brush.h"

#include <cstdint>
#include <functional>
#include <initializer_list>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "absl/container/inlined_vector.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_behavior.h"
#include "ink/brush/brush_coat.h"
#include "ink/brush/brush_family.h"
#include "ink/brush/brush_paint.h"
#include "ink/brush/brush_tip.h"
#include "ink/brush/internal/brush_family_internal_accessor.h"
#include "ink/brush/version.h"
#include "ink/geometry/angle.h"
#include "ink/geometry/vec.h"
#include "ink/storage/color.h"
#include "ink/storage/internal/brush_behavior.h"
#include "ink/storage/internal/brush_paint.h"
#include "ink/storage/proto/brush.pb.h"
#include "ink/storage/proto/brush_family.pb.h"
#include "ink/types/duration.h"

namespace ink {
namespace {

void EncodeBrushFamilyInputModel(
    const BrushFamily::PassthroughModel& model,
    proto::BrushFamily::InputModel& model_proto_out) {
  model_proto_out.mutable_passthrough_model();  // no fields to set
}

void EncodeBrushFamilyInputModel(
    const BrushFamily::SlidingWindowModel& model,
    proto::BrushFamily::InputModel& model_proto_out) {
  proto::BrushFamily::SlidingWindowModel* sliding_window_model =
      model_proto_out.mutable_sliding_window_model();
  sliding_window_model->set_window_size_seconds(model.window_size.ToSeconds());
  sliding_window_model->set_experimental_upsampling_period_seconds(
      model.upsampling_period.ToSeconds());
}

void EncodeBrushFamilyInputModel(
    const BrushFamily::InputModel& input_model,
    proto::BrushFamily::InputModel& model_proto_out) {
  std::visit(
      [&model_proto_out](const auto& model) {
        EncodeBrushFamilyInputModel(model, model_proto_out);
      },
      input_model);
}

absl::StatusOr<BrushFamily::InputModel> DecodeBrushFamilyInputModel(
    const proto::BrushFamily::InputModel& model_proto) {
  switch (model_proto.input_model_case()) {
    case proto::BrushFamily::InputModel::kPassthroughModel:
      return BrushFamily::PassthroughModel{};
    case proto::BrushFamily::InputModel::kSlidingWindowModel:
      return BrushFamily::SlidingWindowModel{
          .window_size = Duration32::Seconds(
              model_proto.sliding_window_model().window_size_seconds()),
          .upsampling_period = Duration32::Seconds(
              model_proto.sliding_window_model()
                  .experimental_upsampling_period_seconds()),
      };
    case proto::BrushFamily::InputModel::INPUT_MODEL_NOT_SET:
      break;
  }
  // If no input model is set, then either this brush proto is so old that it
  // predates the input model field, or it is using an older input model that
  // was later deprecated and removed. Either way, rather than reject the proto
  // and render the brush unloadable, just use the default input model.
  return BrushFamily::DefaultInputModel();
}

void EncodeBrushCoatAtVersion(
    Version version, const BrushCoat& coat,
    const EncodedTextureIdProvider& get_encoded_texture_id,
    proto::BrushCoat& coat_proto_out) {
  EncodeBrushTip(coat.tip, *coat_proto_out.mutable_tip());
  coat_proto_out.mutable_paint_preferences()->Clear();
  coat_proto_out.mutable_paint_preferences()->Reserve(
      coat.paint_preferences.size());
  for (const BrushPaint& paint : coat.paint_preferences) {
    storage_internal::EncodeBrushPaintAtVersion(
        version, paint, get_encoded_texture_id,
        *coat_proto_out.add_paint_preferences());
  }
}

}  // namespace

void EncodeBrushBehaviorNode(const BrushBehavior::Node& node,
                             proto::BrushBehavior::Node& node_proto_out) {
  storage_internal::EncodeBrushBehaviorNode(node, node_proto_out);
}

absl::StatusOr<BrushBehavior::Node> DecodeBrushBehaviorNode(
    const proto::BrushBehavior::Node& node_proto) {
  return storage_internal::DecodeBrushBehaviorNode(node_proto);
}

void EncodeBrushPaint(const BrushPaint& paint,
                      proto::BrushPaint& paint_proto_out) {
  Version version = brush_internal::CalculateMinimumRequiredVersion(paint);
  storage_internal::EncodeBrushPaintAtVersion(
      version, paint, storage_internal::DefaultEncodedTextureIdProvider,
      paint_proto_out);
}

absl::StatusOr<BrushPaint> DecodeBrushPaint(
    const proto::BrushPaint& paint_proto,
    ClientTextureIdProvider get_client_texture_id) {
  return storage_internal::DecodeBrushPaint(paint_proto, get_client_texture_id);
}

void EncodeBrushTip(const BrushTip& tip, proto::BrushTip& tip_proto_out) {
  tip_proto_out.set_scale_x(tip.scale.x);
  tip_proto_out.set_scale_y(tip.scale.y);
  tip_proto_out.set_corner_rounding(tip.corner_rounding);
  tip_proto_out.set_slant_radians(tip.slant.ValueInRadians());
  tip_proto_out.set_pinch(tip.pinch);
  tip_proto_out.set_rotation_radians(tip.rotation.ValueInRadians());
  tip_proto_out.set_particle_gap_distance_scale(
      tip.particle_gap_distance_scale);
  tip_proto_out.set_particle_gap_duration_seconds(
      tip.particle_gap_duration.ToSeconds());

  tip_proto_out.mutable_behaviors()->Clear();
  tip_proto_out.mutable_behaviors()->Reserve(tip.behaviors.size());
  for (const BrushBehavior& behavior : tip.behaviors) {
    EncodeBrushBehavior(behavior, *tip_proto_out.add_behaviors());
  }
}

absl::StatusOr<BrushTip> DecodeBrushTip(const proto::BrushTip& tip_proto) {
  std::vector<BrushBehavior> behaviors;
  behaviors.reserve(tip_proto.behaviors_size());
  for (const proto::BrushBehavior& behavior_proto : tip_proto.behaviors()) {
    ABSL_ASSIGN_OR_RETURN(BrushBehavior behavior,
                          DecodeBrushBehavior(behavior_proto));
    behaviors.push_back(std::move(behavior));
  }
  BrushTip tip = {.behaviors = std::move(behaviors)};
  if (tip_proto.has_scale_x()) {
    tip.scale.x = tip_proto.scale_x();
  }
  if (tip_proto.has_scale_y()) {
    tip.scale.y = tip_proto.scale_y();
  }
  if (tip_proto.has_corner_rounding()) {
    tip.corner_rounding = tip_proto.corner_rounding();
  }
  if (tip_proto.has_slant_radians()) {
    tip.slant = Angle::Radians(tip_proto.slant_radians());
  }
  if (tip_proto.has_pinch()) {
    tip.pinch = tip_proto.pinch();
  }
  if (tip_proto.has_rotation_radians()) {
    tip.rotation = Angle::Radians(tip_proto.rotation_radians());
  }
  if (tip_proto.has_particle_gap_distance_scale()) {
    tip.particle_gap_distance_scale = tip_proto.particle_gap_distance_scale();
  }
  if (tip_proto.has_particle_gap_duration_seconds()) {
    tip.particle_gap_duration =
        Duration32::Seconds(tip_proto.particle_gap_duration_seconds());
  }
  ABSL_RETURN_IF_ERROR(brush_internal::ValidateBrushTip(tip));
  return tip;
}

void EncodeBrushBehavior(const BrushBehavior& behavior,
                         proto::BrushBehavior& behavior_proto_out) {
  storage_internal::EncodeBrushBehavior(behavior, behavior_proto_out);
}

absl::StatusOr<BrushBehavior> DecodeBrushBehavior(
    const proto::BrushBehavior& behavior_proto) {
  return storage_internal::DecodeBrushBehavior(behavior_proto);
}

void EncodeBrushCoat(const BrushCoat& coat, proto::BrushCoat& coat_proto_out) {
  Version version = brush_internal::CalculateMinimumRequiredVersion(coat);
  EncodeBrushCoatAtVersion(version, coat,
                           storage_internal::DefaultEncodedTextureIdProvider,
                           coat_proto_out);
}

absl::StatusOr<BrushCoat> DecodeBrushCoat(
    const proto::BrushCoat& coat_proto,
    ClientTextureIdProvider get_client_texture_id) {
  ABSL_ASSIGN_OR_RETURN(BrushTip tip, DecodeBrushTip(coat_proto.tip()));

  absl::InlinedVector<BrushPaint, 1> paint_preferences;
  paint_preferences.reserve(coat_proto.paint_preferences_size());
  for (const proto::BrushPaint& paint_proto : coat_proto.paint_preferences()) {
    ABSL_ASSIGN_OR_RETURN(BrushPaint paint,
                          DecodeBrushPaint(paint_proto, get_client_texture_id));
    paint_preferences.push_back(std::move(paint));
  }

  if (paint_preferences.empty()) {
    paint_preferences.push_back(BrushPaint{});
  }

  auto coat = BrushCoat{.tip = std::move(tip),
                        .paint_preferences = std::move(paint_preferences)};
  ABSL_RETURN_IF_ERROR(brush_internal::ValidateBrushCoat(coat));
  return coat;
}

void EncodeBrushFamilyTextureMap(
    const BrushFamily& family,
    google::protobuf::Map<std::string, std::string>& texture_id_to_bitmap_out,
    TextureBitmapProvider get_bitmap,
    EncodedTextureIdProvider get_encoded_texture_id) {
  texture_id_to_bitmap_out.clear();
  // The set of texture ids for which we have already called get_bitmap().
  absl::flat_hash_set<std::string> seen_ids;
  for (const BrushCoat& coat : family.GetCoats()) {
    for (const BrushPaint& paint : coat.paint_preferences) {
      for (const BrushPaint::TextureLayer& layer : paint.texture_layers) {
        const std::string& client_texture_id = std::visit(
            [](const auto& layer) { return layer.client_texture_id; }, layer);
        if (seen_ids.find(client_texture_id) != seen_ids.end()) {
          continue;
        }

        std::optional<std::string> bitmap = get_bitmap(client_texture_id);
        seen_ids.insert(client_texture_id);
        if (!bitmap.has_value()) {
          continue;
        }

        texture_id_to_bitmap_out.insert(
            {get_encoded_texture_id(client_texture_id), *bitmap});
      }
    }
  }
}

namespace {

// Explicitly does not inspect `opaque_decoded_proto_bytes_with_fallbacks`.
// Nor does it populate `newer_brush_families`. This is the responsibility of
// the caller, either `EncodeBrushFamily` or `EncodeMultipleBrushFamilies`.
void EncodeSingleBrushFamily(const BrushFamily& family,
                             proto::BrushFamily& family_proto_out,
                             TextureBitmapProvider get_bitmap,
                             EncodedTextureIdProvider get_encoded_texture_id) {
  family_proto_out.Clear();

  // kDevelopment brush families are not portable. It is OK to serialize them,
  // though, since they cannot be deserialized without opting in to the risk via
  // `max_version`. Consumers of the serialization format may
  // choose to accept development versions (with undefined behavior) or not.
  Version version = family.CalculateMinimumRequiredVersion();
  family_proto_out.set_min_version(version.value());

  EncodeBrushFamilyTextureMap(family,
                              *family_proto_out.mutable_texture_id_to_bitmap(),
                              get_bitmap, get_encoded_texture_id);
  absl::Span<const BrushCoat> coats = family.GetCoats();
  family_proto_out.mutable_coats()->Reserve(coats.size());
  for (const BrushCoat& coat : coats) {
    EncodeBrushCoatAtVersion(version, coat, get_encoded_texture_id,
                             *family_proto_out.add_coats());
  }

  EncodeBrushFamilyInputModel(family.GetInputModel(),
                              *family_proto_out.mutable_input_model());

  const BrushFamily::Metadata& metadata = family.GetMetadata();
  if (!metadata.client_brush_family_id.empty()) {
    family_proto_out.set_client_brush_family_id(
        metadata.client_brush_family_id);
  }
  if (!metadata.developer_comment.empty()) {
    family_proto_out.set_developer_comment(metadata.developer_comment);
  }
}

template <typename T>
void EncodeMultipleBrushFamiliesInternal(
    const std::vector<T>& families, proto::BrushFamily& family_proto_out,
    TextureBitmapProvider get_bitmap,
    EncodedTextureIdProvider get_encoded_texture_id) {
  if (families.empty()) {
    return;
  }
  // First, serialize all the brush families into a vector of protos.
  std::vector<proto::BrushFamily> family_protos;
  family_protos.reserve(families.size());
  absl::flat_hash_set<int32_t> seen_versions;
  for (const BrushFamily& family : families) {
    int32_t version = family.CalculateMinimumRequiredVersion().value();
    if (!seen_versions.insert(version).second) {
      // Skip duplicate versions.
      continue;
    }

    proto::BrushFamily family_proto;
    EncodeSingleBrushFamily(family, family_proto, get_bitmap,
                            get_encoded_texture_id);
    family_protos.push_back(std::move(family_proto));
  }
  // Find the lowest versioned brush family, and pack the others into its
  // `newer_brush_families` field, in order from lowest to highest version.
  // Decoding does not depend on the order, but sorting ensures that a given set
  // of brush families will always be serialized in exactly the same way.
  absl::c_sort(family_protos,
               [](const proto::BrushFamily& a, const proto::BrushFamily& b) {
                 return a.min_version() < b.min_version();
               });
  family_proto_out = family_protos[0];
  for (const proto::BrushFamily& family_proto : family_protos) {
    // Don't pack the top-level brush family into itself.
    if (family_proto.min_version() == family_proto_out.min_version()) {
      continue;
    }
    *family_proto_out.add_newer_brush_families() = family_proto;
  }
}

}  // namespace

void EncodeMultipleBrushFamilies(
    const std::vector<std::reference_wrapper<const BrushFamily>>& families,
    proto::BrushFamily& family_proto_out, TextureBitmapProvider get_bitmap,
    EncodedTextureIdProvider get_encoded_texture_id) {
  EncodeMultipleBrushFamiliesInternal(families, family_proto_out, get_bitmap,
                                      get_encoded_texture_id);
}

void EncodeMultipleBrushFamilies(
    const std::vector<BrushFamily>& families,
    proto::BrushFamily& family_proto_out, TextureBitmapProvider get_bitmap,
    EncodedTextureIdProvider get_encoded_texture_id) {
  EncodeMultipleBrushFamiliesInternal(families, family_proto_out, get_bitmap,
                                      get_encoded_texture_id);
}

// Having an overload for initializer_list avoids an ambiguous overload when
// this function is called with an initializer list of BrushFamilies.
void EncodeMultipleBrushFamilies(
    std::initializer_list<std::reference_wrapper<const BrushFamily>> families,
    proto::BrushFamily& family_proto_out, TextureBitmapProvider get_bitmap,
    EncodedTextureIdProvider get_encoded_texture_id) {
  EncodeMultipleBrushFamiliesInternal(
      std::vector<std::reference_wrapper<const BrushFamily>>(families),
      family_proto_out, get_bitmap, get_encoded_texture_id);
}

void EncodeBrushFamily(const BrushFamily& family,
                       proto::BrushFamily& family_proto_out,
                       TextureBitmapProvider get_bitmap,
                       EncodedTextureIdProvider get_encoded_texture_id) {
  // The stored proto already contains the texture IDs (and bitmaps) that the
  // family was decoded with, so it is written as-is, without calling either
  // callback.
  if (family.HasFallbacks() &&
      family_proto_out.ParseFromString(
          BrushFamilyInternalAccessor::GetOpaqueDecodedProtoBytesWithFallbacks(
              family))) {
    return;
  }
  EncodeSingleBrushFamily(family, family_proto_out, get_bitmap,
                          get_encoded_texture_id);
}

namespace {

absl::StatusOr<std::vector<BrushCoat>> DecodeBrushFamilyCoats(
    const proto::BrushFamily& family_proto,
    ClientTextureIdProvider get_client_texture_id) {
  std::vector<BrushCoat> coats;

  coats.reserve(family_proto.coats_size());
  for (const proto::BrushCoat& coat_proto : family_proto.coats()) {
    ABSL_ASSIGN_OR_RETURN(BrushCoat coat,
                          DecodeBrushCoat(coat_proto, get_client_texture_id));
    coats.push_back(std::move(coat));
  }
  return coats;
}

// Explicitly does not inspect `newer_brush_families`. This is the
// responsibility of the caller, either `DecodeBrushFamily` or
// `DecodeMultipleBrushFamilies`.
absl::StatusOr<BrushFamily> DecodeSingleBrushFamily(
    const proto::BrushFamily& family_proto,
    ClientTextureIdProviderAndBitmapReceiver get_client_texture_id,
    Version max_version) {
  // Check that the BrushFamily proto is compatible with the current library
  // version.
  if (family_proto.has_min_version()) {
    // The decoded version is not saved anywhere; we only care whether it's
    // compatible with the current library version or not when deserializing.
    if (family_proto.min_version() > max_version.value()) {
      return absl::InvalidArgumentError(
          absl::StrCat("Version must be less than or equal to ",
                       max_version.ToFormattedString(), ", but was ",
                       family_proto.min_version()));
    }
  }

  // ID map that also serves as a record of the IDs for which we've already
  // called `get_client_texture_id`.
  absl::flat_hash_map<std::string, std::string> old_to_new_id = {};

  ClientTextureIdProvider texture_callback =
      [&family_proto, &old_to_new_id, &get_client_texture_id](
          absl::string_view old_id) -> absl::StatusOr<std::string> {
    if (auto it = old_to_new_id.find(old_id); it != old_to_new_id.end()) {
      // No need to call `get_client_texture_id` again.
      return it->second;
    }

    absl::StatusOr<std::string> new_id_or;
    if (auto bitmap_it = family_proto.texture_id_to_bitmap().find(old_id);
        bitmap_it != family_proto.texture_id_to_bitmap().end()) {
      new_id_or = get_client_texture_id(old_id, bitmap_it->second);
    } else {
      new_id_or = get_client_texture_id(old_id, std::string());
    }
    ABSL_ASSIGN_OR_RETURN(std::string new_id, new_id_or);
    old_to_new_id.insert({std::string(old_id), new_id});
    return new_id;
  };

  ABSL_ASSIGN_OR_RETURN(std::vector<BrushCoat> coats,
                        DecodeBrushFamilyCoats(family_proto, texture_callback));

  ABSL_ASSIGN_OR_RETURN(
      BrushFamily::InputModel input_model,
      DecodeBrushFamilyInputModel(family_proto.input_model()));

  BrushFamily::Metadata metadata = {
      .client_brush_family_id = family_proto.client_brush_family_id(),
      .developer_comment = family_proto.developer_comment(),
  };

  // BrushFamily::Create() validates the BrushFamily.
  return BrushFamily::Create(absl::MakeConstSpan(coats), input_model, metadata);
}

}  // namespace

absl::StatusOr<BrushFamily> DecodeBrushFamily(
    const proto::BrushFamily& family_proto, Version max_version) {
  return DecodeBrushFamily(
      family_proto,
      storage_internal::DefaultClientTextureIdProviderAndBitmapReceiver,
      max_version);
}

absl::StatusOr<BrushFamily> DecodeBrushFamily(
    const proto::BrushFamily& family_proto,
    ClientTextureIdProviderAndBitmapReceiver get_client_texture_id,
    Version max_version) {
  // Check the versions of all available brush families, and decode the
  // highest compatible version. If none are compatible, return an error.
  // If the highest compatible version cannot be deserialized, return the
  // status from that attempt.
  const proto::BrushFamily* best_supported_family_proto = &family_proto;
  for (const proto::BrushFamily& family : family_proto.newer_brush_families()) {
    if (family.min_version() <= max_version.value() &&
        family.min_version() > best_supported_family_proto->min_version()) {
      best_supported_family_proto = &family;
    }
  }
  absl::StatusOr<BrushFamily> best_supported_family = DecodeSingleBrushFamily(
      *best_supported_family_proto, get_client_texture_id, max_version);
  if (best_supported_family.ok() &&
      !std::empty(family_proto.newer_brush_families())) {
    BrushFamilyInternalAccessor::SetOpaqueDecodedProtoBytesWithFallbacks(
        family_proto.SerializeAsString(), *best_supported_family);
  }
  return best_supported_family;
}

absl::StatusOr<std::vector<BrushFamily>> DecodeMultipleBrushFamilies(
    const proto::BrushFamily& family_proto, Version max_version) {
  return DecodeMultipleBrushFamilies(
      family_proto,
      storage_internal::DefaultClientTextureIdProviderAndBitmapReceiver,
      max_version);
}

absl::StatusOr<std::vector<BrushFamily>> DecodeMultipleBrushFamilies(
    const proto::BrushFamily& family_proto,
    ClientTextureIdProviderAndBitmapReceiver get_client_texture_id,
    Version max_version) {
  // Deserialize all of the brush families.
  std::vector<BrushFamily> brush_families;
  brush_families.reserve(family_proto.newer_brush_families_size() + 1);

  // The top-level brush family.
  ABSL_ASSIGN_OR_RETURN(BrushFamily family,
                        DecodeSingleBrushFamily(
                            family_proto, get_client_texture_id, max_version));
  brush_families.push_back(std::move(family));

  // And the nested ones.
  for (const proto::BrushFamily& newer_family_proto :
       family_proto.newer_brush_families()) {
    ABSL_ASSIGN_OR_RETURN(
        BrushFamily newer_family,
        DecodeSingleBrushFamily(newer_family_proto, get_client_texture_id,
                                max_version));
    brush_families.push_back(std::move(newer_family));
  }
  return brush_families;
}

void EncodeBrush(const Brush& brush, proto::Brush& brush_proto_out,
                 TextureBitmapProvider get_bitmap,
                 EncodedTextureIdProvider get_encoded_texture_id) {
  EncodeColor(brush.GetColor(), *brush_proto_out.mutable_color());
  brush_proto_out.set_size_stroke_space(brush.GetSize());
  brush_proto_out.set_epsilon_stroke_space(brush.GetEpsilon());
  EncodeBrushFamily(brush.GetFamily(), *brush_proto_out.mutable_brush_family(),
                    get_bitmap, get_encoded_texture_id);
}

absl::StatusOr<Brush> DecodeBrush(const proto::Brush& brush_proto,
                                  Version max_version) {
  return DecodeBrush(
      brush_proto,
      storage_internal::DefaultClientTextureIdProviderAndBitmapReceiver,
      max_version);
}

absl::StatusOr<Brush> DecodeBrush(
    const proto::Brush& brush_proto,
    ClientTextureIdProviderAndBitmapReceiver get_client_texture_id,
    Version max_version) {
  ABSL_ASSIGN_OR_RETURN(BrushFamily brush_family,
                        DecodeBrushFamily(brush_proto.brush_family(),
                                          get_client_texture_id, max_version));
  // Brush::Create() validates the brush.
  return Brush::Create(
      std::move(brush_family), DecodeColor(brush_proto.color()),
      brush_proto.size_stroke_space(), brush_proto.epsilon_stroke_space());
}

}  // namespace ink

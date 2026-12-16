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

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "fuzztest/fuzztest.h"
#include "absl/container/flat_hash_set.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/time/time.h"
#include "ink/brush/brush.h"
#include "ink/brush/brush_behavior.h"
#include "ink/brush/brush_family.h"
#include "ink/brush/brush_paint.h"
#include "ink/brush/brush_tip.h"
#include "ink/brush/color_function.h"
#include "ink/brush/fuzz_domains.h"
#include "ink/brush/internal/brush_family_internal_accessor.h"
#include "ink/brush/type_matchers.h"
#include "ink/brush/version.h"
#include "ink/geometry/angle.h"
#include "ink/storage/brush.h"
#include "ink/storage/proto/brush.pb.h"
#include "ink/storage/proto/brush_family.pb.h"
#include "ink/storage/proto/options.pb.h"
#include "ink/storage/proto_matchers.h"
#include "ink/types/duration.h"
#include "google/protobuf/descriptor.h"
#include "google/protobuf/message.h"
#include "google/protobuf/text_format.h"

// Undefine macro that may have been introduced by Windows headers which
// clashes with Reflection::GetMessage.
#ifdef GetMessage
#undef GetMessage
#endif

namespace ink {
namespace {

using ::absl_testing::IsOk;
using ::absl_testing::IsOkAndHolds;
using ::absl_testing::StatusIs;
using ::google::protobuf::Descriptor;
using ::google::protobuf::EnumDescriptor;
using ::google::protobuf::EnumValueDescriptor;
using ::google::protobuf::FieldDescriptor;
using ::google::protobuf::Message;
using ::google::protobuf::Reflection;
using ::google::protobuf::TextFormat;
using ::testing::AllOf;
using ::testing::ElementsAre;
using ::testing::Eq;
using ::testing::Field;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::Le;
using ::testing::Property;
using ::testing::SizeIs;
using ::testing::UnorderedElementsAreArray;

constexpr absl::string_view kTestTextureId1 = "test-texture-one";
constexpr absl::string_view kTestTextureId2 = "test-texture-two";

TEST(BrushFamilyVersioningTest,
     EncodeDecodeAnimatedStampingTextureRequiresDevelopmentVersion) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{.particle_gap_distance_scale = 1},
      BrushPaint{
          .texture_layers = {BrushPaint::StampingTexture{
              .client_texture_id = std::string(kTestTextureId1),
              .animation_frames = 6,
              .animation_rows = 2,
              .animation_columns = 3,
              .animation_duration = absl::Milliseconds(500),
              .animation_repeat_mode =
                  BrushPaint::AnimationRepeatMode::kReverse,
              .blend_mode = BrushPaint::BlendMode::kSrcIn,
          }},
      });
  ASSERT_THAT(family, IsOk());

  proto::BrushFamily family_proto;
  EncodeBrushFamily(*family, family_proto);
  EXPECT_EQ(family_proto.min_version(), Version::kDevelopment().value());
  EXPECT_THAT(DecodeBrushFamily(family_proto),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("Version must be less than or equal to")));
  EXPECT_THAT(DecodeBrushFamily(family_proto, Version::kDevelopment()),
              IsOkAndHolds(BrushFamilyEq(*family)));
}

TEST(BrushFamilyVersioningTest,
     EncodeDecodePaintAnimationProgressOffsetTargetRequiresDevelopmentVersion) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{
          .behaviors = {BrushBehavior{{
              BrushBehavior::SourceNode{
                  .source = BrushBehavior::Source::kNormalizedPressure,
                  .source_out_of_range_behavior =
                      BrushBehavior::OutOfRange::kClamp,
                  .source_value_range = {0, 1},
              },
              BrushBehavior::TargetNode{
                  .target =
                      BrushBehavior::Target::kPaintAnimationProgressOffset,
                  .target_modifier_range = {0, 1},
              },
          }}},
      },
      BrushPaint{});
  ASSERT_THAT(family, IsOk());

  proto::BrushFamily family_proto;
  EncodeBrushFamily(*family, family_proto);
  EXPECT_EQ(family_proto.min_version(), Version::kDevelopment().value());
  EXPECT_THAT(DecodeBrushFamily(family_proto),
              StatusIs(absl::StatusCode::kInvalidArgument,
                       HasSubstr("Version must be less than or equal to")));
  EXPECT_THAT(DecodeBrushFamily(family_proto, Version::kDevelopment()),
              IsOkAndHolds(BrushFamilyEq(*family)));
}

void EncodeDecodeMultipleBrushFamiliesRoundTrip(
    const std::vector<BrushFamily>& families_in) {
  // Filter out duplicate versions.
  absl::flat_hash_set<int32_t> seen_versions;
  std::vector<BrushFamily> families_in_filtered;
  for (const BrushFamily& family : families_in) {
    int32_t version = family.CalculateMinimumRequiredVersion().value();
    if (seen_versions.contains(version)) {
      continue;
    }
    seen_versions.insert(version);
    families_in_filtered.push_back(family);
  }
  // We can pass in all the families, or just the filtered ones, and the
  // result should be the same.
  proto::BrushFamily family_proto_in;
  EncodeMultipleBrushFamilies(families_in, family_proto_in);
  proto::BrushFamily family_proto_in_filtered;
  EncodeMultipleBrushFamilies(families_in_filtered, family_proto_in_filtered);
  EXPECT_THAT(family_proto_in_filtered, EqualsProto(family_proto_in));
  EXPECT_THAT(family_proto_in_filtered.newer_brush_families(),
              SizeIs(families_in_filtered.size() - 1));

  // Fuzz tests will generate brushes with development versions, so
  // max_version must be kDevelopment.
  absl::StatusOr<std::vector<BrushFamily>> families_out =
      DecodeMultipleBrushFamilies(family_proto_in, Version::kDevelopment());
  // Compare against the filtered families, as encoding will skip duplicates.
  std::vector<::testing::Matcher<BrushFamily>> families_in_filtered_matchers;
  for (const BrushFamily& family : families_in_filtered) {
    families_in_filtered_matchers.push_back(BrushFamilyEq(family));
  }
  ASSERT_THAT(
      families_out,
      IsOkAndHolds(UnorderedElementsAreArray(families_in_filtered_matchers)));

  proto::BrushFamily family_proto_out;
  EncodeMultipleBrushFamilies(*families_out, family_proto_out);
  EXPECT_THAT(family_proto_out, EqualsProto(family_proto_in));

  // Now round trip using fallbacks, if possible.
  if (families_in_filtered.size() > 1) {
    for (const BrushFamily& f : families_in_filtered) {
      absl::StatusOr<BrushFamily> out = DecodeBrushFamily(
          family_proto_out, f.CalculateMinimumRequiredVersion());
      ASSERT_THAT(
          out, IsOkAndHolds(AllOf(BrushFamilyEq(f),
                                  Property(&BrushFamily::HasFallbacks, true))));
      proto::BrushFamily out_proto;
      EncodeBrushFamily(*out, out_proto);
      EXPECT_THAT(out_proto, EqualsProto(family_proto_in));
    }
  } else {
    // If there's only one family, make sure it doesn't have fallbacks.
    EXPECT_THAT(family_proto_out.newer_brush_families(), IsEmpty());
    absl::StatusOr<BrushFamily> out =
        DecodeBrushFamily(family_proto_out, Version::kDevelopment());
    EXPECT_THAT(
        out, IsOkAndHolds(AllOf(BrushFamilyEq(families_in_filtered[0]),
                                Property(&BrushFamily::HasFallbacks, false))));
  }
}
FUZZ_TEST(BrushFamilyVersioningTest, EncodeDecodeMultipleBrushFamiliesRoundTrip)
    .WithDomains(
        fuzztest::NonEmpty(fuzztest::VectorOf(SerializableBrushFamily()))
            .WithMinSize(1)
            .WithMaxSize(10));

void GetMaxProtoVersion(const Message& message, int32_t& max_version_out) {
  const Descriptor* descriptor = message.GetDescriptor();
  if (descriptor->options().HasExtension(ink::proto::message_min_version)) {
    int32_t message_version =
        descriptor->options().GetExtension(ink::proto::message_min_version);
    EXPECT_THAT(message_version, Le(Version::kDevelopment().value()));
    max_version_out = std::max(max_version_out, message_version);
  }

  const Reflection* reflection = message.GetReflection();
  std::vector<const FieldDescriptor*> fields;
  reflection->ListFields(message, &fields);

  for (const auto* field : fields) {
    if (field->options().HasExtension(ink::proto::field_min_version)) {
      // Only check fields which were set to something other than their default
      // value.
      if (!field->is_repeated() && !reflection->HasField(message, field)) {
        continue;
      }
      int32_t field_version =
          field->options().GetExtension(ink::proto::field_min_version);
      EXPECT_THAT(field_version, Le(Version::kDevelopment().value()));
      max_version_out = std::max(max_version_out, field_version);
    }

    if (field->cpp_type() == FieldDescriptor::CPPTYPE_ENUM) {
      if (field->is_repeated()) {
        for (int i = 0; i < reflection->FieldSize(message, field); ++i) {
          const EnumValueDescriptor* enum_value =
              reflection->GetRepeatedEnum(message, field, i);
          if (enum_value->options().HasExtension(
                  ink::proto::enum_value_min_version)) {
            int32_t enum_value_version = enum_value->options().GetExtension(
                ink::proto::enum_value_min_version);
            EXPECT_THAT(enum_value_version,
                        Le(Version::kDevelopment().value()));
            max_version_out = std::max(max_version_out, enum_value_version);
          }
        }
      } else {
        const EnumValueDescriptor* enum_value =
            reflection->GetEnum(message, field);
        if (enum_value->options().HasExtension(
                ink::proto::enum_value_min_version)) {
          int32_t enum_value_version = enum_value->options().GetExtension(
              ink::proto::enum_value_min_version);
          EXPECT_THAT(enum_value_version, Le(Version::kDevelopment().value()));
          max_version_out = std::max(max_version_out, enum_value_version);
        }
      }
    } else if (field->cpp_type() == FieldDescriptor::CPPTYPE_MESSAGE) {
      if (field->is_repeated()) {
        for (int i = 0; i < reflection->FieldSize(message, field); ++i) {
          GetMaxProtoVersion(reflection->GetRepeatedMessage(message, field, i),
                             max_version_out);
        }
      } else {
        GetMaxProtoVersion(reflection->GetMessage(message, field),
                           max_version_out);
      }
    }
  }
}

// Tests that CalculateMinimumRequiredVersion returns the same version as is
// annotated in the proto options corresponding to the messages, fields, and
// enums in the serialized form of the BrushFamily.
void CalculateMinimumRequiredVersionMatchesProtoOptions(
    const BrushFamily& family) {
  // Encoding uses CalculateMinimumRequiredVersion to set the min version.
  proto::BrushFamily family_proto;
  EncodeBrushFamily(family, family_proto);
  int32_t min_version_calculated = family_proto.min_version();
  EXPECT_THAT(min_version_calculated, Le(Version::kDevelopment().value()));

  int32_t min_version_from_options = Version::k0().value();
  GetMaxProtoVersion(family_proto, min_version_from_options);
  // Using reflection, examine the minimum required version of each
  // field/message/enum in the proto, and find the maximum.
  EXPECT_THAT(min_version_calculated, Eq(min_version_from_options));
}
FUZZ_TEST(BrushFamilyVersioningTest,
          CalculateMinimumRequiredVersionMatchesProtoOptions)
    .WithDomains(SerializableBrushFamily());

void CheckMinVersionExistsAndIsValid(
    const Descriptor* descriptor,
    absl::flat_hash_set<const Descriptor*>& visited_messages,
    absl::flat_hash_set<const EnumDescriptor*>& visited_enums) {
  if (visited_messages.contains(descriptor) ||
      descriptor->file()->name() !=
          "third_party/ink/storage/proto/brush_family.proto" ||
      descriptor->options().map_entry()) {
    // Ignore messages that have already been visited, that are not in the brush
    // family proto file, or that are map entries (impossible to add options to,
    // since they are generated by the map field).
    return;
  }
  visited_messages.insert(descriptor);

  EXPECT_TRUE(
      descriptor->options().HasExtension(ink::proto::message_min_version))
      << "Message " << descriptor->full_name()
      << " is missing message_min_version option.";
  int32_t message_version =
      descriptor->options().GetExtension(ink::proto::message_min_version);
  if (message_version != Version::kDevelopment().value()) {
    EXPECT_THAT(message_version, Le(Version::kMaxSupported().value()));
  }

  for (int i = 0; i < descriptor->field_count(); ++i) {
    const FieldDescriptor* field = descriptor->field(i);
    EXPECT_TRUE(field->options().HasExtension(ink::proto::field_min_version))
        << "Field " << field->full_name()
        << " is missing field_min_version option.";
    int32_t field_version =
        field->options().GetExtension(ink::proto::field_min_version);
    if (field_version != Version::kDevelopment().value()) {
      EXPECT_THAT(field_version, Le(Version::kMaxSupported().value()));
    }
    if (field->cpp_type() == FieldDescriptor::CPPTYPE_MESSAGE) {
      CheckMinVersionExistsAndIsValid(field->message_type(), visited_messages,
                                      visited_enums);
    } else if (field->cpp_type() == FieldDescriptor::CPPTYPE_ENUM) {
      const EnumDescriptor* enum_descriptor = field->enum_type();
      if (enum_descriptor->file()->name() !=
          "third_party/ink/storage/proto/brush_family.proto") {
        continue;
      }
      if (visited_enums.contains(enum_descriptor)) continue;
      visited_enums.insert(enum_descriptor);
      for (int j = 0; j < enum_descriptor->value_count(); ++j) {
        const EnumValueDescriptor* enum_value = enum_descriptor->value(j);
        EXPECT_TRUE(enum_value->options().HasExtension(
            ink::proto::enum_value_min_version))
            << "Enum value " << enum_value->full_name()
            << " is missing enum_value_min_version option.";
        int32_t enum_value_version = enum_value->options().GetExtension(
            ink::proto::enum_value_min_version);
        if (enum_value_version != Version::kDevelopment().value()) {
          EXPECT_THAT(enum_value_version, Le(Version::kMaxSupported().value()));
        }
      }
    }
  }
}

TEST(BrushFamilyVersioningTest,
     AllBrushFamilyProtoMessagesFieldsAndEnumsHaveValidMinimumVersion) {
  // Ensure that all BrushFamily proto messages, fields, and
  // enums have a `minimum_version` option set, and it is valid, i.e.
  // less than or equal to Version::kMaxSupported, unless it equal to
  // kDevelopment. This ensures that they are well documented, valid to be
  // loaded, and will be covered by the
  // `CalculateMinimumRequiredVersionMatchesProtoOptions` test.
  absl::flat_hash_set<const Descriptor*> visited_messages;
  absl::flat_hash_set<const EnumDescriptor*> visited_enums;
  CheckMinVersionExistsAndIsValid(proto::BrushFamily::descriptor(),
                                  visited_messages, visited_enums);
}

TEST(BrushFamilyVersioningTest,
     DecodeBrushFamilyFailsWithOutOfRangeMinVersion) {
  // Test with kDevelopment (int32_t max). This is allowed by DecodeBrushFamily
  // only if max_version is set to kDevelopment.
  proto::BrushFamily family_proto;
  family_proto.set_min_version(Version::kDevelopment().value());

  EXPECT_THAT(
      DecodeBrushFamily(family_proto),
      StatusIs(absl::StatusCode::kInvalidArgument,
               absl::StrCat("Version must be less than or equal to ",
                            Version::kMaxSupported().ToFormattedString(),
                            ", but was ",
                            Version::kDevelopment().ToFormattedString())));

  // Now a version as close to Version::kMaxSupported as possible.
  family_proto.set_min_version(Version::kMaxSupported().value() + 1);

  EXPECT_THAT(
      DecodeBrushFamily(family_proto),
      StatusIs(
          absl::StatusCode::kInvalidArgument,
          absl::StrCat("Version must be less than or equal to ",
                       Version::kMaxSupported().ToFormattedString(),
                       ", but was ", (Version::kMaxSupported().value() + 1))));
}

TEST(BrushFamilyVersioningTest, DecodeBrushFamilyIsOkWithDevelopmentVersion) {
  proto::BrushFamily family_proto;
  family_proto.set_min_version(Version::kDevelopment().value());
  EXPECT_THAT(DecodeBrushFamily(family_proto, Version::kDevelopment()), IsOk());
}

TEST(BrushFamilyVersioningTest, DecodeBrushIsOkWithDevelopmentVersion) {
  proto::Brush brush_proto;
  brush_proto.set_size_stroke_space(10);
  brush_proto.set_epsilon_stroke_space(1.1);
  brush_proto.mutable_brush_family()->set_min_version(
      Version::kDevelopment().value());
  EXPECT_THAT(DecodeBrush(brush_proto, Version::kDevelopment()), IsOk());
}

TEST(BrushFamilyVersioningTest, DecodeBrushFamilyIsOkWithNoMinVersionSet) {
  proto::BrushFamily family_proto;
  EXPECT_THAT(DecodeBrushFamily(family_proto), IsOk());
}

TEST(BrushFamilyVersioningTest, DecodeBrushFamilyIsOkWithFallbacks) {
  proto::BrushFamily family_proto;
  ASSERT_TRUE(
      TextFormat::ParseFromString(R"pb(
                                    min_version: 0
                                    newer_brush_families { min_version: 1 }
                                    newer_brush_families { min_version: 2 }
                                  )pb",
                                  &family_proto));
  EXPECT_THAT(DecodeBrushFamily(family_proto), IsOk());
  EXPECT_THAT(DecodeBrushFamily(family_proto, Version::k0()), IsOk());
  EXPECT_THAT(DecodeBrushFamily(family_proto, Version::k1()), IsOk());
  EXPECT_THAT(DecodeBrushFamily(family_proto, Version::k2()), IsOk());
  EXPECT_THAT(DecodeBrushFamily(family_proto, Version::kDevelopment()), IsOk());
}

TEST(BrushFamilyVersioningTest,
     DecodeMultipleBrushFamiliesReturnsAllFallbacks) {
  proto::BrushFamily family_proto;
  ASSERT_TRUE(
      TextFormat::ParseFromString(R"pb(
                                    min_version: 0
                                    newer_brush_families { min_version: 1 }
                                    newer_brush_families { min_version: 2 }
                                  )pb",
                                  &family_proto));
  absl::StatusOr<std::vector<BrushFamily>> families =
      DecodeMultipleBrushFamilies(family_proto, Version::kDevelopment());
  EXPECT_THAT(families, IsOkAndHolds(SizeIs(3)));
}

TEST(BrushFamilyVersioningTest,
     DecodeMultipleBrushFamiliesFailsWithAnyNonCompatibleVersionFallback) {
  proto::BrushFamily family_proto;
  ASSERT_TRUE(
      TextFormat::ParseFromString(R"pb(
                                    min_version: 0
                                    newer_brush_families { min_version: 1 }
                                  )pb",
                                  &family_proto));
  EXPECT_THAT(
      DecodeMultipleBrushFamilies(family_proto, Version::k0()),
      StatusIs(absl::StatusCode::kInvalidArgument,
               absl::StrCat("Version must be less than or equal to ",
                            Version::k0().ToFormattedString(), ", but was ",
                            Version::k1().ToFormattedString())));
}

TEST(BrushFamilyVersioningTest, DecodeBrushFamilyReturnsMaxCompatibleVersion) {
  proto::BrushFamily family_proto;
  ASSERT_TRUE(
      TextFormat::ParseFromString(R"pb(
                                    min_version: 0
                                    newer_brush_families { min_version: 1 }
                                    newer_brush_families {
                                      min_version: 2
                                      client_brush_family_id: "newest_family"
                                    }
                                  )pb",
                                  &family_proto));
  absl::StatusOr<BrushFamily> family =
      DecodeBrushFamily(family_proto, Version::kDevelopment());
  EXPECT_THAT(family, IsOkAndHolds(Property(
                          &BrushFamily::GetMetadata,
                          Field(&BrushFamily::Metadata::client_brush_family_id,
                                Eq("newest_family")))));
}

TEST(BrushFamilyVersioningTest, DecodeBrushFamilyFailsWithNoCompatibleVersion) {
  proto::BrushFamily family_proto;
  ASSERT_TRUE(
      TextFormat::ParseFromString(R"pb(
                                    min_version: 1
                                    newer_brush_families { min_version: 2 }
                                  )pb",
                                  &family_proto));
  EXPECT_THAT(
      DecodeBrushFamily(family_proto, Version::k0()),
      StatusIs(absl::StatusCode::kInvalidArgument,
               absl::StrCat("Version must be less than or equal to ",
                            Version::k0().ToFormattedString(), ", but was ",
                            Version::k1().ToFormattedString())));
}

TEST(BrushFamilyVersioningTest,
     DecodeBrushFamilyIsOkWithLowestVersionBeingMaxVersion) {
  proto::BrushFamily family_proto;
  ASSERT_TRUE(TextFormat::ParseFromString(
      R"pb(
        min_version: 0
        newer_brush_families { min_version: 123456789 }
      )pb",
      &family_proto));
  absl::StatusOr<BrushFamily> family =
      DecodeBrushFamily(family_proto, Version::k0());
  EXPECT_THAT(family, IsOkAndHolds(Property(&BrushFamily::HasFallbacks, true)));
}

TEST(BrushFamilyVersioningTest, DecodeBrushFamilyPreservesOpaqueFallbacks) {
  proto::BrushFamily family_proto;
  ASSERT_TRUE(TextFormat::ParseFromString(
      R"pb(
        min_version: 0
        client_brush_family_id: "v0"
        newer_brush_families { min_version: 1 client_brush_family_id: "v1" }
        newer_brush_families { min_version: 2 client_brush_family_id: "v2" }
      )pb",
      &family_proto));

  // Decode with k1 (should pick "v1")
  absl::StatusOr<BrushFamily> family =
      DecodeBrushFamily(family_proto, Version::k1());
  ASSERT_THAT(family,
              IsOkAndHolds(AllOf(
                  Property(&BrushFamily::GetMetadata,
                           Field(&BrushFamily::Metadata::client_brush_family_id,
                                 Eq("v1"))),
                  Property(&BrushFamily::HasFallbacks, true))));

  // Re-encode and verify result is identical to original proto
  proto::BrushFamily family_proto_out;
  EncodeBrushFamily(*family, family_proto_out);
  EXPECT_THAT(family_proto_out, EqualsProto(family_proto));
}

TEST(BrushFamilyVersioningTest, DecodeBrushFamilyPreservesUnreadableFallbacks) {
  // Create proto from string with fields the deserializer/parser won't
  // understand.
  proto::BrushFamily family_proto;
  ASSERT_TRUE(TextFormat::ParseFromString(R"pb(
                                            min_version: 0
                                            client_brush_family_id: "v0"
                                            newer_brush_families {
                                              min_version: 1000
                                              client_brush_family_id: "v1000"
                                              # 9999: "Some unknown value"
                                            }
                                          )pb",
                                          &family_proto));

  family_proto.mutable_newer_brush_families(0)
      ->mutable_unknown_fields()
      ->AddLengthDelimited(
          /*field_number=*/9999, "Some unknown value");
  ASSERT_EQ(family_proto.newer_brush_families(0).unknown_fields().field_count(),
            1);
  // Decode with k0 (should pick "v0")
  absl::StatusOr<BrushFamily> family =
      DecodeBrushFamily(family_proto, Version::k0());
  ASSERT_THAT(family,
              IsOkAndHolds(AllOf(
                  Property(&BrushFamily::GetMetadata,
                           Field(&BrushFamily::Metadata::client_brush_family_id,
                                 Eq("v0"))),
                  Property(&BrushFamily::HasFallbacks, true))));
  // Re-encode and verify result is identical to original proto
  proto::BrushFamily family_proto_out;
  EncodeBrushFamily(*family, family_proto_out);
  EXPECT_THAT(family_proto_out, EqualsProto(family_proto));
  // Trying to deserialize with a version that would match the unknown fields
  // should succeed, but of course not decode the unknown fields.
  absl::StatusOr<BrushFamily> familyUnrecognized =
      DecodeBrushFamily(family_proto_out, Version::kDevelopment());
  ASSERT_THAT(familyUnrecognized,
              IsOkAndHolds(AllOf(
                  Property(&BrushFamily::GetMetadata,
                           Field(&BrushFamily::Metadata::client_brush_family_id,
                                 Eq("v1000"))),
                  Property(&BrushFamily::HasFallbacks, true))));
  // Re-encode and verify result is identical to original proto -- the
  // unrecognized fields are preserved by the stored proto bytes.
  proto::BrushFamily family_proto_out2;
  EncodeBrushFamily(*familyUnrecognized, family_proto_out2);
  EXPECT_THAT(family_proto_out2, EqualsProto(family_proto));
}

TEST(BrushFamilyVersioningTest, HasFallbacksReturnsExpectedValue) {
  BrushFamily family;
  EXPECT_FALSE(family.HasFallbacks());
  BrushFamilyInternalAccessor::SetOpaqueDecodedProtoBytesWithFallbacks("bytes",
                                                                       family);
  EXPECT_TRUE(family.HasFallbacks());
  BrushFamilyInternalAccessor::SetOpaqueDecodedProtoBytesWithFallbacks("",
                                                                       family);
  EXPECT_FALSE(family.HasFallbacks());
}

TEST(BrushFamilyVersioningTest,
     EncodeMultipleBrushFamiliesEncodesLowestVersionAtTopLevel) {
  proto::BrushFamily family_proto;
  BrushFamily family0 = BrushFamily();
  absl::StatusOr<BrushFamily> family1 = BrushFamily::Create(
      BrushTip({1, 1}, 1, Angle::Radians(0), 0, Angle::Radians(0), 0,
               Duration32::Zero(),
               {BrushBehavior(
                   {BrushBehavior::SourceNode{
                        .source = BrushBehavior::Source::kNormalizedPressure,
                        .source_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .source_value_range = {0, 1},
                    },
                    BrushBehavior::IntegralNode{
                        .integrate_over =
                            BrushBehavior::ProgressDomain::kTimeInSeconds,
                        .integral_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .integral_value_range = {0, 1},
                    },
                    BrushBehavior::TargetNode{
                        .target = BrushBehavior::Target::kHeightMultiplier,
                        .target_modifier_range = {0, 1},
                    }})}),
      BrushPaint());
  ASSERT_THAT(family1, IsOk());
  absl::StatusOr<BrushFamily> family2 = BrushFamily::Create(
      BrushTip({1, 1}, 1, Angle::Radians(0), 0, Angle::Radians(0), 0,
               Duration32::Zero(),
               {BrushBehavior(
                   {BrushBehavior::SourceNode{
                        .source = BrushBehavior::Source::
                            kTimeFromInputToStrokeEndInSeconds,
                        .source_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .source_value_range = {0, 1},
                    },
                    BrushBehavior::TargetNode{
                        .target = BrushBehavior::Target::kHeightMultiplier,
                        .target_modifier_range = {0, 1},
                    }})}),
      BrushPaint());
  ASSERT_THAT(family2, IsOk());
  absl::StatusOr<BrushFamily> family_dev = BrushFamily::Create(
      BrushTip({1, 1}, 1, Angle::Radians(0), 0, Angle::Radians(0), 0,
               Duration32::Zero(),
               {BrushBehavior(
                   {BrushBehavior::SourceNode{
                        .source = BrushBehavior::Source::kBarrelTwistInRadians,
                        .source_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .source_value_range = {0, 1},
                    },
                    BrushBehavior::TargetNode{
                        .target = BrushBehavior::Target::kHeightMultiplier,
                        .target_modifier_range = {0, 1},
                    }})}),
      BrushPaint());
  ASSERT_THAT(family_dev, IsOk());
  EncodeMultipleBrushFamilies({family0, *family1, *family2, *family_dev},
                              family_proto);
  EXPECT_THAT(family_proto.min_version(), Eq(Version::k0().value()));
  EXPECT_THAT(family_proto.newer_brush_families(), SizeIs(3));
  EXPECT_THAT(family_proto.newer_brush_families(0).min_version(),
              Eq(Version::k1().value()));
  EXPECT_THAT(family_proto.newer_brush_families(1).min_version(),
              Eq(Version::k2().value()));
  EXPECT_THAT(family_proto.newer_brush_families(2).min_version(),
              Eq(Version::kDevelopment().value()));
  // Reverse the order of the input -- top level should still be lowest version.
  // Order of newer_brush_families should be the same, as we sort them.
  proto::BrushFamily family_proto2;
  EncodeMultipleBrushFamilies({*family_dev, *family2, *family1, family0},
                              family_proto2);
  EXPECT_THAT(family_proto2.min_version(), Eq(Version::k0().value()));
  EXPECT_THAT(family_proto2.newer_brush_families(), SizeIs(3));
  EXPECT_THAT(family_proto2.newer_brush_families(0).min_version(),
              Eq(Version::k1().value()));
  EXPECT_THAT(family_proto2.newer_brush_families(1).min_version(),
              Eq(Version::k2().value()));
  EXPECT_THAT(family_proto2.newer_brush_families(2).min_version(),
              Eq(Version::kDevelopment().value()));
  // Same exact proto output.
  EXPECT_THAT(family_proto, EqualsProto(family_proto2));
  EXPECT_THAT(family_proto.min_version(), Eq(family_proto2.min_version()));
}

TEST(BrushFamilyVersioningTest, EncodeMultipleBrushFamiliesIgnoresFallbacks) {
  proto::BrushFamily opaque_family0;
  ASSERT_TRUE(TextFormat::ParseFromString(R"pb(
                                            client_brush_family_id: "opaque"
                                          )pb",
                                          &opaque_family0));
  absl::StatusOr<BrushFamily> family0 = BrushFamily::Create(
      BrushTip(), BrushPaint(), BrushFamily::InputModel(),
      BrushFamily::Metadata{.client_brush_family_id = "true family 0"});
  ASSERT_THAT(family0, IsOk());
  BrushFamilyInternalAccessor::SetOpaqueDecodedProtoBytesWithFallbacks(
      opaque_family0.SerializeAsString(), *family0);
  absl::StatusOr<BrushFamily> family1 = BrushFamily::Create(
      BrushTip({1, 1}, 1, Angle::Radians(0), 0, Angle::Radians(0), 0,
               Duration32::Zero(),
               {BrushBehavior(
                   {BrushBehavior::SourceNode{
                        .source = BrushBehavior::Source::
                            kTimeFromInputToStrokeEndInSeconds,
                        .source_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .source_value_range = {0, 1},
                    },
                    BrushBehavior::TargetNode{
                        .target = BrushBehavior::Target::kHeightMultiplier,
                        .target_modifier_range = {0, 1},
                    }})}),
      BrushPaint());
  ASSERT_THAT(family1, IsOk());
  proto::BrushFamily family_proto;
  // Call to EncodeBrushFamily uses the fallbacks.
  EncodeBrushFamily(*family0, family_proto);
  EXPECT_THAT(family_proto, EqualsProto(opaque_family0));
  // Call to EncodeMultipleBrushFamilies does not use the existing fallbacks,
  // but rather creates new ones.
  EncodeMultipleBrushFamilies({*family0, *family1}, family_proto);
  EXPECT_THAT(family_proto.newer_brush_families(), SizeIs(1));
  absl::StatusOr<std::vector<BrushFamily>> families =
      DecodeMultipleBrushFamilies(family_proto, Version::kDevelopment());
  // Should equal the true family values, not the ignored fallbacks.
  EXPECT_THAT(families, IsOkAndHolds(AllOf(
                            SizeIs(2), ElementsAre(BrushFamilyEq(*family0),
                                                   BrushFamilyEq(*family1)))));
}

TEST(BrushFamilyVersioningTest,
     EncodeMultipleBrushFamiliesEmptyDoesntChangeProto) {
  proto::BrushFamily family_proto;
  ASSERT_TRUE(TextFormat::ParseFromString(R"pb(
                                            min_version: 123456789
                                            client_brush_family_id: "123456789"
                                          )pb",
                                          &family_proto));
  EncodeMultipleBrushFamilies({}, family_proto);
  // Nothing to serialize, so no change to proto.
  EXPECT_THAT(family_proto.min_version(), Eq(123456789));
  EXPECT_THAT(family_proto.client_brush_family_id(), Eq("123456789"));
}

TEST(BrushFamilyVersioningTest,
     EncodeMultipleBrushFamiliesSingletonIsSameAsEncodeBrushFamily) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip({1, 1}, 1, Angle::Radians(0), 0, Angle::Radians(0), 0,
               Duration32::Zero(),
               {BrushBehavior(
                   {BrushBehavior::SourceNode{
                        .source = BrushBehavior::Source::
                            kTimeFromInputToStrokeEndInSeconds,
                        .source_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .source_value_range = {0, 1},
                    },
                    BrushBehavior::TargetNode{
                        .target = BrushBehavior::Target::kHeightMultiplier,
                        .target_modifier_range = {0, 1},
                    }})}),
      BrushPaint());
  ASSERT_THAT(family, IsOk());
  proto::BrushFamily family_proto;
  EncodeBrushFamily(*family, family_proto);
  proto::BrushFamily family_proto2;
  EncodeMultipleBrushFamilies({*family}, family_proto2);
  EXPECT_THAT(family_proto, EqualsProto(family_proto2));
}

TEST(BrushFamilyVersioningTest,
     EncodeMultipleBrushFamiliesAllowsVectorOfReferences) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip({1, 1}, 1, Angle::Radians(0), 0, Angle::Radians(0), 0,
               Duration32::Zero(),
               {BrushBehavior(
                   {BrushBehavior::SourceNode{
                        .source = BrushBehavior::Source::
                            kTimeFromInputToStrokeEndInSeconds,
                        .source_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .source_value_range = {0, 1},
                    },
                    BrushBehavior::TargetNode{
                        .target = BrushBehavior::Target::kHeightMultiplier,
                        .target_modifier_range = {0, 1},
                    }})}),
      BrushPaint());
  ASSERT_THAT(family, IsOk());
  proto::BrushFamily family_proto;
  EncodeBrushFamily(*family, family_proto);
  proto::BrushFamily family_proto2;
  std::vector<std::reference_wrapper<const BrushFamily>> family_ref_vector = {
      std::cref(*family)};
  EncodeMultipleBrushFamilies(family_ref_vector, family_proto2);
  EXPECT_THAT(family_proto, EqualsProto(family_proto2));
}

TEST(BrushFamilyVersioningTest, EncodeDecodeMultipleBrushFamiliesRoundTrip) {
  // Encode multiple brush families and decode them, making sure that the
  // output is the same as the input.
  proto::BrushFamily family_proto;
  BrushFamily family0 = BrushFamily();
  absl::StatusOr<BrushFamily> family1 = BrushFamily::Create(
      BrushTip({1, 1}, 1, Angle::Radians(0), 0, Angle::Radians(0), 0,
               Duration32::Zero(),
               {BrushBehavior(
                   {BrushBehavior::SourceNode{
                        .source = BrushBehavior::Source::kNormalizedPressure,
                        .source_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .source_value_range = {0, 1},
                    },
                    BrushBehavior::IntegralNode{
                        .integrate_over =
                            BrushBehavior::ProgressDomain::kTimeInSeconds,
                        .integral_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .integral_value_range = {0, 1},
                    },
                    BrushBehavior::TargetNode{
                        .target = BrushBehavior::Target::kHeightMultiplier,
                        .target_modifier_range = {0, 1},
                    }})}),
      BrushPaint());
  ASSERT_THAT(family1, IsOk());
  absl::StatusOr<BrushFamily> family2 = BrushFamily::Create(
      BrushTip({1, 1}, 1, Angle::Radians(0), 0, Angle::Radians(0), 0,
               Duration32::Zero(),
               {BrushBehavior(
                   {BrushBehavior::SourceNode{
                        .source = BrushBehavior::Source::
                            kTimeFromInputToStrokeEndInSeconds,
                        .source_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .source_value_range = {0, 1},
                    },
                    BrushBehavior::TargetNode{
                        .target = BrushBehavior::Target::kHeightMultiplier,
                        .target_modifier_range = {0, 1},
                    }})}),
      BrushPaint());
  ASSERT_THAT(family2, IsOk());
  EncodeMultipleBrushFamilies({family0, *family1, *family2}, family_proto);
  absl::StatusOr<std::vector<BrushFamily>> families =
      DecodeMultipleBrushFamilies(family_proto, Version::kDevelopment());
  EXPECT_THAT(families, IsOkAndHolds(AllOf(
                            SizeIs(3), ElementsAre(BrushFamilyEq(family0),
                                                   BrushFamilyEq(*family1),
                                                   BrushFamilyEq(*family2)))));
}

TEST(BrushFamilyVersioningTest,
     EncodeMultipleDecodeSingleBrushFamilyRoundTrip) {
  // Encode multiple brush families and decode them at various versions, and
  // then encode them again. Regardless of the version deserializing, the
  // encoded output should be the same.
  proto::BrushFamily family_proto;
  BrushFamily family0 = BrushFamily();
  absl::StatusOr<BrushFamily> family1 = BrushFamily::Create(
      BrushTip({1, 1}, 1, Angle::Radians(0), 0, Angle::Radians(0), 0,
               Duration32::Zero(),
               {BrushBehavior(
                   {BrushBehavior::SourceNode{
                        .source = BrushBehavior::Source::kNormalizedPressure,
                        .source_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .source_value_range = {0, 1},
                    },
                    BrushBehavior::IntegralNode{
                        .integrate_over =
                            BrushBehavior::ProgressDomain::kTimeInSeconds,
                        .integral_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .integral_value_range = {0, 1},
                    },
                    BrushBehavior::TargetNode{
                        .target = BrushBehavior::Target::kHeightMultiplier,
                        .target_modifier_range = {0, 1},
                    }})}),
      BrushPaint());
  ASSERT_THAT(family1, IsOk());
  absl::StatusOr<BrushFamily> family2 = BrushFamily::Create(
      BrushTip({1, 1}, 1, Angle::Radians(0), 0, Angle::Radians(0), 0,
               Duration32::Zero(),
               {BrushBehavior(
                   {BrushBehavior::SourceNode{
                        .source = BrushBehavior::Source::
                            kTimeFromInputToStrokeEndInSeconds,
                        .source_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .source_value_range = {0, 1},
                    },
                    BrushBehavior::TargetNode{
                        .target = BrushBehavior::Target::kHeightMultiplier,
                        .target_modifier_range = {0, 1},
                    }})}),
      BrushPaint());
  ASSERT_THAT(family2, IsOk());
  absl::StatusOr<BrushFamily> family_dev = BrushFamily::Create(
      BrushTip({1, 1}, 1, Angle::Radians(0), 0, Angle::Radians(0), 0,
               Duration32::Zero(),
               {BrushBehavior(
                   {BrushBehavior::SourceNode{
                        .source = BrushBehavior::Source::kBarrelTwistInRadians,
                        .source_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .source_value_range = {0, 1},
                    },
                    BrushBehavior::TargetNode{
                        .target = BrushBehavior::Target::kHeightMultiplier,
                        .target_modifier_range = {0, 1},
                    }})}),
      BrushPaint());
  ASSERT_THAT(family_dev, IsOk());
  EncodeMultipleBrushFamilies({family0, *family1, *family2, *family_dev},
                              family_proto);
  // Decode with kDevelopment (should pick family_dev)
  absl::StatusOr<BrushFamily> family_dev_out =
      DecodeBrushFamily(family_proto, Version::kDevelopment());
  ASSERT_THAT(family_dev_out, IsOk());
  EXPECT_THAT(*family_dev_out, BrushFamilyEq(*family_dev));
  // Re-encode and verify result is identical to original proto
  proto::BrushFamily family_proto_out;
  EncodeBrushFamily(*family_dev_out, family_proto_out);
  EXPECT_THAT(family_proto_out, EqualsProto(family_proto));
  // Decode with k2 (should pick family2)
  absl::StatusOr<BrushFamily> family2_out =
      DecodeBrushFamily(family_proto, Version::k2());
  ASSERT_THAT(family2_out, IsOkAndHolds(BrushFamilyEq(*family2)));
  // Re-encode and verify result is identical to original proto
  EncodeBrushFamily(*family2_out, family_proto_out);
  EXPECT_THAT(family_proto_out, EqualsProto(family_proto));
  // Decode with k1 (should pick family1)
  absl::StatusOr<BrushFamily> family1_out =
      DecodeBrushFamily(family_proto, Version::k1());
  ASSERT_THAT(family1_out, IsOkAndHolds(BrushFamilyEq(*family1)));
  // Re-encode and verify result is identical to original proto
  EncodeBrushFamily(*family1_out, family_proto_out);
  EXPECT_THAT(family_proto_out, EqualsProto(family_proto));
  // Decode with k0 (should pick family0)
  absl::StatusOr<BrushFamily> family0_out =
      DecodeBrushFamily(family_proto, Version::k0());
  ASSERT_THAT(family0_out, IsOkAndHolds(BrushFamilyEq(family0)));
  // Re-encode and verify result is identical to original proto
  EncodeBrushFamily(*family0_out, family_proto_out);
  EXPECT_THAT(family_proto_out, EqualsProto(family_proto));

  // After all this, we can still pull all the brush families out.
  absl::StatusOr<std::vector<BrushFamily>> families =
      DecodeMultipleBrushFamilies(family_proto, Version::kDevelopment());
  EXPECT_THAT(
      families,
      IsOkAndHolds(AllOf(
          SizeIs(4),
          ElementsAre(BrushFamilyEq(family0), BrushFamilyEq(*family1),
                      BrushFamilyEq(*family2), BrushFamilyEq(*family_dev)))));
}

TEST(BrushFamilyVersioningTest,
     EncodeBrushFamilyWithMalformedProtoBytesLosesFallbacksButIsOk) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip({1, 1}, 1, Angle::Radians(0), 0, Angle::Radians(0), 0,
               Duration32::Zero(),
               {BrushBehavior(
                   {BrushBehavior::SourceNode{
                        .source = BrushBehavior::Source::kNormalizedPressure,
                        .source_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .source_value_range = {0, 1},
                    },
                    BrushBehavior::IntegralNode{
                        .integrate_over =
                            BrushBehavior::ProgressDomain::kTimeInSeconds,
                        .integral_out_of_range_behavior =
                            BrushBehavior::OutOfRange::kClamp,
                        .integral_value_range = {0, 1},
                    },
                    BrushBehavior::TargetNode{
                        .target = BrushBehavior::Target::kHeightMultiplier,
                        .target_modifier_range = {0, 1},
                    }})}),
      BrushPaint());
  ASSERT_THAT(family, IsOk());
  BrushFamilyInternalAccessor::SetOpaqueDecodedProtoBytesWithFallbacks(
      "invalid proto bytes", *family);
  EXPECT_TRUE(family->HasFallbacks());
  proto::BrushFamily family_proto_out;
  EncodeBrushFamily(*family, family_proto_out);
  EXPECT_THAT(family_proto_out.newer_brush_families(), IsEmpty());
  absl::StatusOr<BrushFamily> family_out =
      DecodeBrushFamily(family_proto_out, Version::kDevelopment());
  EXPECT_THAT(family_out,
              IsOkAndHolds(AllOf(BrushFamilyEq(*family),
                                 Property(&BrushFamily::HasFallbacks, false))));
}

TEST(BrushFamilyVersioningTest,
     DefaultDecodeBrushFamilySucceedsForV2FeaturesAndFailsAtV1) {
  absl::StatusOr<BrushFamily> time_to_stroke_end_family = BrushFamily::Create(
      BrushTip{
          .behaviors = {BrushBehavior{{
              BrushBehavior::SourceNode{
                  .source =
                      BrushBehavior::Source::kTimeFromInputToStrokeEndInSeconds,
                  .source_out_of_range_behavior =
                      BrushBehavior::OutOfRange::kClamp,
                  .source_value_range = {0, 1},
              },
              BrushBehavior::TargetNode{
                  .target = BrushBehavior::Target::kHeightMultiplier,
                  .target_modifier_range = {0, 1},
              },
          }}}},
      BrushPaint{});
  ASSERT_THAT(time_to_stroke_end_family, IsOk());

  absl::StatusOr<BrushFamily> hue_offset_family = BrushFamily::Create(
      BrushTip{}, BrushPaint{.color_functions = {ColorFunction{
                                 .parameters = ColorFunction::HueOffset{
                                     .offset = Angle::Radians(0.5f)}}}});
  ASSERT_THAT(hue_offset_family, IsOk());

  absl::StatusOr<BrushFamily> chroma_family = BrushFamily::Create(
      BrushTip{}, BrushPaint{.color_functions = {ColorFunction{
                                 .parameters = ColorFunction::ChromaMultiplier{
                                     .multiplier = 0.5f}}}});
  ASSERT_THAT(chroma_family, IsOk());

  absl::StatusOr<BrushFamily> lightness_family = BrushFamily::Create(
      BrushTip{},
      BrushPaint{
          .color_functions = {ColorFunction{
              .parameters = ColorFunction::LightnessOffset{.offset = 0.25f}}}});
  ASSERT_THAT(lightness_family, IsOk());

  for (const BrushFamily* family :
       {&*time_to_stroke_end_family, &*hue_offset_family, &*chroma_family,
        &*lightness_family}) {
    proto::BrushFamily family_proto;
    EncodeBrushFamily(*family, family_proto);
    EXPECT_EQ(family_proto.min_version(), Version::k2().value());
    EXPECT_THAT(DecodeBrushFamily(family_proto),
                IsOkAndHolds(BrushFamilyEq(*family)));
    EXPECT_THAT(
        DecodeBrushFamily(family_proto, Version::k1()),
        StatusIs(
            absl::StatusCode::kInvalidArgument,
            HasSubstr("Version must be less than or equal to 1, but was 2")));
  }
}

TEST(BrushFamilyVersioningTest,
     EncodeV2BrushWithNonAnimatedStampingTextureOmitsAnimationFields) {
  absl::StatusOr<BrushFamily> family = BrushFamily::Create(
      BrushTip{},
      BrushPaint{.texture_layers = {BrushPaint::StampingTexture{
                     .client_texture_id = std::string(kTestTextureId1)}},
                 .color_functions = {
                     ColorFunction{.parameters = ColorFunction::HueOffset{
                                       .offset = Angle::Radians(1.0f)}}}});
  ASSERT_THAT(family, IsOk());

  proto::BrushFamily family_proto;
  EncodeBrushFamily(*family, family_proto);
  EXPECT_EQ(family_proto.min_version(), Version::k2().value());
  ASSERT_EQ(family_proto.coats_size(), 1);
  ASSERT_EQ(family_proto.coats(0).paint_preferences_size(), 1);
  ASSERT_EQ(family_proto.coats(0).paint_preferences(0).texture_layers_size(),
            1);
  const proto::BrushPaint::TextureLayer& layer_proto =
      family_proto.coats(0).paint_preferences(0).texture_layers(0);
  ASSERT_TRUE(layer_proto.has_stamping_texture());
  const proto::BrushPaint::StampingTexture& stamping_proto =
      layer_proto.stamping_texture();
  EXPECT_EQ(stamping_proto.client_texture_id(), kTestTextureId1);
  EXPECT_FALSE(stamping_proto.has_animation_frames());
  EXPECT_FALSE(stamping_proto.has_animation_rows());
  EXPECT_FALSE(stamping_proto.has_animation_columns());
  EXPECT_FALSE(stamping_proto.has_animation_duration_ms());
  EXPECT_FALSE(stamping_proto.has_animation_repeat_mode());

  absl::StatusOr<BrushFamily> decoded = DecodeBrushFamily(family_proto);
  ASSERT_THAT(decoded, IsOkAndHolds(BrushFamilyEq(*family)));
  proto::BrushFamily reencoded_proto;
  EncodeBrushFamily(*decoded, reencoded_proto);
  EXPECT_THAT(reencoded_proto, EqualsProto(family_proto));
}

TEST(BrushFamilyVersioningTest,
     EncodeV0AndV1BrushesUseLegacyTextureLayerEncoding) {
  absl::StatusOr<BrushFamily> v0_tiling_family = BrushFamily::Create(
      BrushTip{},
      BrushPaint{.texture_layers = {BrushPaint::TilingTexture{
                     .client_texture_id = std::string(kTestTextureId1)}}});
  ASSERT_THAT(v0_tiling_family, IsOk());
  proto::BrushFamily v0_tiling_proto;
  EncodeBrushFamily(*v0_tiling_family, v0_tiling_proto);
  EXPECT_EQ(v0_tiling_proto.min_version(), Version::k0().value());
  const proto::BrushPaint::TextureLayer& v0_tiling_layer =
      v0_tiling_proto.coats(0).paint_preferences(0).texture_layers(0);
  EXPECT_FALSE(v0_tiling_layer.has_tiling_texture());
  EXPECT_FALSE(v0_tiling_layer.has_stamping_texture());
  EXPECT_EQ(v0_tiling_layer.mapping(),
            proto::BrushPaint::TextureLayer::MAPPING_TILING);
  EXPECT_EQ(v0_tiling_layer.client_texture_id(), kTestTextureId1);
  EXPECT_THAT(DecodeBrushFamily(v0_tiling_proto, Version::k0()),
              IsOkAndHolds(BrushFamilyEq(*v0_tiling_family)));

  absl::StatusOr<BrushFamily> v1_stamping_family = BrushFamily::Create(
      BrushTip{
          .behaviors = {BrushBehavior{{
              BrushBehavior::SourceNode{
                  .source = BrushBehavior::Source::kTimeSinceStrokeEndInSeconds,
                  .source_out_of_range_behavior =
                      BrushBehavior::OutOfRange::kClamp,
                  .source_value_range = {0, 1},
              },
              BrushBehavior::TargetNode{
                  .target = BrushBehavior::Target::kHeightMultiplier,
                  .target_modifier_range = {0, 1},
              },
          }}}},
      BrushPaint{.texture_layers = {BrushPaint::StampingTexture{
                     .client_texture_id = std::string(kTestTextureId2)}}});
  ASSERT_THAT(v1_stamping_family, IsOk());
  proto::BrushFamily v1_stamping_proto;
  EncodeBrushFamily(*v1_stamping_family, v1_stamping_proto);
  EXPECT_EQ(v1_stamping_proto.min_version(), Version::k1().value());
  const proto::BrushPaint::TextureLayer& v1_stamping_layer =
      v1_stamping_proto.coats(0).paint_preferences(0).texture_layers(0);
  EXPECT_FALSE(v1_stamping_layer.has_tiling_texture());
  EXPECT_FALSE(v1_stamping_layer.has_stamping_texture());
  EXPECT_EQ(v1_stamping_layer.mapping(),
            proto::BrushPaint::TextureLayer::MAPPING_STAMPING);
  EXPECT_EQ(v1_stamping_layer.client_texture_id(), kTestTextureId2);
  EXPECT_THAT(DecodeBrushFamily(v1_stamping_proto, Version::k1()),
              IsOkAndHolds(BrushFamilyEq(*v1_stamping_family)));
}

TEST(BrushFamilyVersioningTest,
     DevelopmentFeaturesEncodeAtDevelopmentVersionAndFailDefaultDecode) {
  absl::StatusOr<BrushFamily> barrel_twist_family = BrushFamily::Create(
      BrushTip{.behaviors = {BrushBehavior{{
                   BrushBehavior::SourceNode{
                       .source = BrushBehavior::Source::kBarrelTwistInRadians,
                       .source_out_of_range_behavior =
                           BrushBehavior::OutOfRange::kClamp,
                       .source_value_range = {0, 1},
                   },
                   BrushBehavior::TargetNode{
                       .target = BrushBehavior::Target::kHeightMultiplier,
                       .target_modifier_range = {0, 1},
                   },
               }}}},
      BrushPaint{});
  ASSERT_THAT(barrel_twist_family, IsOk());

  proto::BrushFamily barrel_twist_proto;
  EncodeBrushFamily(*barrel_twist_family, barrel_twist_proto);
  EXPECT_EQ(barrel_twist_proto.min_version(), Version::kDevelopment().value());
  EXPECT_THAT(DecodeBrushFamily(barrel_twist_proto),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(DecodeBrushFamily(barrel_twist_proto, Version::kDevelopment()),
              IsOkAndHolds(BrushFamilyEq(*barrel_twist_family)));

  absl::StatusOr<BrushFamily> animated_stamping_family = BrushFamily::Create(
      BrushTip{},
      BrushPaint{.texture_layers = {BrushPaint::StampingTexture{
                     .client_texture_id = std::string(kTestTextureId1),
                     .animation_frames = 2,
                     .animation_rows = 2,
                     .animation_columns = 1,
                 }}});
  ASSERT_THAT(animated_stamping_family, IsOk());

  proto::BrushFamily animated_proto;
  EncodeBrushFamily(*animated_stamping_family, animated_proto);
  EXPECT_EQ(animated_proto.min_version(), Version::kDevelopment().value());
  const proto::BrushPaint::StampingTexture& stamping_proto =
      animated_proto.coats(0)
          .paint_preferences(0)
          .texture_layers(0)
          .stamping_texture();
  EXPECT_EQ(stamping_proto.animation_frames(), 2);
  EXPECT_EQ(stamping_proto.animation_rows(), 2);
  EXPECT_FALSE(stamping_proto.has_animation_columns());
  EXPECT_FALSE(stamping_proto.has_animation_duration_ms());
  EXPECT_FALSE(stamping_proto.has_animation_repeat_mode());
  EXPECT_THAT(DecodeBrushFamily(animated_proto),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(DecodeBrushFamily(animated_proto, Version::kDevelopment()),
              IsOkAndHolds(BrushFamilyEq(*animated_stamping_family)));

  absl::StatusOr<BrushFamily> distance_remaining_cm_family =
      BrushFamily::Create(
          BrushTip{.behaviors = {BrushBehavior{{
                       BrushBehavior::SourceNode{
                           .source = BrushBehavior::Source::
                               kDistanceRemainingInCentimeters,
                           .source_out_of_range_behavior =
                               BrushBehavior::OutOfRange::kClamp,
                           .source_value_range = {0, 2},
                       },
                       BrushBehavior::TargetNode{
                           .target = BrushBehavior::Target::kSizeMultiplier,
                           .target_modifier_range = {0, 1},
                       },
                   }}}},
          BrushPaint{});
  ASSERT_THAT(distance_remaining_cm_family, IsOk());

  proto::BrushFamily distance_remaining_cm_proto;
  EncodeBrushFamily(*distance_remaining_cm_family, distance_remaining_cm_proto);
  EXPECT_EQ(distance_remaining_cm_proto.min_version(),
            Version::kDevelopment().value());
  EXPECT_THAT(DecodeBrushFamily(distance_remaining_cm_proto),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(
      DecodeBrushFamily(distance_remaining_cm_proto, Version::kDevelopment()),
      IsOkAndHolds(BrushFamilyEq(*distance_remaining_cm_family)));
}

}  // namespace
}  // namespace ink

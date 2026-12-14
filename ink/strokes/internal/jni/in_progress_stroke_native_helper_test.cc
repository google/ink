#include "ink/strokes/internal/jni/in_progress_stroke_native_helper.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/types/span.h"
#include "ink/brush/brush.h"
#include "ink/brush/stock_brushes.h"
#include "ink/color/color.h"
#include "ink/geometry/mutable_mesh.h"
#include "ink/strokes/in_progress_stroke.h"
#include "ink/strokes/input/recorded_test_inputs.h"
#include "ink/strokes/input/stroke_input_batch.h"
#include "ink/types/duration.h"

namespace ink::native {
namespace {

using ::absl_testing::IsOk;
using ::ink::native::internal::PartitionedCoatIndices;
using ::ink::native::internal::UpdatePartitionedCoatIndices;
using ::testing::ElementsAre;
using ::testing::ElementsAreArray;
using ::testing::Field;
using ::testing::IsEmpty;
using ::testing::Matcher;

constexpr int kMax16BitIndex = std::numeric_limits<uint16_t>::max();

Matcher<PartitionedCoatIndices::Partition> PartitionIs(
    const PartitionedCoatIndices::Partition& expected) {
  return AllOf(Field("index_buffer_offset",
                     &PartitionedCoatIndices::Partition::index_buffer_offset,
                     expected.index_buffer_offset),
               Field("vertex_buffer_offset",
                     &PartitionedCoatIndices::Partition::vertex_buffer_offset,
                     expected.vertex_buffer_offset),
               Field("vertex_buffer_size",
                     &PartitionedCoatIndices::Partition::vertex_buffer_size,
                     expected.vertex_buffer_size));
}

TEST(UpdatePartitionedCoatIndicesTest,
     UpdateCacheCreatesFullPartitionIfPossible) {
  std::vector<uint32_t> indices = {10, 11, 15};
  PartitionedCoatIndices cache{
      .converted_index_buffer = {500, 501, 502},
      .partitions = {{.index_buffer_offset = 10,
                      .vertex_buffer_offset = 20,
                      .vertex_buffer_size = 30},
                     {}},
  };
  UpdatePartitionedCoatIndices(indices, cache);
  EXPECT_THAT(cache.converted_index_buffer, ElementsAre(10, 11, 15));
  EXPECT_THAT(cache.partitions,
              ElementsAre(PartitionIs({
                  // This starts at 0 to avoid a scan to find the
                  // start offset.
                  .index_buffer_offset = 0,
                  .vertex_buffer_offset = 0,
                  .vertex_buffer_size = 16,
              })));
}

TEST(UpdatePartitionedCoatIndicesTest, ClearsExistingData) {
  std::vector<uint32_t> indices = {1, 2, 3};
  PartitionedCoatIndices cache{
      .converted_index_buffer = {500, 501, 502},
      .partitions = {{.index_buffer_offset = 10,
                      .vertex_buffer_offset = 20,
                      .vertex_buffer_size = 30}},
  };
  UpdatePartitionedCoatIndices(indices, cache);
  EXPECT_THAT(cache.converted_index_buffer, ElementsAre(1, 2, 3));
  EXPECT_THAT(cache.partitions, ElementsAre(PartitionIs({
                                    .index_buffer_offset = 0,
                                    .vertex_buffer_offset = 0,
                                    .vertex_buffer_size = 4,
                                })));
}

TEST(UpdatePartitionedCoatIndicesTest,
     CreatesSingleEmptyPartitionForEmptyIndices) {
  std::vector<uint32_t> indices = {};
  PartitionedCoatIndices cache;
  UpdatePartitionedCoatIndices(indices, cache);
  EXPECT_THAT(cache.converted_index_buffer, IsEmpty());
  EXPECT_THAT(cache.partitions, ElementsAre(PartitionIs({
                                    .index_buffer_offset = 0,
                                    .vertex_buffer_offset = 0,
                                    .vertex_buffer_size = 0,
                                })));
}

TEST(UpdatePartitionedCoatIndicesTest, PartitionsAtWholeTriangleBounds) {
  std::vector<uint32_t> indices = {
      // First partition.
      10, 11, 12, 13, 14, 15,
      // Second partition. Even though it's the second vertex of this triangle
      // that exceeds the bounds, the partition starts at the triangle.
      20, kMax16BitIndex + 19, 21,
      // Third partition. This time the first vertex that exceeds the bounds.
      // It still chooses the min vertex, not necessarily the first vertex, as
      // the lower bound of the partition. That lower bound is also not the
      // first
      // value that would have been out of bounds in the previous partition.
      kMax16BitIndex + 22, kMax16BitIndex + 21, kMax16BitIndex + 23};
  PartitionedCoatIndices cache;
  UpdatePartitionedCoatIndices(indices, cache);
  EXPECT_THAT(cache.converted_index_buffer, ElementsAre(
                                                // First partition
                                                10, 11, 12, 13, 14, 15,
                                                // Second partition
                                                0, kMax16BitIndex - 1, 1,
                                                // Third partition
                                                1, 0, 2));
  EXPECT_THAT(cache.partitions,
              ElementsAre(PartitionIs({
                              .index_buffer_offset = 0,
                              .vertex_buffer_offset = 0,
                              // Note this is a little oversized because we
                              // don't bother keeping track of the max vertex
                              // at the last complete triangle so we can
                              // backtrack to it. Seems not worth the extra
                              // complexity.
                              .vertex_buffer_size = 21,
                          }),
                          PartitionIs({
                              .index_buffer_offset = 6,
                              .vertex_buffer_offset = 20,
                              .vertex_buffer_size = kMax16BitIndex,
                          }),
                          PartitionIs({
                              .index_buffer_offset = 9,
                              .vertex_buffer_offset = kMax16BitIndex + 21,
                              .vertex_buffer_size = 3,
                          })));
}

TEST(UpdatePartitionedCoatIndicesTest,
     FirstIndexExceeding16BitLimitAvoidsCreatingEmptyPartition) {
  std::vector<uint32_t> indices = {kMax16BitIndex + 10, kMax16BitIndex + 11,
                                   kMax16BitIndex + 15};
  PartitionedCoatIndices cache;
  UpdatePartitionedCoatIndices(indices, cache);
  EXPECT_THAT(cache.converted_index_buffer, ElementsAre(0, 1, 5));
  EXPECT_THAT(cache.partitions, ElementsAre(PartitionIs({
                                    .index_buffer_offset = 0,
                                    .vertex_buffer_offset = kMax16BitIndex + 10,
                                    .vertex_buffer_size = 6,
                                })));
}

TEST(UpdatePartitionedCoatIndicesTest,
     TriangleSpanningMoreThan16BitLimitTruncates) {
  std::vector<uint32_t> indices = {1, 2, 3, 4, 5, kMax16BitIndex + 5};
  PartitionedCoatIndices cache;
  UpdatePartitionedCoatIndices(indices, cache);
  // There's no way to span that second triangle, so we truncate to the end
  // of the first triangle and give up.
  EXPECT_THAT(cache.converted_index_buffer, ElementsAre(1, 2, 3));
  EXPECT_THAT(cache.partitions, ElementsAre(PartitionIs({
                                    .index_buffer_offset = 0,
                                    .vertex_buffer_offset = 0,
                                    // This partition is slightly oversized, but
                                    // that's expected.
                                    .vertex_buffer_size = 6,
                                })));
}

TEST(UpdatePartitionedCoatIndicesTest,
     NonMonotonicVertexIndexBelowPartitionOffsetStartsNewPartition) {
  std::vector<uint32_t> indices = {
      // First partition (offset 0).
      0, 1, 2,
      // Second partition (offset 70000, max 135535 -> exact 16-bit span).
      70000, 70001, 70002, 135533, 135534, 135535,
      // Third partition: drops below second partition's offset of 70000.
      60000, 60001, 60002};
  PartitionedCoatIndices cache;
  UpdatePartitionedCoatIndices(indices, cache);
  EXPECT_THAT(cache.converted_index_buffer,
              ElementsAre(0, 1, 2, 0, 1, 2, 65533, 65534, 65535, 0, 1, 2));
  EXPECT_THAT(cache.partitions, ElementsAre(PartitionIs({
                                                .index_buffer_offset = 0,
                                                .vertex_buffer_offset = 0,
                                                .vertex_buffer_size = 3,
                                            }),
                                            PartitionIs({
                                                .index_buffer_offset = 3,
                                                .vertex_buffer_offset = 70000,
                                                .vertex_buffer_size = 65536,
                                            }),
                                            PartitionIs({
                                                .index_buffer_offset = 9,
                                                .vertex_buffer_offset = 60000,
                                                .vertex_buffer_size = 3,
                                            })));
}

TEST(UpdatePartitionedCoatIndicesTest,
     LookaheadLowerMinExceedingSpanDoesNotInfiniteLoop) {
  std::vector<uint32_t> indices = {
      // First partition (offset 0).
      0, 1, 2,
      // Second partition (offset 70000, max 135535 -> exact 16-bit span).
      70000, 70001, 135535,
      // Third partition: 69999 lowers min so {69999..135535} exceeds 16-bit
      // span; lookahead must not adopt 69999 as the offset for the second
      // partition.
      69999, 70000, 70001};
  PartitionedCoatIndices cache;
  UpdatePartitionedCoatIndices(indices, cache);
  EXPECT_THAT(cache.converted_index_buffer,
              ElementsAre(0, 1, 2, 0, 1, 65535, 0, 1, 2));
  EXPECT_THAT(cache.partitions, ElementsAre(PartitionIs({
                                                .index_buffer_offset = 0,
                                                .vertex_buffer_offset = 0,
                                                .vertex_buffer_size = 3,
                                            }),
                                            PartitionIs({
                                                .index_buffer_offset = 3,
                                                .vertex_buffer_offset = 70000,
                                                .vertex_buffer_size = 65536,
                                            }),
                                            PartitionIs({
                                                .index_buffer_offset = 6,
                                                .vertex_buffer_offset = 69999,
                                                .vertex_buffer_size = 3,
                                            })));
}

TEST(UpdatePartitionedCoatIndicesTest,
     IncrementalUpdateAppendsAndShrinksVertexBufferSize) {
  PartitionedCoatIndices cache;
  UpdatePartitionedCoatIndices({1, 2, 3}, cache);

  // Append a triangle with larger vertex indices.
  UpdatePartitionedCoatIndices({1, 2, 3, 20, 21, 25}, cache,
                               /*unchanged_triangle_count=*/1);
  EXPECT_THAT(cache.converted_index_buffer, ElementsAre(1, 2, 3, 20, 21, 25));
  EXPECT_THAT(cache.partitions, ElementsAre(PartitionIs({
                                    .index_buffer_offset = 0,
                                    .vertex_buffer_offset = 0,
                                    .vertex_buffer_size = 26,
                                })));

  // Replace the second triangle with smaller indices, shrinking
  // `vertex_buffer_size` cleanly.
  UpdatePartitionedCoatIndices({1, 2, 3, 4, 5, 6}, cache,
                               /*unchanged_triangle_count=*/1);
  EXPECT_THAT(cache.converted_index_buffer, ElementsAre(1, 2, 3, 4, 5, 6));
  EXPECT_THAT(cache.partitions, ElementsAre(PartitionIs({
                                    .index_buffer_offset = 0,
                                    .vertex_buffer_offset = 0,
                                    .vertex_buffer_size = 7,
                                })));
}

TEST(UpdatePartitionedCoatIndicesTest,
     IncrementalUpdateRollsBackAcrossPartitionBoundary) {
  PartitionedCoatIndices cache;
  UpdatePartitionedCoatIndices(
      {10, 11, 12, 13, 14, 15, 20, kMax16BitIndex + 19, 21}, cache);
  ASSERT_EQ(cache.partitions.size(), 2);

  // Roll back the overflowing triangle; partition 1 is dropped and partition 0
  // drops the oversized vertex count (21 -> 16) caused by partial index 6.
  UpdatePartitionedCoatIndices({10, 11, 12, 13, 14, 15}, cache,
                               /*unchanged_triangle_count=*/2);
  EXPECT_THAT(cache.converted_index_buffer,
              ElementsAre(10, 11, 12, 13, 14, 15));
  EXPECT_THAT(cache.partitions, ElementsAre(PartitionIs({
                                    .index_buffer_offset = 0,
                                    .vertex_buffer_offset = 0,
                                    .vertex_buffer_size = 16,
                                })));
}

TEST(UpdatePartitionedCoatIndicesTest,
     IncrementalUpdateRebuildsPartitionWhenOffsetSourceRolledBack) {
  PartitionedCoatIndices cache;
  // Lookahead picks 69000 (from index 6) as partition 1's vertex_buffer_offset.
  UpdatePartitionedCoatIndices(
      {0, 1, 2, 70000, 70001, 70002, 69000, 69001, 69002}, cache);
  ASSERT_EQ(cache.partitions.size(), 2);
  EXPECT_EQ(cache.partitions[1].vertex_buffer_offset, 69000);

  // Rolling back index 6 must rebuild partition 1 anchored at 70000.
  UpdatePartitionedCoatIndices({0, 1, 2, 70000, 70001, 70002}, cache,
                               /*unchanged_triangle_count=*/2);
  EXPECT_THAT(cache.converted_index_buffer, ElementsAre(0, 1, 2, 0, 1, 2));
  EXPECT_THAT(cache.partitions, ElementsAre(PartitionIs({
                                                .index_buffer_offset = 0,
                                                .vertex_buffer_offset = 0,
                                                .vertex_buffer_size = 3,
                                            }),
                                            PartitionIs({
                                                .index_buffer_offset = 3,
                                                .vertex_buffer_offset = 70000,
                                                .vertex_buffer_size = 3,
                                            })));
}

TEST(UpdatePartitionedCoatIndicesTest,
     InProgressStrokeWrapperMatchesFullRebuildIncrementally) {
  absl::StatusOr<Brush> brush =
      Brush::Create(stock_brushes::Marker(stock_brushes::MarkerVersion::kV1),
                    Color::Black(), /*size=*/8.0f, kTestBrushEpsilon);
  ASSERT_THAT(brush, IsOk());
  absl::StatusOr<std::vector<std::pair<StrokeInputBatch, StrokeInputBatch>>>
      inputs = LoadIncrementalStrokeInputs("straight_line.binarypb");
  ASSERT_THAT(inputs, IsOk());

  auto expect_matches_fresh = [](const InProgressStrokeWrapper& wrapper) {
    const MutableMesh& mesh = wrapper.Stroke().GetMesh(0);
    absl::Span<const std::byte> raw_indices = mesh.RawIndexData();
    PartitionedCoatIndices expected;
    UpdatePartitionedCoatIndices(
        absl::MakeConstSpan(
            reinterpret_cast<const uint32_t*>(raw_indices.data()),
            raw_indices.size() / sizeof(uint32_t)),
        expected);
    ASSERT_EQ(wrapper.MeshPartitionCount(0),
              static_cast<int>(expected.partitions.size()));
    for (int p = 0; p < wrapper.MeshPartitionCount(0); ++p) {
      EXPECT_EQ(wrapper.VertexCount(0, p),
                expected.partitions[p].vertex_buffer_size);
      // Exercises the vertex subspan bounds ABSL_CHECKs.
      EXPECT_EQ(
          wrapper.GetRawVertexData(0, p).size(),
          mesh.RawVertexData().empty()
              ? size_t{0}
              : static_cast<size_t>(expected.partitions[p].vertex_buffer_size) *
                    mesh.VertexStride());
      int next_offset = p == wrapper.MeshPartitionCount(0) - 1
                            ? expected.converted_index_buffer.size()
                            : expected.partitions[p + 1].index_buffer_offset;
      absl::Span<const std::byte> actual_bytes =
          wrapper.GetRawTriangleIndexData(0, p);
      absl::Span<const uint16_t> actual_indices(
          reinterpret_cast<const uint16_t*>(actual_bytes.data()),
          actual_bytes.size() / sizeof(uint16_t));
      absl::Span<const uint16_t> expected_indices =
          absl::MakeConstSpan(expected.converted_index_buffer)
              .subspan(
                  expected.partitions[p].index_buffer_offset,
                  next_offset - expected.partitions[p].index_buffer_offset);
      EXPECT_THAT(actual_indices, ElementsAreArray(expected_indices));
    }
  };

  InProgressStrokeWrapper wrapper;
  wrapper.Start(*brush, /*noise_seed=*/0, /*base_animation_phase=*/0.0f);
  expect_matches_fresh(wrapper);
  for (const auto& [real, predicted] : *inputs) {
    ASSERT_THAT(wrapper.Stroke().EnqueueInputs(real, predicted), IsOk());
    if (!real.IsEmpty()) {
      ASSERT_THAT(wrapper.UpdateShape(real.Last().elapsed_time), IsOk());
      expect_matches_fresh(wrapper);
    }
  }
  wrapper.Stroke().FinishInputs();
  EXPECT_THAT(wrapper.UpdateShape(Duration32::Infinite()), IsOk());
  expect_matches_fresh(wrapper);
  // Repeated no-op UpdateShape after finishing keeps the cache intact.
  EXPECT_THAT(wrapper.UpdateShape(Duration32::Infinite()), IsOk());
  expect_matches_fresh(wrapper);
}

}  // namespace
}  // namespace ink::native

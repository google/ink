#include "ink/strokes/internal/jni/in_progress_stroke_native_helper.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "absl/container/inlined_vector.h"
#include "absl/log/absl_check.h"
#include "absl/log/absl_log.h"
#include "absl/status/status.h"
#include "absl/status/status_macros.h"
#include "absl/types/span.h"
#include "ink/brush/brush.h"
#include "ink/geometry/mutable_mesh.h"
#include "ink/types/duration.h"

namespace ink::native {

namespace {

using internal::PartitionedCoatIndices;
using internal::UpdatePartitionedCoatIndices;

}  // namespace

int InProgressStrokeWrapper::VertexCount(int coat_index,
                                         int mesh_partition_index) const {
  ABSL_CHECK_LT(coat_index, coat_buffer_partitions_.size());
  ABSL_CHECK_LT(mesh_partition_index,
                coat_buffer_partitions_[coat_index].partitions.size());
  return coat_buffer_partitions_[coat_index]
      .partitions[mesh_partition_index]
      .vertex_buffer_size;
}

void InProgressStrokeWrapper::Start(const Brush& brush, int noise_seed,
                                    float base_animation_phase) {
  in_progress_stroke_.Start(brush, noise_seed, base_animation_phase);
  UpdateCaches();
}

absl::Status InProgressStrokeWrapper::UpdateShape(
    Duration32 current_elapsed_time) {
  absl::InlinedVector<std::optional<uint32_t>, 1> first_changed_indices;
  ABSL_RETURN_IF_ERROR(in_progress_stroke_.UpdateShapeInternal(
      current_elapsed_time, &first_changed_indices));
  int coat_count = in_progress_stroke_.BrushCoatCount();
  if (coat_buffer_partitions_.size() != static_cast<size_t>(coat_count)) {
    UpdateCaches();
    return absl::OkStatus();
  }
  if (first_changed_indices.empty()) {
    return absl::OkStatus();
  }
  ABSL_DCHECK_EQ(first_changed_indices.size(), static_cast<size_t>(coat_count));
  for (int coat_index = 0; coat_index < coat_count; ++coat_index) {
    if (first_changed_indices[coat_index].has_value()) {
      UpdateCache(coat_index, *first_changed_indices[coat_index]);
    }
  }
  return absl::OkStatus();
}

void InProgressStrokeWrapper::UpdateCaches() {
  int coat_count = in_progress_stroke_.BrushCoatCount();
  coat_buffer_partitions_.resize(coat_count);
  for (int coat_index = 0; coat_index < coat_count; ++coat_index) {
    UpdateCache(coat_index, /*unchanged_index_count=*/0);
  }
}

namespace internal {

void UpdatePartitionedCoatIndices(absl::Span<const uint32_t> index_data,
                                  PartitionedCoatIndices& cache,
                                  int unchanged_triangle_count) {
  constexpr uint32_t kMaxVertexIndexInPartition =
      std::numeric_limits<uint16_t>::max();
  int index_count = index_data.size();
  int cached_index_count = cache.converted_index_buffer.size();
  // Partitions and `max_partition_vertex_per_triangle` are tracked per complete
  // triangle, so reuse is always aligned to whole triangles.
  int max_keep_triangles = std::min(index_count, cached_index_count) / 3;
  int keep_index_count =
      std::clamp(unchanged_triangle_count, 0, max_keep_triangles) * 3;
  if (keep_index_count > 0) {
    ABSL_DCHECK(!cache.partitions.empty());
    ABSL_DCHECK_EQ(cache.max_partition_vertex_per_triangle.size(),
                   cache.converted_index_buffer.size() / 3);
    ABSL_DCHECK_EQ(cache.partition_vertex_offset_sources.size(),
                   cache.partitions.size());
    while (!cache.partitions.empty()) {
      if (cache.partitions.back().index_buffer_offset >= keep_index_count) {
        cache.partitions.pop_back();
        cache.partition_vertex_offset_sources.pop_back();
        continue;
      }
      if (cache.partition_vertex_offset_sources.back() >= keep_index_count) {
        keep_index_count = cache.partitions.back().index_buffer_offset;
        cache.partitions.pop_back();
        cache.partition_vertex_offset_sources.pop_back();
        continue;
      }
      break;
    }
  }
  int start_index = 0;
  if (keep_index_count == 0 || cache.partitions.empty()) {
    // Clear the contents, but don't give up any of the capacity because it will
    // be filled again right away.
    cache.converted_index_buffer.clear();
    cache.max_partition_vertex_per_triangle.clear();
    cache.partitions.clear();
    cache.partition_vertex_offset_sources.clear();
    // Start the first partition, vertex_offset and index_offset start at 0.
    // This avoids an extra linear pass in the common case where everything fits
    // in 16-bit indices.
    cache.partitions.emplace_back();
    cache.partition_vertex_offset_sources.push_back(0);
  } else {
    cache.converted_index_buffer.resize(keep_index_count);
    cache.max_partition_vertex_per_triangle.resize(keep_index_count / 3);
    cache.partitions.back().vertex_buffer_size =
        static_cast<int>(cache.max_partition_vertex_per_triangle.back()) + 1;
    start_index = keep_index_count;
  }
  for (int i = start_index; i < index_count; ++i) {
    uint32_t overall_vertex_index = index_data[i];
    uint32_t current_vertex_offset =
        cache.partitions.back().vertex_buffer_offset;

    // If this fits into the current partition, add it to the buffer and
    // update where the partition's portion of the vertex buffer ends.
    if (overall_vertex_index >= current_vertex_offset &&
        overall_vertex_index - current_vertex_offset <=
            kMaxVertexIndexInPartition) {
      int vertex_index_in_partition =
          static_cast<int>(overall_vertex_index - current_vertex_offset);
      cache.converted_index_buffer.push_back(vertex_index_in_partition);
      PartitionedCoatIndices::Partition& current_partition =
          cache.partitions.back();
      current_partition.vertex_buffer_size = std::max(
          current_partition.vertex_buffer_size, vertex_index_in_partition + 1);
      if (i % 3 == 2) {
        cache.max_partition_vertex_per_triangle.push_back(
            static_cast<uint16_t>(current_partition.vertex_buffer_size - 1));
      }
      continue;
    }

    // Otherwise, we need to resize down to the last complete triangle and
    // start a new partition.
    cache.converted_index_buffer.resize(i / 3 * 3);
    ABSL_LOG_EVERY_N_SEC(WARNING, 1)
        << "Triangle index data exceeds 16-bit limit, attempting to "
        << "partition into " << cache.partitions.size() + 1 << " partitions.";
    // Rewind to just before the new partition.
    i = cache.converted_index_buffer.size() - 1;
    // Find the next span of complete triangles in the index buffer that can be
    // represented as 16-bit indices into a subspan of the vertex buffer.
    uint32_t max_later_overall_vertex_index = 0;
    uint32_t min_later_overall_vertex_index =
        std::numeric_limits<uint32_t>::max();
    int min_later_vertex_source_index = i + 1;
    for (int tri_start = i + 1; tri_start < index_count; tri_start += 3) {
      uint32_t candidate_min = min_later_overall_vertex_index;
      uint32_t candidate_max = max_later_overall_vertex_index;
      int candidate_min_source = min_later_vertex_source_index;
      int tri_end = std::min(tri_start + 3, index_count);
      for (int later_i = tri_start; later_i < tri_end; ++later_i) {
        if (index_data[later_i] < candidate_min) {
          candidate_min = index_data[later_i];
          candidate_min_source = later_i;
        }
        candidate_max = std::max(candidate_max, index_data[later_i]);
      }
      if (candidate_max - candidate_min > kMaxVertexIndexInPartition) {
        // Speaking of hopefully unlikely edge-cases, we do need to be able to
        // fit at least one triangle into a partition to make progress and
        // avoid an infinite loop. Bail out if the next triangle's vertex
        // indices can't fit within a 16-bit-max span.
        if (tri_start == i + 1) {
          ABSL_LOG_EVERY_N_SEC(ERROR, 1)
              << "Partitioning failed because the span of the next "
              << "triangle's vertices is more than the 16-bit limit, giving "
              << "up and truncating.";
          return;
        }
        break;
      }
      min_later_overall_vertex_index = candidate_min;
      max_later_overall_vertex_index = candidate_max;
      min_later_vertex_source_index = candidate_min_source;
    }
    // The _first_ index is very unlikely to exceed the 16-bit limit. But for
    // full generality, avoid creating an extra empty partition in that case.
    // If the partition is non-empty, then close it and start a new one.
    if (!cache.converted_index_buffer.empty()) {
      cache.partitions.emplace_back();
      cache.partition_vertex_offset_sources.push_back(0);
    }
    // Set the start bounds of the new partition.
    PartitionedCoatIndices::Partition& current_partition =
        cache.partitions.back();
    current_partition.index_buffer_offset = i + 1;
    current_partition.vertex_buffer_offset = min_later_overall_vertex_index;
    cache.partition_vertex_offset_sources.back() =
        min_later_vertex_source_index;
  }
}

}  // namespace internal

void InProgressStrokeWrapper::UpdateCache(int coat_index,
                                          uint32_t unchanged_index_count) {
  const MutableMesh& mesh = in_progress_stroke_.GetMesh(coat_index);
  ABSL_CHECK_EQ(mesh.IndexStride(), sizeof(uint32_t))
      << "Unsupported index stride: " << mesh.IndexStride();
  const absl::Span<const std::byte>& raw_index_data = mesh.RawIndexData();
  int index_count = raw_index_data.size() / sizeof(uint32_t);
  ABSL_CHECK_EQ(index_count, mesh.TriangleCount() * 3);
  int clamped_unchanged_index_count =
      unchanged_index_count >= static_cast<uint32_t>(index_count)
          ? index_count
          : static_cast<int>(unchanged_index_count);
  int unchanged_triangle_count = clamped_unchanged_index_count / 3;
  UpdatePartitionedCoatIndices(
      absl::MakeConstSpan(
          reinterpret_cast<const uint32_t*>(raw_index_data.data()),
          index_count),
      coat_buffer_partitions_[coat_index], unchanged_triangle_count);
}

int InProgressStrokeWrapper::MeshPartitionCount(int coat_index) const {
  ABSL_CHECK_LT(coat_index, coat_buffer_partitions_.size());
  return coat_buffer_partitions_[coat_index].partitions.size();
}

absl::Span<const std::byte> InProgressStrokeWrapper::GetRawVertexData(
    int coat_index, int mesh_partition_index) const {
  ABSL_CHECK_LT(coat_index, coat_buffer_partitions_.size());
  ABSL_CHECK_LT(mesh_partition_index,
                coat_buffer_partitions_[coat_index].partitions.size());
  const absl::Span<const std::byte> raw_vertex_data =
      in_progress_stroke_.GetMesh(coat_index).RawVertexData();
  if (raw_vertex_data.empty()) {
    return raw_vertex_data;
  }
  const PartitionedCoatIndices::Partition& partition =
      coat_buffer_partitions_[coat_index].partitions[mesh_partition_index];
  uint16_t vertex_stride =
      in_progress_stroke_.GetMesh(coat_index).VertexStride();
  ABSL_CHECK_LE(0, partition.vertex_buffer_offset);
  ABSL_CHECK_LE(
      (partition.vertex_buffer_offset + partition.vertex_buffer_size) *
          vertex_stride,
      raw_vertex_data.size());
  return raw_vertex_data.subspan(partition.vertex_buffer_offset * vertex_stride,
                                 partition.vertex_buffer_size * vertex_stride);
}

absl::Span<const std::byte> InProgressStrokeWrapper::GetRawTriangleIndexData(
    int coat_index, int mesh_partition_index) const {
  ABSL_CHECK_LT(coat_index, coat_buffer_partitions_.size());
  ABSL_CHECK_LT(mesh_partition_index,
                coat_buffer_partitions_[coat_index].partitions.size());
  const PartitionedCoatIndices& cache = coat_buffer_partitions_[coat_index];
  const std::vector<uint16_t>& triangle_index_data =
      cache.converted_index_buffer;
  if (triangle_index_data.empty()) {
    return absl::Span<const std::byte>();
  }
  const PartitionedCoatIndices::Partition& partition =
      cache.partitions[mesh_partition_index];
  ABSL_CHECK_LE(0, partition.index_buffer_offset);
  int next_partition_index_buffer_offset =
      mesh_partition_index == static_cast<int>(cache.partitions.size()) - 1
          ? triangle_index_data.size()
          : cache.partitions[mesh_partition_index + 1].index_buffer_offset;
  int partition_index_buffer_size =
      next_partition_index_buffer_offset - partition.index_buffer_offset;
  ABSL_CHECK_LE(partition.index_buffer_offset + partition_index_buffer_size,
                triangle_index_data.size());
  return absl::Span<const std::byte>(
      reinterpret_cast<const std::byte*>(triangle_index_data.data() +
                                         partition.index_buffer_offset),
      partition_index_buffer_size * sizeof(uint16_t));
}

}  // namespace ink::native

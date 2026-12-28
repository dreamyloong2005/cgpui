#include "../mesh_submission_internal.hpp"
#include "mesh_snapshot_internal.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

namespace cgpui {
namespace {
constexpr std::size_t max_indices = 3 * 262144;

bool valid_layout(MeshLayout layout) {
  const auto [stride, position, color] = layout;
  if (stride < 28 || stride > 256 || (stride | position | color) % 4) return false;
  return position <= stride - 12 && color <= stride - 16 &&
         (position + 12 <= color || color + 16 <= position);
}

bool valid_state(const MeshDescriptor& desc) {
  const auto in_range = [](float x) { return x >= 0 && x <= 1; };
  const auto [r, g, b, a] = desc.clear;
  return in_range(r) && in_range(g) && in_range(b) && a == 1 &&
      (desc.depth == MeshDepth::less || desc.depth == MeshDepth::less_equal ||
       desc.depth == MeshDepth::always) &&
      (desc.blend == MeshBlend::opaque || desc.blend == MeshBlend::source_over);
}

bool valid_ranges(const MeshDescriptor& desc) {
  if (desc.ranges.size() > 256) return false;
  std::size_t drawn = 0;
  for (auto [first, count] : desc.ranges) {
    if (!count || first % 3 || count % 3 || first >= desc.indices.size() ||
        count > desc.indices.size() - first || count > max_indices - drawn) return false;
    drawn += count;
  }
  return true;
}

auto invalid(const char* message) {
  return std::unexpected(Error{ErrorCode::invalid_argument, message});
}
} // namespace

Result<void> MeshPass::support(RendererBackend backend) {
#ifdef _WIN32
  if (backend == RendererBackend::dx12) return {};
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
  if (backend == RendererBackend::vulkan) return {};
#endif
#if defined(__APPLE__) && TARGET_OS_OSX
  if (backend == RendererBackend::metal) return {};
#endif
  return std::unexpected(Error{ErrorCode::unsupported_platform, "S3 requires DX12, Vulkan or macOS Metal"});
}

MeshPass::MeshPass(detail::MeshSnapshot&& data)
    : width(data.info.width), height(data.info.height), program(std::move(data.info.program)), layout(data.info.layout),
      vertices(std::move(data.vertices)), indices(std::move(data.indices)), ranges(std::move(data.ranges)),
      depth(data.info.depth), depth_write(data.info.depth_write), blend(data.info.blend),
      clear(data.info.clear), params(data.info.params), compute_input(std::move(data.compute)),
      filter_input(std::move(data.filter)), mesh_input(std::move(data.mesh)) {}

Result<MeshPass::Handle> MeshPass::create(const MeshDescriptor& desc) {
  auto data = detail::MeshSnapshot::capture(desc, false);
  if (!data) return std::unexpected(data.error());
  return Handle(new MeshPass(std::move(*data)));
}

Result<detail::MeshSnapshot> detail::MeshSnapshot::capture(const MeshDescriptor& desc, bool sampled) {
  static_assert(sizeof(float) == 4);
  if (!desc.program || desc.program->sampled() != sampled)
    return invalid(sampled ? "S5 requires a sampled mesh program" : "S3 requires a standalone mesh program");
  if (!desc.width || !desc.height || desc.width > 4096 || desc.height > 4096 ||
      std::uint64_t{desc.width} * desc.height > detail::max_mesh_pixels)
    return invalid("S3 requires axes 1..4096 and at most 4194304 pixels");
  if (!valid_layout(desc.layout) || desc.vertices.empty() ||
      desc.vertices.size() > 4 * 1024 * 1024 || desc.vertices.size_bytes() % desc.layout.stride)
    return invalid("S3 requires complete aligned float3 and float4 records within 16 MiB");
  const auto count = desc.vertices.size_bytes() / desc.layout.stride;
  if (desc.indices.empty() || desc.indices.size() % 3 || desc.indices.size() > max_indices ||
      !std::ranges::all_of(desc.indices, [&](auto i) { return i < count; }) || !valid_ranges(desc))
    return invalid("S3 requires in-range indexed triangles, at most 262144 triangles and 256 ranges");
  const auto finite = [](float x) { return std::isfinite(x); };
  if (!valid_state(desc) || !std::ranges::all_of(desc.params, finite) ||
      !std::ranges::all_of(desc.vertices, finite))
    return invalid("S3 requires finite vertex and parameter data, opaque clear and valid depth/blend states");
  MeshSnapshot result{.info = desc};
  result.info.vertices = {};
  result.info.indices = {};
  result.info.ranges = {};
  result.vertices.assign(desc.vertices.begin(), desc.vertices.end());
  result.indices.assign(desc.indices.begin(), desc.indices.end());
  if (desc.ranges.empty()) result.ranges.push_back({0, static_cast<std::uint32_t>(desc.indices.size())});
  else result.ranges.assign(desc.ranges.begin(), desc.ranges.end());
  return result;
}

std::uint64_t MeshPass::renders() const { return renders_.load(std::memory_order_relaxed); }
std::uint64_t MeshPass::reuses() const { return reuses_.load(std::memory_order_relaxed); }

} // namespace cgpui

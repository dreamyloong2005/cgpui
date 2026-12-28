#include "metal_pass_plan_internal.hpp"

#include <algorithm>

namespace cgpui::detail {
namespace {

bool contains(const auto& batch, const auto& handle) {
  const auto requests = batch.requests();
  return std::ranges::find(requests, handle) != requests.end();
}

bool append(auto& batch, const auto& handle, std::uint64_t budget) {
  const auto pixels = std::uint64_t(handle->width) * handle->height;
  if (batch.count == batch.slots.size() || batch.pixels + pixels > budget) return false;
  batch.slots[batch.count++] = handle;
  batch.pixels += pixels;
  return true;
}

} // namespace

Result<void> MetalPassPlan::add(const ImageFilter::Handle& filter) {
  if (!contains(filters, filter) && !append(filters, filter, max_filter_pixels))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Metal filter target budget exceeded"});
  return {};
}

Result<void> MetalPassPlan::add(const ComputePass::Handle& job) {
  if (contains(computes, job)) return {};
  if (job->program->metal_compute().empty())
    return std::unexpected(Error{ErrorCode::unsupported_platform, "Missing Metal compute target"});
  if (inputs + job->input.size() > max_compute_inputs || !append(computes, job, max_compute_pixels))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Metal compute target budget exceeded"});
  inputs += job->input.size();
  return {};
}

Result<void> MetalPassPlan::add(const MeshPass::Handle& root) {
  if (contains(meshes, root)) return {};
  const auto chain = mesh_chain(root);
  if (chain.compute) {
    if (auto ok = add(chain.compute); !ok) return ok;
  }
  if (chain.filter) {
    if (auto ok = add(chain.filter); !ok) return ok;
  }
  for (const auto& mesh : chain.ordered()) {
    if (contains(meshes, mesh)) continue;
    if (mesh->program->metal_vertex().empty() || mesh->program->metal_fragment().empty())
      return std::unexpected(Error{ErrorCode::unsupported_platform, "Missing Metal mesh target"});
    if (!append(meshes, mesh, max_mesh_pixels))
      return std::unexpected(Error{ErrorCode::invalid_argument, "Metal mesh target budget exceeded"});
  }
  return {};
}

Result<void> MetalPassPlan::add(const NativePass::Handle& pass) {
  if (!pass || pass.use_count() == 0)
    return std::unexpected(Error{ErrorCode::invalid_argument, "Metal planning requires an owned native pass"});
  if (pass->backend != RendererBackend::metal)
    return std::unexpected(Error{ErrorCode::unsupported_platform, "Metal native pass backend mismatch"});
  if (!contains(native, pass) && !append(native, pass, max_native_pixels))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Metal native pass target budget exceeded"});
  return {};
}

Result<void> MetalPassPlan::validate_limits(std::size_t threads, std::size_t buffer_bytes) const {
  for (const auto& job : computes.requests()) {
    if (job->program->group_size() > threads || job->input.size() * sizeof(std::uint32_t) > buffer_bytes ||
        job->output_count * sizeof(std::uint32_t) > buffer_bytes)
      return std::unexpected(Error{ErrorCode::unsupported_platform, "Metal compute exceeds device limits"});
  }
  return {};
}

} // namespace cgpui::detail

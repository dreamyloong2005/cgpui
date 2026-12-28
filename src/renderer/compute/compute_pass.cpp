#include "../compute_submission_internal.hpp"

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

namespace cgpui {
namespace {
auto invalid(const char* reason) {
  return std::unexpected(Error{ErrorCode::invalid_argument, reason});
}
} // namespace

Result<void> ComputePass::support(RendererBackend backend) {
#ifdef _WIN32
  if (backend == RendererBackend::dx12) return {};
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
  if (backend == RendererBackend::vulkan) return {};
#endif
#if defined(__APPLE__) && TARGET_OS_OSX
  if (backend == RendererBackend::metal) return {};
#endif
  return std::unexpected(Error{ErrorCode::unsupported_platform, "S4 requires DX12, Vulkan or macOS Metal"});
}

ComputePass::ComputePass(const ComputeDescriptor& desc, std::uint32_t count)
    : width(desc.width), height(desc.height), program(desc.program), input(desc.input.begin(), desc.input.end()),
      output_count(desc.output_count), groups(count), user(desc.user) {}

Result<ComputePass::Handle> ComputePass::create(const ComputeDescriptor& desc) {
  if (!desc.program) return invalid("S4 requires a loaded compute program");
  if (!desc.width || !desc.height || desc.width > 4096 || desc.height > 4096 ||
      std::uint64_t{desc.width} * desc.height > detail::max_compute_pixels)
    return invalid("S4 requires axes 1..4096 and at most 4194304 pixels");
  if (!desc.output_count || desc.output_count > max_outputs || desc.output_count > desc.width)
    return invalid("S4 requires 1..4096 output slots with at least one column per slot");
  if (desc.input.empty() || desc.input.size() > max_inputs)
    return invalid("S4 requires 1..1048576 input elements");
  const auto threads = desc.program->group_size();
  if (threads != 32 && threads != 64 && threads != 128)
    return invalid("S4 requires a supported one-dimensional thread group");
  const auto count = 1u + static_cast<std::uint32_t>((desc.input.size() - 1) / threads);
  if (count > max_groups) return invalid("S4 dispatch exceeds 16384 groups");
  return Handle(new ComputePass(desc, count));
}

std::uint64_t ComputePass::dispatches() const { return dispatches_.load(std::memory_order_relaxed); }

} // namespace cgpui

#include "native_state_internal.hpp"

#include <algorithm>
#include <array>

namespace cgpui::detail {

Result<void> NativeSubmission::bind(std::span<const NativePass::Handle> passes, RendererBackend backend,
                                    std::shared_ptr<NativeDevice>& owner) {
  if (passes.empty()) return {};
  if (passes.size() > max_frame_native_passes)
    return std::unexpected(Error{ErrorCode::invalid_argument, "native pass count exceeds limit"});
  // Validate the whole batch before claiming any fresh pass. Renderers
  // sharing jobs in opposite draw orders must acquire locks in one order.
  std::array<NativePass::State*, max_frame_native_passes> storage{};
  auto states = std::span{storage}.first(passes.size());
  for (std::size_t i = 0; i < passes.size(); ++i) {
    if (passes[i] && passes[i].use_count() == 0)
      return std::unexpected(Error{ErrorCode::invalid_argument, "native submission requires an owned pass"});
    if (!passes[i] || passes[i]->backend != backend)
      return std::unexpected(Error{ErrorCode::unsupported_platform, "native pass backend mismatch"});
    states[i] = passes[i]->state_.get();
  }
  std::ranges::sort(states);
  states = states.first(std::ranges::unique(states).begin() - states.begin());
  std::array<std::unique_lock<std::mutex>, max_frame_native_passes> locks;
  for (std::size_t i = 0; i < states.size(); ++i) {
    auto& state = *states[i];
    locks[i] = std::unique_lock{state.mutex};
    // Compare control blocks, not recycled device addresses.
    if (state.bound && (!owner || state.device.owner_before(owner) || owner.owner_before(state.device)))
      return std::unexpected(Error{ErrorCode::invalid_argument, "native pass device is foreign or expired"});
  }
  if (!owner) owner = std::make_shared<NativeDevice>();
  for (auto* state : states) {
    state->device = owner;
    state->bound = true;
  }
  // Provider destructors must not run under pass locks.
  for (auto& lock : locks) if (lock.owns_lock()) lock.unlock();
  owner->prepare(passes);
  return {};
}

void NativeSubmission::record(const NativePass& pass, const Dx12NativeContext& context) noexcept {
  const auto& state = *pass.state_;
  std::get<Dx12NativeRecorder>(state.recorder)(context, state.payload.get());
}

void NativeSubmission::record(const NativePass& pass, const VulkanNativeContext& context) noexcept {
  const auto& state = *pass.state_;
  std::get<VulkanNativeRecorder>(state.recorder)(context, state.payload.get());
}

void NativeSubmission::record(const NativePass& pass, const MetalNativeContext& context) noexcept {
  const auto& state = *pass.state_;
  std::get<MetalNativeRecorder>(state.recorder)(context, state.payload.get());
}

} // namespace cgpui::detail

#include "native_submission_internal.hpp"

#include <algorithm>

namespace cgpui::detail {

// A provider may keep an image across polls without holding a device object
// in the long-lived application payload. Track identities, not draw indices.
void NativeDevice::prepare(std::span<const NativePass::Handle> passes) {
  for (auto& entry : entries) {
    const auto pass = entry.pass.lock();
    if (!pass || !std::ranges::contains(passes, pass)) entry = {};
  }
  for (const auto& pass : passes) {
    if (std::ranges::any_of(entries, [&](const auto& entry) { return entry.pass.lock() == pass; })) continue;
    // bind() has validated a batch of at most entries.size() unique passes.
    auto free = std::ranges::find_if(entries, [](const auto& entry) { return entry.pass.expired(); });
    free->pass = pass;
  }
}

std::shared_ptr<void>* NativeDevice::slot(const NativePass& pass) noexcept {
  for (auto& entry : entries) {
    if (entry.pass.lock().get() != &pass) continue;
    // A recording is not a submission. Do not publish a replacement on
    // another provider's validation failure or a failed swapchain acquire.
    if (!entry.candidate) entry.candidate = entry.cache;
    return &*entry.candidate;
  }
  return nullptr;
}

void NativeDevice::commit() noexcept {
  for (auto& entry : entries) {
    if (entry.candidate) entry.cache = std::move(*entry.candidate);
    entry.candidate.reset();
  }
}

void NativeDevice::discard() noexcept {
  for (auto& entry : entries) entry.candidate.reset();
}

} // namespace cgpui::detail

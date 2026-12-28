#include "observer_state_internal.hpp"

namespace cgpui {

detail::AsyncStamp FrameObserver::State::async_stamp() noexcept {
  if (!attached || !requests.enabled()) return {};
  return {requests.epoch(), ++invocation};
}

void FrameObserver::State::invalidate(std::uint64_t epoch, AsyncInvalidation record) noexcept {
  if (!attached || excluded_.contains(record.window.value)) return;
  record.revision = resource_revision;
  requests.push(epoch, record, order);
}

void FrameObserver::set_async_limit(std::size_t entries) {
  state_->requests.configure(entries);
}

std::optional<AsyncInvalidation> FrameObserver::take_async_invalidation() {
  return state_->requests.take();
}

} // namespace cgpui

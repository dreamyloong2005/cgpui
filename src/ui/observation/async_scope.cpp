#include "async_scope_internal.hpp"

#include <utility>

namespace cgpui::detail {

CallbackPause::CallbackPause(AsyncScope*& slot, DispatchScope*& dispatch) noexcept
    : slot_(slot), parent_(std::exchange(slot, nullptr)),
      dispatch_(dispatch), event_(std::exchange(dispatch, nullptr)) {}

CallbackPause::~CallbackPause() {
  dispatch_ = event_;
  slot_ = parent_;
}

AsyncScope::AsyncScope(AsyncScope*& slot, DispatchScope*& dispatch,
                       const std::weak_ptr<FrameSink>& sink, AsyncOrigin origin, std::uint64_t id) noexcept
    : pause_(slot, dispatch), origin_(origin), id_(id) {
  if (const auto observer = sink.lock()) {
    stamp_ = observer->async_stamp();
    if (!stamp_.invocation) return;
    sink_ = sink;
    slot = this;
  }
}

void AsyncScope::request(WindowRuntimeId window, DispatchInvalidation kind) const noexcept {
  if (const auto observer = sink_.lock())
    observer->invalidate(stamp_.epoch, {window, origin_, id_, stamp_.invocation, kind, 0, 0});
}

} // namespace cgpui::detail

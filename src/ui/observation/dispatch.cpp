#include "dispatch_internal.hpp"

#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::detail {

DispatchScope::DispatchScope(DispatchScope*& slot, const std::weak_ptr<FrameSink>& sink,
                             WindowRuntimeId window)
    : slot_(slot), parent_(std::exchange(slot, nullptr)), window_(window) {
  if (const auto observer = sink.lock()) {
    config_ = observer->dispatch_config(window);
    if (!config_.limit) return;
    sink_ = sink;
    slot_ = this;
  }
}

DispatchScope::~DispatchScope() { slot_ = parent_; }

void DispatchScope::request(WindowRuntimeId window, DispatchInvalidation kind) {
  if (sealed_ || window != window_) return;
  strongest_ = std::max(strongest_, kind);
  if (handler_) *handler_ = std::max(*handler_, kind);
}

void DispatchScope::expect_elements(std::size_t depth) {
  // Reuse the already resolved route. One pass and the fallback view are
  // typical, but deep routes can stop early and clicks can add a second pass.
  hint_ = std::min(config_.limit, std::min<std::size_t>(depth, 31) + 1);
}

void DispatchScope::append(DispatchStep step) {
  if (sealed_) return;
  if (!trace_) {
    trace_ = std::make_shared<DispatchTrace>();
    if (hint_ > 1 && !step.result.consumed && !step.result.cancelled)
      trace_->steps.reserve(hint_);
  }
  if (trace_->steps.size() < config_.limit) trace_->steps.push_back(step);
  else trace_->truncated = true;
}

DispatchReport::DispatchReport(DispatchScope* scope, const WindowRuntimeContext& context)
    : scope_(scope) {
  if (!scope_) return;
  scope_->sealed_ = true;
  if (scope_->trace_) scope_->trace_->invalidation = scope_->strongest_;
  scope_->callback_ = &context;
}

DispatchReport::~DispatchReport() {
  if (scope_) scope_->callback_ = nullptr;
}

std::shared_ptr<const DispatchTrace> DispatchScope::read(
    const WindowRuntimeContext& context, const FrameSink& sink) const {
  if (&context != callback_ || context.window_runtime_id != window_ ||
      sink_.lock().get() != &sink) return {};
  const auto current = sink.dispatch_config(window_);
  return current.limit && current.epoch == config_.epoch ? trace_ : nullptr;
}

} // namespace cgpui::detail

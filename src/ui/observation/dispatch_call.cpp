#include "dispatch_call_internal.hpp"

#include <utility>

namespace cgpui::detail {

DispatchCall::DispatchCall(DispatchScope& scope)
    : scope_(scope), outer_(std::exchange(scope.handler_, &requests_)),
      start_(std::chrono::steady_clock::now()) {}

DispatchCall::~DispatchCall() { scope_.handler_ = outer_; }

EventResult DispatchCall::finish(DispatchStep step) {
  const auto duration = std::chrono::steady_clock::now() - start_;
  step.elapsed_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
  step.invalidation = requests_;
  scope_.append(step);
  return step.result;
}

} // namespace cgpui::detail

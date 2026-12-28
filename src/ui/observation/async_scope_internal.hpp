#pragma once

#include "sink_internal.hpp"
#include "cgpui/ui/observation/invalidation.hpp"

namespace cgpui::detail {
class AsyncScope;

// A nested event, draw, or native notification is not an invalidation by its caller.
// Restore both outer scopes, even when the nested operation has tracing off.
class CallbackPause {
 public:
  template <class Diagnostics>
  explicit CallbackPause(Diagnostics& d) noexcept : CallbackPause(d.async_, d.dispatch_) {}
  CallbackPause(AsyncScope*& slot, DispatchScope*& dispatch) noexcept;
  ~CallbackPause();
  CallbackPause(const CallbackPause&) = delete;
  CallbackPause& operator=(const CallbackPause&) = delete;

 private:
  AsyncScope*& slot_;
  AsyncScope* parent_;
  DispatchScope*& dispatch_;
  DispatchScope* event_;
};

// A callback shadows both the dispatch that pumped it and any outer callback.
// The slots belong to this runtime, never to the thread or the observer.
class AsyncScope {
 public:
  template <class Diagnostics>
  AsyncScope(Diagnostics& d, AsyncOrigin origin, std::uint64_t id = 0) noexcept
      : AsyncScope(d.async_, d.dispatch_, d.observation_, origin, id) {}
  AsyncScope(const AsyncScope&) = delete;
  AsyncScope& operator=(const AsyncScope&) = delete;
  void request(WindowRuntimeId window, DispatchInvalidation kind) const noexcept;

 private:
  AsyncScope(AsyncScope*& slot, DispatchScope*& dispatch, const std::weak_ptr<FrameSink>& sink,
             AsyncOrigin origin, std::uint64_t id) noexcept;
  CallbackPause pause_;
  std::weak_ptr<FrameSink> sink_;
  AsyncStamp stamp_;
  AsyncOrigin origin_;
  std::uint64_t id_;
};

} // namespace cgpui::detail

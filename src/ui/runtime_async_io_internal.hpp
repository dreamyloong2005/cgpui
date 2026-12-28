#pragma once

#include "cgpui/ui/async_io_hook.hpp"
#include "cgpui/ui/task_priority.hpp"

#include <atomic>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace cgpui {

namespace detail {

enum class AsyncIoHookStatus { active, queued, complete, cancelled };

struct AsyncIoHookState {
  mutable std::mutex mutex;
  WindowRuntime* runtime = nullptr;
  AsyncIoId id{};
  std::atomic<AsyncIoHookStatus> status = AsyncIoHookStatus::active;
};

} // namespace detail

class WindowRuntime::RuntimeAsyncIoRegistry {
 public:
  struct Completion {
    AsyncIoId id;
    TaskPriority priority = TaskPriority::normal;
    AsyncIoResult result;
    std::weak_ptr<detail::AsyncIoHookState> state;
  };

  [[nodiscard]] AsyncIoHook create(
      WindowRuntime& runtime,
      TaskPriority priority,
      AsyncIoCompletionCallback callback);
  [[nodiscard]] bool notify(AsyncIoId id, AsyncIoResult result);
  [[nodiscard]] bool cancel(AsyncIoId id, AsyncIoCompletionCallback& retired_callback);
  [[nodiscard]] bool has_completions() const;
  [[nodiscard]] std::vector<Completion> take_completions();
  [[nodiscard]] AsyncIoCompletionCallback complete(const Completion& completion);
  void shutdown();

 private:
  struct Record {
    TaskPriority priority = TaskPriority::normal;
    AsyncIoCompletionCallback callback;
    std::shared_ptr<detail::AsyncIoHookState> state;
  };
  using Records = std::unordered_map<std::uint64_t, Record>;

  mutable std::mutex mutex_;
  bool closed_ = false;
  Records records_;
  std::vector<Completion> completions_;
  std::uint64_t next_id_ = 1;
};

} // namespace cgpui

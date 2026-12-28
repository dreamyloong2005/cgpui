#pragma once

#include "../../src/renderer/native_completion_observer_internal.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <memory>

namespace lab::native {

class CompletionAudit final : private cgpui::detail::NativeCompletionObserver {
 public:
  CompletionAudit();
  ~CompletionAudit();
  CompletionAudit(const CompletionAudit&) = delete;
  CompletionAudit& operator=(const CompletionAudit&) = delete;
  bool completed(std::chrono::milliseconds timeout = std::chrono::seconds(2)) const;

 private:
  enum class Status { pending, succeeded, failed };
  struct Batch {
    std::size_t callbacks = 0;
    bool captured = false;
    std::atomic<Status> status{Status::pending};
  };
  using Batches = std::array<Batch, 18>;
  std::shared_ptr<Batches> batches_ = std::make_shared<Batches>();
  std::size_t recorded_ = 0;
  Report record(std::size_t callbacks, bool captured) override;
};

} // namespace lab::native

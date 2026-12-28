#pragma once

#include "../../src/renderer/metal/metal_external_observer_internal.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <memory>

namespace lab::external::metal {

class CompletionAudit final : private cgpui::detail::MetalExternalObserver {
 public:
  explicit CompletionAudit(bool queue);
  ~CompletionAudit();
  CompletionAudit(const CompletionAudit&) = delete;
  CompletionAudit& operator=(const CompletionAudit&) = delete;
  bool completed(std::chrono::milliseconds timeout = std::chrono::seconds(2)) const;

 private:
  enum class Status { pending, succeeded, failed };
  struct Batch {
    std::size_t images = 0;
    bool captured = false;
    std::atomic<Status> status{Status::pending};
  };
  using Batches = std::array<Batch, 20>;
  std::shared_ptr<Batches> batches_ = std::make_shared<Batches>();
  const bool queue_;
  std::size_t recorded_ = 0;
  Report record(std::size_t images, bool captured) override;
};

} // namespace lab::external::metal

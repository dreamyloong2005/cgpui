#pragma once

#include "../../src/renderer/compute_completion_observer_internal.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <vector>

namespace lab::compute {

class CompletionAudit final : private cgpui::detail::ComputeCompletionObserver {
 public:
  enum class Workload { standalone, graph, rejected_graph };
  explicit CompletionAudit(Workload workload = Workload::standalone);
  ~CompletionAudit();
  CompletionAudit(const CompletionAudit&) = delete;
  CompletionAudit& operator=(const CompletionAudit&) = delete;
  bool completed(std::chrono::milliseconds timeout = std::chrono::seconds(2)) const;

 private:
  enum class Status { pending, success, failed };
  struct Batch {
    std::size_t dispatches;
    bool captured;
    std::shared_ptr<std::atomic<Status>> state;
  };
  const Workload workload_;
  std::vector<Batch> batches_;
  Report record(std::size_t dispatches, bool captured) override;
};

} // namespace lab::compute

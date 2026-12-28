#include "completion.hpp"

#include <algorithm>
#include <iostream>
#include <thread>

namespace lab::compute {

CompletionAudit::CompletionAudit(Workload workload) : workload_(workload) {
  if (!current) current = this;
}

CompletionAudit::~CompletionAudit() {
  if (current == this) current = nullptr;
}

CompletionAudit::Report CompletionAudit::record(std::size_t dispatches, bool captured) {
  auto state = std::make_shared<std::atomic<Status>>(Status::pending);
  batches_.push_back({dispatches, captured, state});
  return [state](bool success) noexcept {
    auto expected = Status::pending;
    const auto result = success ? Status::success : Status::failed;
    // A duplicate must never mask a missing or previously failed completion.
    if (!state->compare_exchange_strong(expected, result)) state->store(Status::failed);
  };
}

bool CompletionAudit::completed(std::chrono::milliseconds timeout) const {
  using namespace std::chrono_literals;
  // S4: six reference frames, twelve uncaptured, clipped fifth, post-budget,
  // wrong-target recovery, single maximum input, then resized. S5: four
  // references on either side of twelve uncaptured, one dispatch each.
  // Empty, fully clipped and rejected frames must never contribute a batch.
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  const auto waiting = [](const Batch& batch) { return batch.state->load() == Status::pending; };
  while (std::ranges::any_of(batches_, waiting) && std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(2ms);
  const bool graph = workload_ != Workload::standalone;
  const bool rejected = workload_ == Workload::rejected_graph;
  const auto first_uncaptured = graph ? 4u : 6u;
  bool shape = current == this && batches_.size() == (rejected ? 0u : graph ? 20u : 23u);
  std::size_t frames = 0, dispatches = 0, uncaptured = 0, jobs = 0, failed = 0, pending = 0;
  for (std::size_t i = 0; i < batches_.size(); ++i) {
    const auto& batch = batches_[i];
    if (batch.captured != (i < first_uncaptured || i >= first_uncaptured + 12) ||
        batch.dispatches != (graph || i == 21 ? 1u : 4u)) shape = false;
    const auto status = batch.state->load();
    if (status == Status::pending) { ++pending; continue; }
    if (status == Status::failed) { ++failed; continue; }
    ++frames;
    dispatches += batch.dispatches;
    if (!batch.captured) { ++uncaptured; jobs += batch.dispatches; }
  }
  const bool totals = graph ? frames == 20 && dispatches == 20 && uncaptured == 12 && jobs == 12
                            : frames == 23 && dispatches == 89 && uncaptured == 12 && jobs == 48;
  const bool ok = shape && !failed && !pending && (rejected ? !frames : totals);
  std::cout << (graph ? "graph" : "compute") << ".completion frames=" << frames << " dispatches=" << dispatches
            << " uncaptured_frames=" << uncaptured << " uncaptured_dispatches=" << jobs
            << " failed=" << failed << " pending=" << pending << " ok=" << ok << '\n';
  return ok;
}

} // namespace lab::compute

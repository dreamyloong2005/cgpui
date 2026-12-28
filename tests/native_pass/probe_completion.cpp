#include "probe_completion.hpp"

#include <algorithm>
#include <iostream>
#include <thread>

namespace lab::native {

CompletionAudit::CompletionAudit() {
  if (!current) current = this;
}

CompletionAudit::~CompletionAudit() {
  if (current == this) current = nullptr;
}

CompletionAudit::Report CompletionAudit::record(std::size_t callbacks, bool captured) {
  const auto index = recorded_++;
  if (index >= batches_->size()) return [](bool) noexcept {}; // recorded_ fails the shape check
  auto& batch = (*batches_)[index];
  batch.callbacks = callbacks;
  batch.captured = captured;
  // Completion can be late or off-thread. Keep only the audit storage alive.
  const std::shared_ptr<std::atomic<Status>> status{batches_, &batch.status};
  return [status](bool success) noexcept {
    auto expected = Status::pending;
    const auto result = success ? Status::succeeded : Status::failed;
    if (!status->compare_exchange_strong(expected, result)) status->store(Status::failed);
  };
}

bool CompletionAudit::completed(std::chrono::milliseconds timeout) const {
  using namespace std::chrono_literals;
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  const auto waiting = [](const Batch& batch) { return batch.status.load() == Status::pending; };
  bool shape = current == this && recorded_ == batches_->size();
  while (shape && std::ranges::any_of(*batches_, waiting) && std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(2ms);
  std::size_t frames = 0, callbacks = 0, uncaptured = 0, jobs = 0, failed = 0, pending = 0;
  for (std::size_t i = 0; i < batches_->size(); ++i) {
    const auto& batch = (*batches_)[i];
    // First device: 2 captured + 12 uncaptured + 2 captured, all four jobs.
    // Second device: 1 captured + 1 uncaptured, both one job. No clear-only frames.
    if (batch.callbacks != (i < 16 ? 4u : 1u) ||
        batch.captured != (i < 2 || (i >= 14 && i < 17))) shape = false;
    const auto status = batch.status.load();
    if (status == Status::pending) { ++pending; continue; }
    if (status == Status::failed) { ++failed; continue; }
    ++frames;
    callbacks += batch.callbacks;
    if (!batch.captured) { ++uncaptured; jobs += batch.callbacks; }
  }
  const bool ok = shape && frames == 18 && callbacks == 66 && uncaptured == 13 && jobs == 49 && !failed && !pending;
  std::cout << "native.completion frames=" << frames << " callbacks=" << callbacks
            << " uncaptured_frames=" << uncaptured << " uncaptured_callbacks=" << jobs
            << " failed=" << failed << " pending=" << pending << " ok=" << ok << '\n';
  return ok;
}

} // namespace lab::native

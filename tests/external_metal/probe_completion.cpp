#include "probe_completion.hpp"

#include <algorithm>
#include <iostream>
#include <span>
#include <thread>

namespace lab::external::metal {

CompletionAudit::CompletionAudit(bool queue) : queue_(queue) {
  if (!current) current = this;
}

CompletionAudit::~CompletionAudit() {
  if (current == this) current = nullptr;
}

CompletionAudit::Report CompletionAudit::record(std::size_t images, bool captured) {
  const auto index = recorded_++;
  if (index >= batches_->size()) return [](bool) noexcept {}; // recorded_ will fail the audit.
  auto& batch = (*batches_)[index];
  batch.images = images;
  batch.captured = captured;
  // A late completion must not reference the observer or a retired lease.
  const std::shared_ptr<std::atomic<Status>> status{batches_, &batch.status};
  return [status](bool success) noexcept {
    auto expected = Status::pending;
    const auto result = success ? Status::succeeded : Status::failed;
    if (!status->compare_exchange_strong(expected, result)) status->store(Status::failed);
  };
}

bool CompletionAudit::completed(std::chrono::milliseconds timeout) const {
  using namespace std::chrono_literals;
  const auto batches = std::span{*batches_}.first(queue_ ? 2 : 20);
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  const auto waiting = [](const Batch& batch) { return batch.status.load() == Status::pending; };
  bool shape = current == this && recorded_ == batches.size();
  while (shape && std::ranges::any_of(batches, waiting) && std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(2ms);
  std::size_t frames = 0, images = 0, uncaptured = 0, unobserved = 0, failed = 0, pending = 0;
  for (std::size_t i = 0; i < batches.size(); ++i) {
    const auto& batch = batches[i];
    // Only sampled images: 37 (3x), 58, 66, burst, 90, exit, tail; or 173 (2x).
    const bool captured = queue_ ? i == 0 : (i < 5 || i == 17);
    if (batch.images != 1 || batch.captured != captured) shape = false;
    const auto status = batch.status.load();
    if (status == Status::pending) { ++pending; continue; }
    if (status == Status::failed) { ++failed; continue; }
    ++frames;
    images += batch.images;
    if (!batch.captured) { ++uncaptured; unobserved += batch.images; }
  }
  const bool ok = shape && !pending && !failed && frames == batches.size() && images == frames &&
                  uncaptured == (queue_ ? 1u : 14u) && unobserved == uncaptured;
  std::cout << "external.completion frames=" << frames << " images=" << images
            << " uncaptured_frames=" << uncaptured << " uncaptured_images=" << unobserved
            << " failed=" << failed << " pending=" << pending << " ok=" << ok << '\n';
  return ok;
}

} // namespace lab::external::metal

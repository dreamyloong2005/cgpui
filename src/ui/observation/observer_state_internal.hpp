#pragma once

#include "attempt_history_internal.hpp"
#include "capture_internal.hpp"
#include "collector_internal.hpp"

#include <unordered_map>
#include <unordered_set>

namespace cgpui {

class FrameObserver::State final : public detail::FrameSink {
  struct WindowSample {
    detail::CaptureSlot capture;
    std::uint64_t generation = 0;
    std::uint64_t attempt = 0;
    std::uint64_t sequence = 0;
    ObservationStatus status = ObservationStatus::unavailable;
    std::shared_ptr<const FrameSample> latest;
    detail::FrameTags tags;
    std::size_t tag_bytes = 0;
    bool collecting_tags = false;
    bool overflow = false;
  };

 public:
  explicit State(ObservationLimits limits);
  std::uint64_t resource_revision = 0;
  detail::DispatchConfig dispatch;
  detail::AttemptHistory attempts;
  detail::AsyncHistory requests;
  std::uint64_t order = 0, invocation = 0;
  bool timing_enabled = false;
  std::uint64_t timing_epoch = 0;

  detail::AsyncStamp async_stamp() noexcept override;
  void invalidate(std::uint64_t epoch, AsyncInvalidation record) noexcept override;

  detail::DispatchConfig dispatch_config(WindowRuntimeId id) const override {
    if (!attached || !dispatch.limit || excluded_.contains(id.value)) return {};
    return dispatch;
  }

  std::unique_ptr<detail::FrameTransaction> begin(WindowRuntimeId id) override;
  std::shared_ptr<detail::CaptureRequest> enqueue(WindowRuntimeId id, Size size,
                                                  RendererBackendInfo device);
  void resize(WindowRuntimeId id) override {
    if (auto* slot = find(id)) {
      slot->capture.resize();
      slot->latest.reset();
      slot->status = ObservationStatus::unavailable;
    }
  }
  void tag(WindowRuntimeId window, ElementId element, std::string_view key) override;
  void close(WindowRuntimeId id) override { windows_.erase(id.value); }
  void reset() override { windows_.clear(); }
  void exclude(WindowRuntimeId id) {
    excluded_.insert(id.value);
    close(id);
  }

  WindowSample* find(WindowRuntimeId id) {
    auto it = windows_.find(id.value);
    return it == windows_.end() ? nullptr : &it->second;
  }

 private:
  class Transaction;
  const ObservationLimits limits_;
  const std::uint64_t session_;
  std::uint64_t next_generation_ = 0;
  std::uint64_t next_capture_ = 0;
  std::unordered_map<std::uint64_t, WindowSample> windows_;
  std::unordered_set<std::uint64_t> excluded_;
};

} // namespace cgpui

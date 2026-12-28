#pragma once

#include "live_progress.hpp"
#include "preview_ready.hpp"
#include "preview_handoff.hpp"
#include "cgpui/devtools/preview_protocol.hpp"

#include <chrono>
#include <memory>

namespace inspector {

struct Reply {
  std::string header;
  std::vector<std::uint8_t> pixels;
};

// Only the explicitly launched lab_preview creates a host. No file watcher,
// inspector panel or automatic capture shares this observation session.
class PreviewHost {
 public:
  using Clock = std::chrono::steady_clock;
  PreviewHost(cgpui::WindowRuntime& runtime, cgpui::WindowRuntimeId a,
              cgpui::WindowRuntimeId b, bool capture, bool rebuild = false);
  bool busy() const;
  void start(std::string_view line);
  std::optional<Reply> poll();
  void expect_first(PreviewSeed seed);
  void observe_first(cgpui::WindowRuntimeId id);
  bool restored() const;

 private:
  cgpui::WindowRuntime& runtime_;
  cgpui::WindowRuntimeId a_, b_;
  cgpui::FrameObserver observer_;
  LiveProgress live_;
  bool allow_capture_;
  cgpui::devtools::PreviewProtocol protocol_;
  PreviewReady startup_;
  std::optional<PreviewSeed> expected_seed_;
  PreviewHandoff transfer_;
  std::optional<bool> first_a_, first_b_;
  cgpui::devtools::PreviewRequest request_;
  Clock::time_point deadline_;
  bool busy_ = false;
  bool started_ = false;
  bool requested_a_ = false, requested_b_ = false;
  cgpui::CaptureTicket ticket_;
  std::uint64_t before_ = 0;
  int expected_ = 0;
  int dispatch_ = 0;

  Reply finish(std::string_view status, std::string fields = {});
  std::shared_ptr<const cgpui::FrameSample> sample(cgpui::WindowRuntimeId window);
  std::optional<Reply> windows();
  Reply handoff();
  std::optional<Reply> act(const cgpui::FrameSample& frame, int percent);
  std::optional<Reply> reload(const cgpui::FrameSample& frame);
  std::optional<Reply> capture();
};

// Only the registered Progress scene has an export schema.
std::optional<int> progress_percent(const cgpui::FrameSample& frame);
std::string progress_fields(const cgpui::FrameSample& frame, int percent);

} // namespace inspector

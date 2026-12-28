#pragma once

#include "../../examples/dock/workspace.hpp"
#include "../support/native_probe_frames.hpp"
#include "placement_sequence.hpp"
#include "cgpui/ui/observation/observer.hpp"

namespace dock_test {

class PlacementProbe {
 public:
  explicit PlacementProbe(cgpui::PlatformWindowDisplayState target);
  lab::dock::Workspace workspace;
  std::unique_ptr<cgpui::FrameObserver> observer;
  std::string_view system, backend;
  native_probe::Result tick(const cgpui::ViewContext& cx);
  void diagnose() const;

 private:
  using Clock = PlacementSequence::Clock;
  using Result = native_probe::Result;
  using State = cgpui::PlatformWindowDisplayState;
  State target_;
  PlacementSequence steps_;
  Clock::time_point deadline_ = Clock::now() + std::chrono::seconds(25);
  cgpui::RendererBackendInfo device_;
  cgpui::WindowRuntimeId child_;
  std::uintptr_t native_id_ = 0;
  cgpui::FrameKey before_;
  cgpui::DockLayout saved_;
  cgpui::Rect expected_;
  std::uint64_t revision_ = 0;
  std::string original_;
  PlacementSample last_;
  Result begin(const cgpui::WindowRuntimeRecord& child);
  Result advance(const cgpui::WindowRuntimeRecord& child);
};
} // namespace dock_test

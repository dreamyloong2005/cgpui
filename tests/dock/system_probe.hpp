#pragma once

#include "restore_probe.hpp"
#include "system_input.hpp"
#include "../support/native_probe_frames.hpp"

#include <chrono>

namespace dock_test {

class Probe {
 public:
  lab::dock::Workspace workspace;
  std::unique_ptr<lab::dock::Scene> root = lab::dock::make_workspace(workspace);
  std::unique_ptr<cgpui::FrameObserver> observer;
  cgpui::RendererBackend backend{};
  std::string_view system;
  bool close_case = false;

  native_probe::Result tick(const cgpui::ViewContext& cx);
  void diagnose() const;

 private:
  using Result = native_probe::Result;
  using Clock = std::chrono::steady_clock;
  enum class Action { cancel_detach, detach, cancel_return, redock };
  enum class Phase { start, focus, grab, preview, rollback, commit, floating, restore, closing, done };
  Action action_ = Action::cancel_detach;
  Phase phase_ = Phase::start;
  Clock::time_point deadline_ = Clock::now() + std::chrono::seconds(20);
  int ticks_ = 0;
  cgpui::RuntimeDiagnosticsSnapshot baseline_;
  cgpui::RendererBackendInfo device_;
  cgpui::WindowRuntimeId child_;
  std::uintptr_t handle_ = 0;
  lab::dock::RestoreProbe restore_;
  cgpui::Point end_{};
  cgpui::DockNodeId target_ = 0;
  std::uint64_t revision_ = 0;
  std::string saved_, original_, before_restore_;

  const Record* lookup(cgpui::DockWindowId id) const;
  bool ready(const Record& window, int tabs) const;
  Result begin(Action action);
  Result drag();
  Result roundtrip(const cgpui::ViewContext& cx);
  Result finish();
  bool returning() const;
  bool destination(const Record& source);
  bool unchanged() const;
};

} // namespace dock_test

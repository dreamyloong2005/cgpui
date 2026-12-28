#pragma once

#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/observation/observer.hpp"

namespace lab::dock {

struct RestoreProbe {
  enum class Result { waiting, passed, failed };
  Result step(Workspace& workspace, const cgpui::ViewContext& cx,
              const cgpui::FrameObserver& observer, cgpui::RendererBackend backend);

 private:
  enum class Stage { startup, moved, restored };
  Stage stage_ = Stage::startup;
  cgpui::WindowRuntimeId child_;
  cgpui::DockLayout original_;
  cgpui::Rect expected_;
};

} // namespace lab::dock

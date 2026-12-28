#include "workspace.hpp"

#include <utility>

namespace lab::dock {
using namespace cgpui;

void Workspace::start(const ViewContext& cx) {
  // setup_context runs before there is a native parent. Stage floating
  // windows only from the first render with a live root record.
  if (started_) return;
  const auto* main = record(dock_main);
  if (!main) return;
  started_ = true;
  system = desktop_.system(*main);
  if (native_drop_available()) {
    sample_displays();
    // PlatformWindow currently has no portable display-change event.
    // Use a window-owned timer, not an animation or per-frame enumeration.
    (void)cx.schedule_repeating_timer(750, [this](const ViewContext&) { refresh_displays(); });
  }
  if (auto saved = std::exchange(startup_, {})) {
    if (!restore(std::move(*saved))) status = "Cannot restore layout";
  }
}

bool Workspace::refresh_displays() {
  const auto sample = sample_displays();
  if (sample == DisplaySample::changed) {
    recover(false);
    return true;
  }
  // A temporarily empty enumeration does not authorize using the old list.
  if (sample == DisplaySample::unchanged && !placements_.empty() && place_windows(true)) redraw();
  return false;
}

bool Workspace::replace_panels(DockLayout layout) {
  if (updating_ || !session.restore(std::move(layout))) return false;
  ++generation; // Do not let an old captured splitter resize the new model.
  // Ctrl+0 and Studio group switches replace the model, not window geometry.
  // A pending safety fit still matters, but the old profile no longer does.
  for (auto& [id, placement] : placements_) placement.target = PlacementTarget::fit;
  return true;
}

bool Workspace::restore(DockLayout layout) {
  if (updating_ || !accepts(layout)) return false;
  // A reload can precede the next topology tick. Even newly staged windows
  // must use the current outputs, not the ones from the previous poll.
  const auto sample = sample_displays();
  if (!session.restore(std::move(layout))) {
    if (sample == DisplaySample::changed) recover(false);
    return false;
  }
  status = system == System::wayland ? "Tabs restored; compositor controls placement"
                                    : "Layout restored";
  recover(true);
  return true;
}

void Workspace::recover(bool restoring) {
  ++generation;
  preview.reset();
  if (native_drop_available()) {
    // Repeated restores can replace all floating IDs even while the
    // desktop is unavailable. Keep at most one request per live window.
    std::erase_if(placements_, [this](const auto& item) {
      const auto found = windows.find(item.first);
      return found == windows.end() || found->second != item.second.runtime;
    });
    for (const auto& [id, runtime_id] : windows) {
      const auto target = restoring ? PlacementTarget::restore :
          pending_placement(id, runtime_id).value_or(PlacementTarget::fit);
      placements_.insert_or_assign(id, Placement{runtime_id, target});
    }
    if (outputs_current_) place_windows(false);
  }
  redraw();
}

} // namespace lab::dock

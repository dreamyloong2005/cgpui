#include "workspace.hpp"

#include <cmath>

namespace lab::dock {
using namespace cgpui;
namespace {
bool close_enough(Rect a, Rect b) {
  return std::abs(a.origin.x - b.origin.x) < 0.5F && std::abs(a.origin.y - b.origin.y) < 0.5F &&
         std::abs(a.size.width - b.size.width) < 0.5F && std::abs(a.size.height - b.size.height) < 0.5F;
}
} // namespace

std::optional<PlacementTarget> Workspace::pending_placement(
    DockWindowId id, WindowRuntimeId runtime_id) const {
  const auto it = placements_.find(id);
  if (it == placements_.end() || it->second.runtime != runtime_id) return {};
  return it->second.target;
}

bool Workspace::place_windows(bool deferred) {
  // A later drag can start after recovery invalidated the old one. Don't
  // move its source or drop target while processing an unchanged topology.
  if (deferred) {
    if (preview) return false;
    for (const auto& [id, runtime_id] : windows) {
      const auto* live = record(id);
      if (live && (live->input.pointer_captured || live->input.dragging)) return false;
    }
  }

  struct Update {
    bool& active;
    ~Update() { active = false; }
  } update{updating_};
  updating_ = true;
  bool changed = false;
  for (auto it = placements_.begin(); it != placements_.end();) {
    const auto [id, request] = *it;
    const auto* live = record(id);
    if (!live || live->runtime_id != request.runtime || !session.layout().windows.contains(id)) {
      it = placements_.erase(it);
      continue;
    }
    if (desktop_.display_state(*live) != PlatformWindowDisplayState::normal) {
      ++it;
      continue;
    }
    // Consume before any synchronous move/resize callback. A refusal is
    // terminal, not permission to try positioning the user every 750 ms.
    it = placements_.erase(it);
    const auto frame = desktop_.frame(*live);
    if (frame) {
      const auto wanted = request.target == PlacementTarget::restore
          ? session.layout().windows.at(id).bounds : frame->bounds;
      const auto next = constrain_dock_frame(wanted, frame->decoration, displays_);
      if (close_enough(frame->bounds, next)) continue;
      changed = true;
      if (desktop_.apply(*live, next)) continue;
    }
    changed = true;
    status = "Placement unavailable; Ctrl+Shift+Home returns all panels";
  }
  return changed;
}

} // namespace lab::dock

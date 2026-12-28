#include "system_probe.hpp"

#include "cgpui/dock/persistence.hpp"

#include <iostream>

namespace dock_test {
using namespace cgpui;
using namespace lab::dock;
namespace {

Point center(Rect rect) {
  return {rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2};
}

} // namespace

bool Probe::returning() const {
  return action_ == Action::cancel_return || action_ == Action::redock;
}

bool Probe::destination(const Record& source) {
  if (!returning()) {
    // X11 can place the main window at the top left of the private screen.
    end_ = {source.viewport_size.width + 32, 80};
    target_ = 0;
    return true;
  }
  const auto main = native_desktop().frame(*lookup(dock_main));
  const auto child = native_desktop().frame(source);
  if (!main || !child || child->id != handle_ || source.runtime_id != child_) {
    std::cerr << "Frame unavailable or replaced after restore\n";
    return false;
  }
  if (close_case) {
    // Separate, explicitly requested activation and close case. Its drag
    // never leaves the floating window, so it cannot prove a cross-window hit.
    target_ = workspace.session.layout().group_of(3);
    end_ = {source.viewport_size.width / 2, source.viewport_size.height / 2};
    return true;
  }
  for (const auto& pane : root->host.panes()) {
    const auto point = main->client.to_desktop(center(pane.content));
    const auto hit = native_desktop().hit(source, point);
    if (hit != main->id) {
      std::cerr << "group=" << pane.group << " hit="
                << (!hit ? "none" : hit == child->id ? "floating" : "occluded") << '\n';
      continue;
    }
    end_ = child->client.from_desktop(point);
    target_ = pane.group;
    return true;
  }
  std::cerr << "No exposed main pane for native drop\n";
  return false;
}

bool Probe::unchanged() const {
  return revision_ == workspace.session.revision() &&
         encode_dock_layout(workspace.session.layout()) == saved_;
}

Probe::Result Probe::begin(Action action) {
  action_ = action;
  phase_ = Phase::focus;
  saved_ = encode_dock_layout(workspace.session.layout());
  revision_ = workspace.session.revision();
  const auto* source = lookup(returning() ? 2 : dock_main);
  return source && send(*source, Input::activate) ? Result::pending : Result::failed;
}

Probe::Result Probe::drag() {
  const auto& layout = workspace.session.layout();
  if (phase_ == Phase::commit) {
    if (workspace.session.revision() == revision_) return Result::pending;
    const auto group = layout.group_of(3);
    if (workspace.session.revision() != revision_ + 1 || workspace.preview ||
        layout.window_of(group) != (returning() ? dock_main : 2) ||
        (returning() && group != target_)) return Result::failed;
    phase_ = returning() ? Phase::closing : Phase::floating;
    return Result::pending;
  }

  const auto* source = lookup(returning() ? 2 : dock_main);
  if (!source || !unchanged()) {
    std::cerr << "Source or layout changed before commit\n";
    return Result::failed;
  }
  if (phase_ == Phase::focus) {
    if (!active(*source) || !source->input.focused) return Result::pending;
    const auto* scene = static_cast<const Scene*>(workspace.runtime->find_view(source->root_view_id));
    if (!scene || captured(*source) || source->input.pointer_captured || workspace.preview) {
      std::cerr << "Missing scene or stale capture/preview\n";
      return Result::failed;
    }
    if (close_case && action_ == Action::redock) {
      target_ = layout.windows.at(dock_main).focus;
      if (source->runtime_id != child_ || !send(*source, Input::close)) return Result::failed;
      phase_ = Phase::commit;
      return Result::pending;
    }
    const auto tab = scene->host.tab_rect(3);
    if (!tab || !destination(*source) || !send(*source, Input::down, center(*tab))) {
      std::cerr << "Drag start failed tab=" << bool(tab) << '\n';
      return Result::failed;
    }
    phase_ = Phase::grab;
    return Result::pending;
  }
  const bool grab = captured(*source);
  if (phase_ == Phase::rollback) {
    if (grab || source->input.pointer_captured || workspace.preview) return Result::pending;
    const auto* main = lookup(dock_main);
    if (!active(*main) || !main->input.focused || (returning() && source->input.focused))
      return Result::pending;
    // Release the button only AFTER cancellation, so a late button-up cannot
    // be mistaken for the event which cleared the preview or the capture.
    if (!send(*source, Input::up, end_)) return Result::failed;
    return begin(returning() ? Action::redock : Action::detach);
  }
  if (phase_ == Phase::grab) {
    if (!grab || !source->input.pointer_captured) return Result::pending;
    if (!send(*source, Input::move, end_)) return Result::failed;
    phase_ = Phase::preview;
    return Result::pending;
  }
  if (!grab || !source->input.pointer_captured || !active(*source)) return Result::failed;
  const auto& preview = workspace.preview;
  if (!preview) return Result::pending;
  const DockWindowId destination_window = !returning() ? 0 : close_case ? 2 : dock_main;
  if (preview->window != destination_window ||
      (returning() && (preview->drop.group != target_ || preview->drop.edge != DockEdge::center)))
    return Result::failed;
  phase_ = Phase::rollback;
  if (action_ == Action::cancel_detach)
    return send(*source, Input::escape) ? Result::pending : Result::failed;
  if (action_ == Action::cancel_return)
    return send(*lookup(dock_main), Input::activate) ? Result::pending : Result::failed;
  phase_ = Phase::commit;
  return send(*source, Input::up, end_) ? Result::pending : Result::failed;
}

} // namespace dock_test

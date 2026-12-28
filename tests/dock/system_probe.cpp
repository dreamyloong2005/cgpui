#include "system_probe.hpp"

#include "../support/native_probe_surface.hpp"
#include "cgpui/dock/persistence.hpp"

#include <algorithm>
#include <iostream>

namespace dock_test {
using namespace cgpui;
using namespace lab::dock;

const Record* Probe::lookup(DockWindowId id) const {
  auto found = workspace.windows.find(id);
  if (found == workspace.windows.end()) return nullptr;
  const auto* r = workspace.runtime->window_runtime_record(found->second);
  return r && r->active && r->window ? r : nullptr;
}

bool Probe::ready(const Record& window, int tabs) const {
  const auto sample = observer->latest(window.runtime_id);
  return sample && sample->key.window == window.runtime_id &&
         native_probe::same_device(device_, sample->backend) &&
         std::ranges::count(sample->nodes, AccessibilityRole::tab, &NodeSample::role) == tabs;
}

Probe::Result Probe::tick(const ViewContext& cx) {
  if (++ticks_ > 1500 || Clock::now() > deadline_) {
    for (const auto& [id, runtime_id] : workspace.windows) {
      const auto* live = lookup(id);
      if (!live) continue;
      const auto state = live->window->lifecycle_state();
      std::cerr << "timeout window=" << id << " active=" << active(*live)
                << " platform_focus=" << state.focused << " runtime_focus=" << live->input.focused
                << " capture=" << captured(*live) << "/" << live->input.pointer_captured
                << " pointer=" << live->input.pointer_position.x << ',' << live->input.pointer_position.y
                << " source_target=" << end_.x << ',' << end_.y << '\n';
    }
    return Result::failed;
  }
  const auto& layout = workspace.session.layout();
  if (!layout.valid() || workspace.windows.size() != layout.windows.size()) return Result::failed;
  // valid() enforces unique ownership. Also require all six original panels.
  for (PanelId panel = 1; panel <= 6; ++panel)
    if (!layout.group_of(panel)) return Result::failed;
  auto& doc = workspace.documents.at(3);
  if (phase_ != Phase::start && (!doc.can_undo() || doc.text() != original_ + "!"))
    return Result::failed;
  const auto* main = lookup(dock_main);
  if (!main) return Result::failed;
  if (phase_ == Phase::start) {
    const auto frame = observer->latest(main->runtime_id);
    if (!frame || frame->nodes.empty()) return Result::pending;
    device_ = frame->backend;
    if (backend != device_.backend || system != system_name(workspace.system) ||
        !workspace.native_drop_available() || !ready(*main, 6)) return Result::failed;
    std::cout << "device=" << device_.adapter_name << " software=" << device_.software_adapter
              << " scale=" << frame->scale.value << " system=" << system << std::endl;
    baseline_ = cx.runtime.diagnostics_snapshot();
    original_ = doc.text();
    doc.insert_text("!");
    return begin(Action::cancel_detach);
  }
  if (phase_ == Phase::floating || phase_ == Phase::restore) return roundtrip(cx);
  if (phase_ == Phase::closing || phase_ == Phase::done) return finish();
  return drag();
}

Probe::Result Probe::roundtrip(const ViewContext& cx) {
  const auto* child = lookup(2);
  const auto* main = lookup(dock_main);
  if (!child || !main || !ready(*main, 5) || !ready(*child, 1)) return Result::pending;
  const auto frame = native_desktop().frame(*child);
  if (!frame) return Result::failed;
  if (phase_ == Phase::floating) {
    child_ = child->runtime_id;
    handle_ = frame->id;
    if (!send(*child, Input::activate)) return Result::failed;
    phase_ = Phase::restore;
    return Result::pending;
  }
  if (child->runtime_id != child_ || frame->id != handle_) return Result::failed;
  if (!active(*child) || !child->input.focused) return Result::pending;
  if (before_restore_.empty()) before_restore_ = encode_dock_layout(workspace.snapshot());
  const auto result = restore_.step(workspace, cx, *observer, backend);
  if (result == RestoreProbe::Result::failed) return Result::failed;
  if (result == RestoreProbe::Result::waiting) return Result::pending;
  auto saved = decode_dock_layout(before_restore_);
  if (!saved || saved->windows.at(2).focus != workspace.session.layout().windows.at(2).focus ||
      !active(*child) || !child->input.focused) return Result::failed;
  return begin(Action::cancel_return);
}

Probe::Result Probe::finish() {
  const auto* main = lookup(dock_main);
  const auto now = workspace.runtime->diagnostics_snapshot();
  if (!main || !ready(*main, 6) || now.active_runtime_window_count != baseline_.active_runtime_window_count ||
      now.runtime_window_record_count != baseline_.runtime_window_record_count ||
      now.retired_native_child_window_count != baseline_.retired_native_child_window_count)
    return Result::pending;
  if (phase_ == Phase::closing) {
    if (!send(*main, Input::activate)) return Result::failed;
    phase_ = Phase::done;
    return Result::pending;
  }
  if (!active(*main) || !main->input.focused) return Result::pending;
  auto& doc = workspace.documents.at(3);
  const auto& layout = workspace.session.layout();
  const auto group = layout.group_of(3);
  if (workspace.windows.size() != 1 || layout.window_of(group) != dock_main ||
      layout.windows.at(dock_main).focus != group || layout.tabs(group)->active != 3 ||
      workspace.preview || captured(*main) || main->input.pointer_captured ||
      now.connected_subscription_count != baseline_.connected_subscription_count ||
      now.window_observer_count != baseline_.window_observer_count ||
      !doc.undo() || doc.text() != original_) return Result::failed;
  std::cout << "records=" << now.runtime_window_record_count
            << " subscriptions=" << now.connected_subscription_count << " tabs=6 focus=ok\n";
  return Result::passed;
}

void Probe::diagnose() const {
  std::cerr << "dock.system failed action=" << int(action_) << " phase=" << int(phase_)
            << " ticks=" << ticks_ << " windows=" << workspace.windows.size()
            << " preview=" << bool(workspace.preview) << '\n';
}

} // namespace dock_test

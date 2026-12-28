#include "placement_probe.hpp"
#include "placement_request.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/dock/persistence.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace dock_test {
using namespace cgpui;
using namespace lab::dock;
namespace {

bool matches(Size a, Size b) {
  return std::abs(a.width - b.width) <= 1 && std::abs(a.height - b.height) <= 1;
}

bool matches(Rect a, Rect b) {
  return matches(a.size, b.size) && std::abs(a.origin.x - b.origin.x) <= 1 &&
         std::abs(a.origin.y - b.origin.y) <= 1;
}

bool ready(const std::shared_ptr<const FrameSample>& frame, WindowRuntimeId id,
           const RendererBackendInfo& device, int tabs) {
  return frame && frame->key.window == id && native_probe::same_device(device, frame->backend) &&
         std::ranges::count(frame->nodes, AccessibilityRole::tab, &NodeSample::role) == tabs;
}
} // namespace

PlacementProbe::PlacementProbe(State target) : target_(target), steps_(target, supports_normal_position) {}

PlacementProbe::Result PlacementProbe::tick(const ViewContext& cx) {
  const auto root = cx.runtime.root_window_runtime_id();
  const auto& layout = workspace.session.layout();
  if (Clock::now() >= deadline_ || !layout.valid() || !workspace.windows.contains(dock_main) ||
      workspace.windows.at(dock_main) != root) return Result::failed;
  if (!child_.value) {
    const auto frame = observer->latest(root);
    if (!frame) return Result::pending;
    device_ = frame->backend;
    if (native_probe::backend_name(device_.backend) != backend || !ready(frame, root, device_, 6) ||
        native_probe::system_of(cx, root) != system || system_name(workspace.system) != system ||
        !workspace.native_drop_available()) return Result::failed;
    std::cout << "dock.placement adapter=" << device_.adapter_name
              << " software=" << device_.software_adapter << std::endl;
    auto& document = workspace.documents.at(3);
    original_ = document.text();
    document.insert_text("!");
    if (!workspace.session.detach(3, {{120, 140}, {560, 360}}) || !workspace.windows.contains(2))
      return Result::failed;
    child_ = workspace.windows.at(2);
    revision_ = workspace.session.revision();
    return Result::pending;
  }

  const auto* child = cx.runtime.window_runtime_record(child_);
  const auto& doc = workspace.documents.at(3);
  if (!child || !child->active || !child->window || child->parent_runtime_id != root ||
      workspace.windows.size() != 2 || !workspace.windows.contains(2) || workspace.windows.at(2) != child_ ||
      layout.windows.size() != 2 || layout.window_of(layout.group_of(3)) != 2 ||
      workspace.session.revision() != revision_ || workspace.preview || child->input.pointer_captured ||
      !doc.can_undo() || doc.text() != original_ + "!" || native_probe::system_of(cx, child_) != system ||
      cx.runtime.diagnostics_snapshot().active_runtime_window_count != 2) return Result::failed;
  return native_id_ ? advance(*child) : begin(*child);
}

PlacementProbe::Result PlacementProbe::begin(const WindowRuntimeRecord& child) {
  const auto first = observer->latest(child_);
  const auto frame = workspace.desktop().frame(child);
  if (!ready(first, child_, device_, 1) || !frame || !frame->id ||
      !matches(first->viewport, frame->bounds.size)) return Result::pending;
  if (!placement_supported(child)) {
    std::cerr << "dock.placement unsupported native window or window manager\n";
    return Result::failed;
  }
  if (observed_placement_state(child) != State::normal ||
      workspace.desktop().display_state(child) != State::normal) return Result::pending;
  native_id_ = frame->id;
  before_ = first->key;
  saved_ = workspace.snapshot();
  if (!matches(saved_.windows.at(2).bounds, frame->bounds)) return Result::failed;
  auto& next = saved_.windows.at(2).bounds;
  next.origin.x += 24;
  next.origin.y += 24;
  next.size.width -= 64;
  next.size.height -= 64;
  const auto outputs = workspace.desktop().ordered_displays(child);
  if (outputs.empty() || next.size.width < 200 || next.size.height < 160) return Result::failed;
  expected_ = next = constrain_dock_frame(next, frame->decoration, outputs);
  if (matches(expected_.size, first->viewport)) return Result::failed;
  if (target_ != State::normal && !request_placement_state(child, target_)) return Result::failed;
  return Result::pending;
}

PlacementProbe::Result PlacementProbe::advance(const WindowRuntimeRecord& child) {
  const auto pending = workspace.pending_placement(2, child_);
  const auto frame = workspace.desktop().frame(child);
  const auto latest = observer->latest(child_);
  const auto root = child.parent_runtime_id;
  if (pending == PlacementTarget::fit || (frame && frame->id != native_id_)) return Result::failed;
  last_ = {observed_placement_state(child), workspace.desktop().display_state(child),
           pending == PlacementTarget::restore, frame && matches(frame->bounds, expected_),
           ready(latest, child_, device_, 1) && latest->key != before_ &&
               matches(latest->viewport, expected_.size) && ready(observer->latest(root), root, device_, 5)};
  if (steps_.checks_position() && last_.native == target_)
    last_.normal_position = observed_normal_position(child, native_id_, target_);
  using Action = PlacementSequence::Action;
  switch (steps_.observe(Clock::now(), last_)) {
    case Action::wait: return Result::pending;
    case Action::failed: return Result::failed;
    case Action::reload: {
      if (latest) before_ = latest->key;
      auto layout = decode_dock_layout(encode_dock_layout(saved_));
      if (!layout || !workspace.restore(std::move(*layout))) return Result::failed;
      ++revision_;
      const auto request = workspace.pending_placement(2, child_);
      if (target_ == State::normal ? request.has_value() : request != PlacementTarget::restore)
        return Result::failed;
      // A synchronous reload must not edit the WM's restore rectangle, even
      // when an iconic window has no readable desktop frame.
      if (steps_.checks_position()) {
        const auto* live = workspace.runtime->window_runtime_record(child_);
        if (!live || !steps_.position_unchanged(observed_normal_position(*live, native_id_, target_))) {
          std::cerr << "dock.placement normal_position missing or changed during reload\n";
          return Result::failed;
        }
      }
      std::cout << "dock.placement observed=target reload=" << (request ? "deferred" : "immediate")
                << std::endl;
      return Result::pending;
    }
    case Action::normalize:
      if (latest) before_ = latest->key;
      if (steps_.checks_position()) std::cout << "dock.placement normal_position=unchanged" << std::endl;
      std::cout << "dock.placement held=restore requesting=normal" << std::endl;
      return request_placement_state(child, State::normal) ? Result::pending : Result::failed;
    case Action::passed:
      auto& doc = workspace.documents.at(3);
      return matches(workspace.snapshot().windows.at(2).bounds, expected_) &&
             doc.undo() && doc.text() == original_ ? Result::passed : Result::failed;
  }
  return Result::failed;
}

void PlacementProbe::diagnose() const {
  const auto code = [](auto state) { return state ? static_cast<int>(*state) : -1; };
  std::cerr << "dock.placement failed native=" << code(last_.native) << " desktop=" << code(last_.desktop)
            << " pending=" << last_.restore_pending << " bounds=" << last_.target_bounds
            << " viewport=" << last_.fresh_viewport << '\n';
}

} // namespace dock_test

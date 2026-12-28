#include "restore_probe.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace lab::dock {
using namespace cgpui;
namespace {

bool matches(Size a, Size b) {
  return std::abs(a.width - b.width) <= 1 && std::abs(a.height - b.height) <= 1;
}

bool matches(Rect a, Rect b) {
  return matches(a.size, b.size) && std::abs(a.origin.x - b.origin.x) <= 1 &&
         std::abs(a.origin.y - b.origin.y) <= 1;
}

} // namespace

RestoreProbe::Result RestoreProbe::step(Workspace& workspace, const ViewContext& cx,
                                       const FrameObserver& observer, RendererBackend backend) {
  const auto wait = [&] {
    (void)cx.schedule_timer(10, [](const ViewContext& root) { root.request_render(); });
    return Result::waiting;
  };
  const auto& layout = workspace.session.layout();
  if (workspace.windows.size() != 2 || !workspace.windows.contains(2) ||
      layout.windows.size() != 2 || layout.window_of(layout.group_of(3)) != 2 ||
      cx.runtime.diagnostics_snapshot().active_runtime_window_count != 2) return Result::failed;
  const auto id = workspace.windows.at(2);
  if (stage_ != Stage::startup && id != child_) return Result::failed;
  const auto* child = cx.runtime.window_runtime_record(id);
  if (!child || !child->active || !child->window) return Result::failed;
  const auto root = observer.latest(cx.window_runtime_id);
  const auto floating = observer.latest(id);
  if (!root || !floating || floating->nodes.empty()) return wait();
  if (root->backend.backend != backend || floating->backend.backend != backend ||
      std::ranges::count(root->nodes, AccessibilityRole::tab, &NodeSample::role) != 5 ||
      std::ranges::count(floating->nodes, AccessibilityRole::tab, &NodeSample::role) != 1)
    return Result::failed;

  if (workspace.native_drop_available()) {
    const auto frame = native_desktop().frame(*child);
    if (!frame || !std::ranges::any_of(native_desktop().displays(*child),
        [&](const DockDisplay& d) { return contains(d.work, frame->client.origin); }))
      return Result::failed;
    if (stage_ == Stage::startup) {
      // Make a smaller frame entirely inside the original, then round-trip
      // the saved position and size without replacing the native window.
      child_ = id;
      original_ = workspace.snapshot();
      auto next = original_;
      auto& b = next.windows.at(2).bounds;
      b.origin.x += 24;
      b.origin.y += 24;
      b.size.width -= 64;
      b.size.height -= 64;
      expected_ = b;
      stage_ = Stage::moved;
      return workspace.restore(std::move(next)) ? wait() : Result::failed;
    }
    // X11 ConfigureNotify and the next rendered viewport may arrive later.
    if (!matches(frame->bounds, expected_) || !matches(floating->viewport, expected_.size))
      return wait();
    if (stage_ == Stage::moved) {
      expected_ = original_.windows.at(2).bounds;
      stage_ = Stage::restored;
      return workspace.restore(std::move(original_)) ? wait() : Result::failed;
    }
  } else {
    if (workspace.system != System::wayland || child->descriptor.position) return Result::failed;
    if (stage_ == Stage::startup) {
      child_ = id;
      stage_ = Stage::restored;
      return workspace.load() ? wait() : Result::failed;
    }
  }
  std::cout << "dock.startup system=" << system_name(workspace.system)
            << " windows=2 tabs=5+1 reuse=ok placement="
            << (workspace.native_drop_available() ? "roundtrip" : "compositor") << std::endl;
  return Result::passed;
}

} // namespace lab::dock

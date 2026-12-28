#include "native_progress.hpp"

#include "cgpui/ui/window_runtime.hpp"

#include <iostream>

namespace dock_test {
bool NativeProgress::check_close_on_root(cgpui::WindowRuntime& runtime) {
  // A synchronous root paint here would reenter the busy child callback
  // and never reach the close check. The child may be gone by the next
  // turn, so use a runtime timer, not a timer bound to the closing window.
  return runtime.schedule_timer(0, [this, before = primary_](const cgpui::ViewContext& root) {
    if (primary_ == before) root.request_render(); // an expose may have beaten us
  }).value != 0;
}

void NativeProgress::frame(bool nested, bool root) {
  if (nested) ++(root ? nested_root_ : nested_child_);
  else ++(root ? primary_ : child_);
}

void NativeProgress::advance(int phase, int cycles, Clock::time_point now) {
  if (phase == phase_ && cycles == cycles_) return;
  changed_ = now;
  phase_ = phase;
  cycles_ = cycles;
}

bool NativeProgress::stalled(Clock::time_point now) const {
  return now - changed_ >= std::chrono::seconds(10);
}

void NativeProgress::report(const cgpui::ViewContext& cx) const {
  std::cerr << "dock.workspace stalled phase=" << phase_ << " cycles=" << cycles_
            << " root=" << primary_ << " child=" << child_ << " nested-root=" << nested_root_
            << " nested-child=" << nested_child_ << '\n';
  for (const auto& record : cx.runtime.window_runtime_records()) {
    std::cerr << "  " << (record.runtime_id == cx.runtime.root_window_runtime_id() ? "root" : "child")
              << " active=" << record.active << " redraw=" << record.redraw_scheduled
              << " size=" << record.framebuffer_size.width << "x" << record.framebuffer_size.height << '\n';
  }
}
} // namespace dock_test

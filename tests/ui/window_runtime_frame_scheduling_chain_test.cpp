#include "window_runtime_test_support.hpp"
#include "cgpui/app/window.hpp"
#include "cgpui/ui/test_context.hpp"

#include <iostream>

namespace {
using namespace cgpui;
constexpr int limit = 4096;

struct Sequence {
  RuntimeFixture fixture;
  WindowRuntime runtime{fixture.app, fixture.view, [&](const RenderSurfaceDescriptor&) {
    return Result<Renderer*>{&fixture.renderer};
  }};
  bool valid = true;
  int frames = 0, wakes = 0, allowed = 2;
  enum class Mode { chain, cancel, external, close, park } mode = Mode::chain;

  void frame(const ViewContext& cx) {
    ++frames;
    // Fail before a regression can consume the test runner's entire stack.
    if (frames > allowed) { valid = false; return; }
    if (frames == limit || (mode == Mode::external && frames == 3) ||
        (mode == Mode::park && frames == 9)) return;
    cx.request_layout();
    cx.request_render();
    cx.request_paint();
  }

  void pump() {
    auto& app = fixture.app;
    if (frames != 2 || !app.wakeup_pending || !runtime.invalidation_state().render) {
      valid = false;
      return;
    }
    if (mode == Mode::cancel) runtime.clear_invalidation();
    if (mode == Mode::external) {
      allowed = 3;
      fixture.window.callback(WindowRedrawRequested{});
    }
    if (mode == Mode::close) fixture.window.callback(WindowCloseRequested{});
    if (mode == Mode::park) {
      allowed = 9;
      Window(runtime, runtime.root_window_runtime_id()).with_context(
          [](const auto& cx) { cx.test_context().run_until_parked(); });
      valid &= frames == 9 && app.request_wakeup_count == 4;
    }
    while (app.wakeup_pending && wakes < limit) {
      ++wakes;
      const auto before = frames;
      allowed = frames + 2;
      app.dispatch_wakeup();
      if (frames - before > 2) valid = false;
    }
    valid &= !app.wakeup_pending && (mode == Mode::park || app.request_wakeup_count == wakes);
  }

  bool test(Mode scenario) {
    mode = scenario;
    static Sequence* active;
    active = this;
    fixture.app.on_run = [] { active->pump(); };
    runtime.set_after_frame_callback([&](const ViewContext& cx) { frame(cx); });
    const int code = runtime.run(WindowDescriptor{});
    const int expected = mode == Mode::chain ? limit : mode == Mode::external ? 3 : mode == Mode::park ? 9 : 2;
    if (valid && !code && frames == expected && fixture.frame.present_count == expected &&
        fixture.window.request_redraw_count == expected - (mode == Mode::external) &&
        wakes == (mode == Mode::chain ? (limit - 2) / 2 : 1)) return true;
    std::cerr << "mode=" << int(mode) << " frames=" << frames << " wakes=" << wakes << '\n';
    return false;
  }
};
} // namespace

int main() {
  using Mode = Sequence::Mode;
  for (const auto mode : {Mode::chain, Mode::cancel, Mode::external, Mode::close, Mode::park}) {
    Sequence sequence;
    if (!sequence.test(mode)) return 1;
  }
}

#include "runtime_window_lifecycle_test_support.hpp"
#include "cgpui/ui/test_context.hpp"

#include <iostream>

namespace {
using namespace runtime_window_test;
enum class Mode { chain, close, external, park, mixed };

int check(Mode mode) {
  Application app;
  View root;
  std::vector<std::unique_ptr<Renderer>> renderers;
  cgpui::WindowRuntime runtime(app, root, [&](const auto&) -> cgpui::Result<cgpui::Renderer*> {
    renderers.push_back(std::make_unique<Renderer>(app.last_created));
    return renderers.back().get();
  });
  int failure = 0;
  const int limit = mode == Mode::chain ? 4096 : mode == Mode::external ? 2 : 8;
  int allowed = 1, inputs = 0, timers = 0, deferred = 0;
  app.on_run = [&] {
    auto view = std::make_unique<View>();
    view->on_event = [&](const auto&, const auto&) {
      ++inputs;
      return cgpui::EventResult::consumed_event();
    };
    const auto id = runtime.open_window(cgpui::WindowOptions{}, std::move(view)).runtime_id;
    const auto child = app.children.back();
    child->inline_redraw = true;
    const auto other = runtime.open_window(cgpui::WindowOptions{}, std::make_unique<View>()).runtime_id;
    const auto sibling = app.children.back();
    sibling->inline_redraw = true;
    runtime.set_after_frame_callback([&, child, sibling, id, other](const cgpui::ViewContext& cx) {
      const auto target = cx.window_runtime_id == id ? child : sibling;
      if ((cx.window_runtime_id != id && cx.window_runtime_id != other) ||
          target->presents > allowed || target->callback_depth > 1) {
        failure = 1; // Stop even if an unbounded drain regresses.
        return;
      }
      if (target->presents >= limit) return;
      cx.request_render();
      cx.request_layout();
      cx.request_paint();
    });
    child->emit(cgpui::WindowRedrawRequested{});
    if (child->presents != 1 || child->redraws || !app.wakeups) failure = 2;
    if (mode == Mode::close) {
      child->emit(cgpui::WindowCloseRequested{});
      app.wake();
      if (child->redraws || child->presents != 1 || !child->destroyed) failure = 3;
    } else if (mode == Mode::external) {
      ++allowed;
      child->emit(cgpui::WindowRedrawRequested{});
      app.wake();
      if (child->redraws || child->presents != 2) failure = 4;
    } else {
      if (mode == Mode::mixed) {
        sibling->emit(cgpui::WindowRedrawRequested{});
        child->emit(key());
        if (child->presents != 1 || sibling->presents != 1 || inputs != 1) failure = 5;
        runtime.defer([&](const auto&) {
          ++deferred;
          runtime.defer([&](const auto&) { ++deferred; });
        });
        (void)runtime.schedule_timer(0, [&](const auto&) { ++timers; });
      }
      if (mode == Mode::park) {
        allowed = limit;
        cgpui::Window(runtime, id).with_context([](const auto& cx) { cx.test_context().run_until_parked(); });
      } else {
        while (!failure && allowed < limit) {
          ++allowed;
          const auto before = app.wakeups;
          app.wake();
          if (child->presents != allowed || (allowed < limit && app.wakeups == before)) failure = 6;
          if (mode == Mode::mixed && (sibling->presents != allowed || timers != 1 || deferred != 2)) failure = 7;
        }
      }
      app.wake();
      if (child->presents != limit || child->redraws != limit - 1) failure = 8;
    }
    runtime.set_after_frame_callback({});
    if (app.root->redraws || (mode != Mode::mixed && sibling->redraws)) failure = 9;
    if (failure) std::cerr << "mode=" << int(mode) << " error=" << failure
                           << " frames=" << child->presents << " wakes=" << app.wakeups << '\n';
  };
  return runtime.run({}, {.request_initial_redraw = false}) ? 10 : failure;
}
} // namespace

int main() {
  int result = 0;
  for (auto mode : {Mode::chain, Mode::close, Mode::external, Mode::park, Mode::mixed})
    result |= check(mode);
  return result;
}

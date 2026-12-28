#include "../../examples/inspector/preview_host.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace {
using namespace cgpui;

struct Root final : View {
  WindowRuntime* runtime = nullptr;
  AnyElement render(ViewContext& context) override {
    runtime = &context.runtime;
    return {};
  }
  void paint(PaintList&, Size) override {}
};

int check(bool enabled, bool capture, bool candidate) {
  TestApp app;
  auto root = app.open_window({}, std::make_unique<Root>());
  root.draw_frame();
  auto& runtime = *root.root_view_as<Root>()->runtime;
  auto a = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  auto b = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  auto& left = *a.root_view_as<lab::Progress>();
  auto& right = *b.root_view_as<lab::Progress>();
  left.focus_slider_on_install();
  left.set_percent(75);
  inspector::PreviewHost host(runtime, a.runtime_id(), b.runtime_id(), capture, enabled);
  if (candidate) {
    left.pause_input(true);
    right.pause_input(true);
    host.expect_first({{75, true}, {25, false}, 2});
  }
  a.draw_frame();
  host.observe_first(a.runtime_id());
  b.draw_frame();
  host.observe_first(b.runtime_id());
  const auto focus = a.input_state().keyboard_focus_element_owner;
  if (!focus || !host.restored()) return 1;
  int request = 0;
  auto send = [&](std::string op, std::string status, int gen = 1) {
    host.start("CG1 " + std::to_string(++request) + " 200 " + std::to_string(a.runtime_id().value) +
               " " + std::to_string(gen) + " " + op);
    auto reply = host.poll();
    return reply && reply->header.ends_with(" " + status);
  };
  const std::string mark = "handoff mark v1 75 demo/slider 25 -";
  const std::string v2 = "handoff mark v2 0.75 demo/slider 0.25 -";
  if (!enabled || capture) return send(mark, "denied") ? 0 : 2;
  if (candidate) {
    if (!send("handoff resume", "denied") || !send("act demo/slider left", "busy")) return 3;
    left.set_percent(74);
    if (!send("handoff activate", "stale")) return 4;
    left.set_percent(75);
    if (!send("handoff activate", "ok") || !send(mark, "stale") || !send(v2, "ok")) return 5;
    a.dispatch_keystroke(KeyboardKey{.key_code = 37});
    return left.percent() == 25 ? 0 : 6;
  }
  if (!send("handoff hold", "stale") || !send(v2, "stale") || !send(mark, "ok")) return 7;
  // A changed after its tree reply and hasn't drawn a frame yet.
  left.set_percent(74);
  if (!send("handoff hold", "stale") || !send(mark, "stale")) return 8;
  left.set_percent(75);
  if (!send(mark, "ok")) return 9;
  right.set_percent(80);
  right.set_percent(25);
  if (!send("handoff hold", "stale") || !send(mark, "ok")) return 10;
  a.release_focus(*focus);
  if (!send("handoff hold", "stale")) return 11;
  a.focus(*focus);
  if (!send(mark, "ok") || !send("handoff hold", "ok")) return 12;
  a.dispatch_keystroke(KeyboardKey{.key_code = 37});
  (void)a.dispatch_platform_event(AccessibilityActionRequested{
      .kind = AccessibilityActionKind::set_range_value, .element_id = focus->value, .numeric_value = 10});
  b.dispatch_pointer_button(MouseButton::left, true, {200, 160});
  b.dispatch_pointer_button(MouseButton::left, false, {200, 160});
  if (left.percent() != 75 || right.percent() != 25 || !send("act demo/slider left", "busy") ||
      !send("reload {}", "busy") || !send("handoff resume", "stale", 9)) return 13;
  b.simulate_resize({0, 0}, {1});
  if (!send("handoff resume", "ok")) return 14;
  a.dispatch_keystroke(KeyboardKey{.key_code = 37});
  return left.percent() == 25 ? 0 : 15;
}
} // namespace

int main() {
  if (auto failure = check(true, false, false)) return failure;
  if (auto failure = check(true, false, true)) return failure + 20;
  if (check(false, false, false) || check(true, true, false)) return 40;
  return 0;
}

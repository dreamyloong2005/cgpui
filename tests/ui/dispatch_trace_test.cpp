#include "runtime_window_lifecycle_test_support.hpp"
#include "cgpui/ui/observation/dispatch.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <iostream>
#include <variant>

namespace rt = runtime_window_test;
using namespace cgpui;

namespace {

#define CHECK(expr) do { if (!(expr)) { \
  std::cerr << "window " << id.value << ", line " << __LINE__ << ": " #expr "\n"; \
  return false; \
} } while (false)

class Node final : public Element {
 public:
  bool focusable() const override { return true; }
  EventResult handle_event(const PlatformEvent& event, const ElementEventContext& cx) override {
    const auto* key = std::get_if<KeyboardKey>(&event);
    if (key && key->key_code == 27) return EventResult::cancelled_event();
    if (cx.gesture == ElementGestureKind::click && id() != cx.target_element_id)
      return cx.dispatch_action("trace.click");
    return EventResult::unhandled();
  }
  EventResult handle_accessibility_action(
      const AccessibilityActionRequested&, const ElementEventContext&) override {
    return EventResult::consumed_event();
  }
};

bool exercise(WindowRuntime& runtime, WindowRuntimeId id, rt::NativeState& native) {
  FrameObserver observer(runtime);
  auto tree = std::make_unique<ElementTree>();
  const auto root = tree->set_root(std::make_unique<Node>());
  const auto skipped = tree->append_child(root, std::make_unique<Node>());
  const auto leaf = tree->append_child(skipped, std::make_unique<Node>());
  tree->get(skipped)->set_enabled(false);
  ViewId view{};
  Window(runtime, id).with_context([&](const ViewContext& cx) {
    view = cx.view_id;
    cx.set_element_tree(std::move(tree));
    cx.request_keyboard_focus(leaf);
    const auto pass = [](const ViewContext&) { return EventResult::unhandled(); };
    const auto stop = [](const ViewContext&) { return EventResult::cancelled_event(); };
    cx.register_focused_element_action(leaf, "trace.click", pass);
    cx.register_view_action("trace.click", pass);
    cx.register_window_action("trace.click", stop, {.enabled = false});
    cx.register_app_action("trace.click", stop);
  });
  CHECK(view.value != 0);
  EventDispatchRecord last;
  const auto send = [&](const PlatformEvent& event) {
    std::shared_ptr<const DispatchTrace> trace;
    runtime.set_after_event_callback([&](const ViewContext& cx, const EventDispatchRecord& e) {
      if (cx.window_runtime_id != id) return;
      trace = observer.dispatch_trace(cx);
      last = e;
    });
    native.emit(event);
    runtime.set_after_event_callback({});
    return trace;
  };

  // The ancestry includes the disabled node, but no handler was called there.
  observer.set_dispatch_limit(3);
  const auto exact = send(rt::key());
  CHECK(exact && !exact->truncated && exact->steps.size() == 3);
  CHECK(last.route.target_element_id == leaf && last.route.element_ancestry.size() == 3);
  CHECK(exact->steps[0].stage == DispatchStage::target && exact->steps[0].element == leaf);
  CHECK(exact->steps[1].stage == DispatchStage::bubble && exact->steps[1].element == root);
  CHECK(exact->steps[2].stage == DispatchStage::view && exact->steps[2].view == view);
  for (const auto& step : exact->steps) {
    CHECK(!step.result.consumed && !step.result.cancelled && !step.action);
  }

  const auto cancelled = send(KeyboardKey{.key_code = 27});
  CHECK(cancelled && !cancelled->truncated && cancelled->steps.size() == 1);
  const auto& target = cancelled->steps.front();
  CHECK(target.stage == DispatchStage::target && target.element == leaf);
  CHECK(target.result.consumed && target.result.cancelled && last.result.cancelled);

  // Truncation cannot suppress later handlers or affect the final result.
  const KeyboardKey enter{.key_code = 13};
  const auto limited = send(enter);
  CHECK(limited && limited->truncated && limited->steps.size() == 3 && last.result.cancelled);
  CHECK(limited->steps.back().stage == DispatchStage::click_target);

  observer.set_dispatch_limit(16);
  const auto full = send(enter);
  CHECK(full && !full->truncated && full->steps.size() == 7 && last.result.cancelled);
  const auto& steps = full->steps;
  CHECK(steps[0].stage == DispatchStage::target && steps[0].element == leaf);
  CHECK(steps[1].stage == DispatchStage::bubble && steps[1].element == root);
  CHECK(steps[2].stage == DispatchStage::click_target && steps[2].element == leaf);
  CHECK(steps[3].stage == DispatchStage::action && steps[3].action == ActionScope::focused_element);
  CHECK(steps[3].element == leaf && !steps[3].view && !steps[3].result.consumed);
  CHECK(steps[4].stage == DispatchStage::action && steps[4].action == ActionScope::view);
  CHECK(steps[4].view == view && !steps[4].element && !steps[4].result.consumed);
  CHECK(steps[5].stage == DispatchStage::action && steps[5].action == ActionScope::app);
  CHECK(!steps[5].view && !steps[5].element && steps[5].result.cancelled);
  CHECK(steps[6].stage == DispatchStage::click_bubble && steps[6].element == root);
  CHECK(steps[6].result.cancelled && !steps[6].action);

  const auto invoked = send(AccessibilityActionRequested{
      .kind = AccessibilityActionKind::invoke, .element_id = leaf.value});
  CHECK(invoked && !invoked->truncated && invoked->steps.size() == 1);
  const auto& access = invoked->steps.front();
  CHECK(access.stage == DispatchStage::accessibility && access.element == leaf);
  CHECK(access.result.consumed && !access.result.cancelled && last.result.consumed);
  return true;
}

} // namespace

int main() {
  rt::Application app;
  rt::View root;
  std::vector<std::unique_ptr<rt::Renderer>> renderers;
  WindowRuntime runtime(app, root, [&](const auto&) -> Result<Renderer*> {
    renderers.push_back(std::make_unique<rt::Renderer>(app.last_created));
    return renderers.back().get();
  });
  int failure = 2;
  app.on_run = [&] {
    const auto child = runtime.try_open_window(WindowOptions{}.size(240, 120), std::make_unique<rt::View>());
    if (!child || app.children.empty()) return;
    const bool a = exercise(runtime, runtime.root_window_runtime_id(), *app.root);
    const bool b = exercise(runtime, child->runtime_id, *app.children.back());
    failure = a && b ? 0 : 1;
  };
  return runtime.run({}, {.request_initial_redraw = false}) == 0 ? failure : 3;
}

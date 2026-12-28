#include "runtime_window_lifecycle_test_support.hpp"
#include "cgpui/ui/observation/dispatch.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <iostream>
#include <variant>

namespace rt = runtime_window_test;
using namespace cgpui;

namespace {
using Change = DispatchInvalidation;
using Trace = std::shared_ptr<const DispatchTrace>;

#define CHECK(expr) do { if (!(expr)) { \
  std::cerr << "window " << id.value << ", line " << __LINE__ << ": " #expr "\n"; \
  return false; \
} } while (false)

class RequestingNode final : public Element {
 public:
  explicit RequestingNode(Window window) : window_(window) {}
  bool focusable() const override { return true; }
  EventResult handle_event(const PlatformEvent&, const ElementEventContext& cx) override {
    if (cx.gesture == ElementGestureKind::click) {
      window_.request_layout();
      return EventResult::consumed_event();
    }
    window_.request_paint();
    return EventResult::unhandled();
  }
  EventResult handle_accessibility_action(
      const AccessibilityActionRequested&, const ElementEventContext&) override {
    window_.request_render();
    return EventResult::consumed_event();
  }

 private:
  Window window_;
};

bool measured(const DispatchStep& step, DispatchStage stage, Change change) {
  return step.stage == stage && step.invalidation == change && step.elapsed_ns.has_value();
}

bool exercise(WindowRuntime& runtime, WindowRuntimeId id, WindowRuntimeId other,
              rt::NativeState& native, rt::View& view) {
  FrameObserver observer(runtime);
  observer.set_dispatch_limit(8);
  Trace nested;
  int deferred = 0;
  const auto send = [&](const PlatformEvent& event) {
    Trace trace;
    runtime.set_after_event_callback([&](const ViewContext& cx, const EventDispatchRecord& record) {
      if (record.event_kind == EventKind::pointer_capture_changed) {
        nested = observer.dispatch_trace(cx);
        return;
      }
      cx.request_render(); // too late to become part of the completed dispatch
      trace = observer.dispatch_trace(cx);
    });
    native.emit(event);
    runtime.set_after_event_callback({});
    return trace;
  };
  runtime.register_window_action("strong", [](const ViewContext& cx) {
    cx.request_render();
    cx.request_layout();
    cx.request_paint();
    return EventResult::consumed_event();
  });
  runtime.register_window_action("weak", [](const ViewContext& cx) {
    cx.request_paint();
    return EventResult::consumed_event();
  });
  view.on_event = [&](const PlatformEvent& event, const ViewContext& cx) {
    const auto* key = std::get_if<KeyboardKey>(&event);
    if (!key) {
      cx.request_render();
    } else if (key->key_code == 65) {
      cx.request_paint();
      (void)cx.dispatch_action("strong");
    } else if (key->key_code == 66) {
      Window(runtime, other).request_render();
      native.emit(PointerCaptureChanged{.captured = false});
      cx.defer([&](const ViewContext& later) {
        ++deferred;
        later.request_render();
      });
    } else {
      (void)cx.dispatch_action("weak");
      cx.request_layout();
    }
    return EventResult::unhandled();
  };
  // No frames between requests: scheduling may coalesce, trace attribution must not.
  const auto full = send(rt::key());
  const auto isolated = send(KeyboardKey{.key_code = 66});
  observer.set_dispatch_limit(1);
  const auto limited = send(KeyboardKey{.key_code = 67});
  view.on_event = {};
  CHECK(full && !full->truncated && full->steps.size() == 2 && full->invalidation == Change::render);
  const auto& action = full->steps[0];
  const auto& caller = full->steps[1];
  CHECK(measured(action, DispatchStage::action, Change::render) && action.result.consumed);
  CHECK(measured(caller, DispatchStage::view, Change::paint) && !caller.result.consumed);
  CHECK(*caller.elapsed_ns >= *action.elapsed_ns); // inclusive duration; both may be zero
  CHECK(nested && nested->steps.size() == 1 && nested->invalidation == Change::render);
  CHECK(measured(nested->steps.front(), DispatchStage::view, Change::render));
  CHECK(deferred == 1 && isolated && isolated->steps.size() == 1 && isolated->invalidation == Change::none);
  CHECK(measured(isolated->steps.front(), DispatchStage::view, Change::none));
  CHECK(limited && limited->truncated && limited->steps.size() == 1 && limited->invalidation == Change::layout);
  CHECK(measured(limited->steps.front(), DispatchStage::action, Change::paint));

  observer.set_dispatch_limit(8);
  const Window window(runtime, id);
  auto tree = std::make_unique<ElementTree>();
  const auto leaf = tree->set_root(std::make_unique<RequestingNode>(window));
  window.with_context([&](const ViewContext& cx) {
    cx.set_element_tree(std::move(tree));
    cx.request_keyboard_focus(leaf);
  });
  const auto click = send(KeyboardKey{.key_code = 13});
  CHECK(click && click->steps.size() == 2 && click->invalidation == Change::layout);
  CHECK(measured(click->steps[0], DispatchStage::target, Change::paint));
  CHECK(measured(click->steps[1], DispatchStage::click_target, Change::layout));
  const auto invoke = send(AccessibilityActionRequested{
      .kind = AccessibilityActionKind::invoke, .element_id = leaf.value});
  CHECK(invoke && invoke->steps.size() == 1 && invoke->invalidation == Change::render);
  CHECK(measured(invoke->steps[0], DispatchStage::accessibility, Change::render));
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
    auto view = std::make_unique<rt::View>();
    auto* child = view.get();
    const auto opened = runtime.try_open_window(WindowOptions{}.size(240, 120), std::move(view));
    if (!opened || app.children.empty()) return;
    const auto a = runtime.root_window_runtime_id(), b = opened->runtime_id;
    const bool root_ok = exercise(runtime, a, b, *app.root, root);
    const bool child_ok = exercise(runtime, b, a, *app.children.back(), *child);
    failure = root_ok && child_ok ? 0 : 1;
  };
  return runtime.run({}, {.request_initial_redraw = false}) == 0 ? failure : 3;
}

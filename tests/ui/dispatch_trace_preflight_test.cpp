#include "runtime_window_lifecycle_test_support.hpp"
#include "cgpui/ui/observation/dispatch.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <array>
#include <iostream>

namespace rt = runtime_window_test;
using namespace cgpui;

namespace {

#define CHECK(expr) do { if (!(expr)) { \
  std::cerr << "line " << __LINE__ << ": " #expr "\n"; \
  return false; \
} } while (false)

class StaticView final : public View {
 public:
  bool supports_static_render() const override { return true; }
  StaticElementTreeView render_static(ViewContext&) override { return {nodes, children, ElementId{1}}; }
  void paint(PaintList&, Size) override {}
  EventResult handle_event(const PlatformEvent&, const ViewContext&) override {
    return EventResult::unhandled();
  }

 private:
  std::array<StaticElementNode, 2> nodes{
      StaticElementNode{.id = {1}, .children = {0, 1}, .bounds = {{0, 0}, {200, 100}}},
      StaticElementNode{.id = {2}, .parent_id = {1}, .bounds = {{10, 10}, {80, 40}}}};
  std::array<ElementId, 1> children{ElementId{2}};
};

struct Sample {
  WindowRuntimeId window;
  EventDispatchRecord event;
  std::shared_ptr<const DispatchTrace> trace;
};

bool static_hit(const Sample& sample, const Window& window) {
  // These nodes supply the hit and ancestry, not dynamic event handlers.
  CHECK(sample.window == window.runtime_id() && sample.event.event_kind == EventKind::pointer_moved);
  CHECK(sample.event.route.target_element_id == ElementId{2});
  CHECK((sample.event.route.element_ancestry == std::vector<ElementId>{{2}, {1}}));
  CHECK(sample.trace && !sample.trace->truncated && sample.trace->steps.size() == 1);
  const auto& only = sample.trace->steps.front();
  CHECK(only.stage == DispatchStage::view && only.view == window.root_view_id());
  CHECK(!only.element && !only.action && !only.result.consumed);
  return true;
}

bool bound_key(const Sample& sample, const Window& window) {
  CHECK(sample.window == window.runtime_id() && sample.event.event_kind == EventKind::keyboard_key);
  CHECK(!sample.event.result.consumed && !sample.event.result.cancelled);
  CHECK(sample.trace && !sample.trace->truncated && sample.trace->steps.size() == 2);
  const auto& action = sample.trace->steps.front();
  const auto& view = sample.trace->steps.back();
  CHECK(action.stage == DispatchStage::action && action.action == ActionScope::window);
  CHECK(action.result.consumed && !action.result.cancelled);
  CHECK(view.stage == DispatchStage::view && view.view == window.root_view_id());
  CHECK(!view.result.consumed && !view.result.cancelled);
  return true;
}

bool exercise(WindowRuntime& runtime, rt::Application& app) {
  const auto opened = runtime.try_open_window(WindowOptions{}.size(200, 100), std::make_unique<StaticView>());
  CHECK(opened && !app.children.empty());
  const Window root(runtime, runtime.root_window_runtime_id()), child(runtime, opened->runtime_id);
  const auto native = app.children.back();
  app.root->emit(WindowRedrawRequested{});
  native->emit(WindowRedrawRequested{});
  auto observer = std::make_unique<FrameObserver>(runtime);
  observer->set_dispatch_limit(8);
  const auto send = [&](rt::NativeState& source, const PlatformEvent& event) {
    Sample sample{};
    runtime.set_after_event_callback([&](const ViewContext& cx, const EventDispatchRecord& e) {
      sample = {cx.window_runtime_id, e, observer->dispatch_trace(cx)};
    });
    source.emit(event);
    runtime.set_after_event_callback({});
    return sample;
  };
  const PointerMoved move{.position = {20, 20}};
  CHECK(static_hit(send(*app.root, move), root));
  CHECK(static_hit(send(*native, move), child));

  // This child action actually runs, but its result is not part of the root
  // dispatch. The consumed binding itself does not suppress the root view.
  int child_calls = 0;
  bool replace = false;
  runtime.register_app_action("child", [&](const ViewContext& cx) {
    if (cx.window_runtime_id == child.runtime_id()) ++child_calls;
    return EventResult::cancelled_event();
  });
  runtime.register_window_action("bound", [&](const ViewContext&) {
    child.with_context([](const ViewContext& cx) { (void)cx.dispatch_action("child"); });
    if (replace) {
      observer.reset();
      observer = std::make_unique<FrameObserver>(runtime);
      observer->set_dispatch_limit(8);
    }
    return EventResult::consumed_event();
  });
  runtime.bind_key(KeyBinding{.key_code = 65, .action_name = "bound"});
  const auto first = send(*app.root, rt::key());
  replace = true;
  const auto interrupted = send(*app.root, rt::key());
  replace = false;
  const auto resumed = send(*app.root, rt::key());
  const auto pass = [](const ViewContext&) { return EventResult::unhandled(); };
  runtime.register_app_action("child", pass);
  runtime.register_window_action("bound", pass);
  CHECK(child_calls == 3 && bound_key(first, root));
  CHECK(interrupted.window == root.runtime_id() && !interrupted.trace);
  CHECK(bound_key(resumed, root) && resumed.trace != first.trace);
  return true;
}

} // namespace

int main() {
  rt::Application app;
  StaticView root;
  std::vector<std::unique_ptr<rt::Renderer>> renderers;
  WindowRuntime runtime(app, root, [&](const auto&) -> Result<Renderer*> {
    renderers.push_back(std::make_unique<rt::Renderer>(app.last_created));
    return renderers.back().get();
  });
  int failure = 2;
  app.on_run = [&] { failure = exercise(runtime, app) ? 0 : 1; };
  return runtime.run({}, {.request_initial_redraw = false}) == 0 ? failure : 3;
}

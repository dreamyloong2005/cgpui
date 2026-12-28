#include "runtime_window_lifecycle_test_support.hpp"
#include "cgpui/ui/observation/dispatch.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <iostream>

namespace rt = runtime_window_test;
using namespace cgpui;

int main() {
  rt::Application app;
  rt::View view;
  ScrollState state;
  TextModel text("abcd");
  std::unique_ptr<rt::Renderer> renderer;
  WindowRuntime runtime(app, view, [&](const auto&) -> Result<Renderer*> {
    renderer = std::make_unique<rt::Renderer>(app.last_created);
    return renderer.get();
  });
  FrameObserver observer(runtime);
  observer.set_dispatch_limit(8);

  constexpr Size viewport{200, 80};
  auto tree = std::make_unique<ElementTree>();
  const auto pane = tree->set_root(scroll(state, std::make_unique<FixedSizeElement>(Size{200, 500})));
  const auto field = tree->append_child(pane, text_input(text).font_size(20).build());
  (void)tree->layout_root({.constraints = {.max_size = viewport}});
  runtime.set_element_tree(std::move(tree));

  int failure = 1;
  app.on_run = [&] {
    const auto check = [&](const PlatformEvent& event, ElementId hit, DispatchStage stage, ElementId owner) {
      bool matched = false;
      runtime.set_after_event_callback([&](const ViewContext& cx, const EventDispatchRecord& record) {
        const auto trace = observer.dispatch_trace(cx);
        if (!trace || trace->truncated || trace->steps.size() != 1) return;
        const auto& step = trace->steps.front();
        matched = record.route.target_element_id == hit && record.result.consumed && !record.result.cancelled &&
                  step.stage == stage && step.element == owner && !step.view && !step.action &&
                  step.result.consumed && !step.result.cancelled &&
                  step.elapsed_ns.has_value() == (stage == DispatchStage::target);
      });
      app.root->emit(event);
      runtime.set_after_event_callback({});
      if (!matched) std::cerr << "Expected one consumed step for owner #" << owner.value
                              << " at stage " << int(stage) << '\n';
      return matched;
    };

    // A wheel over the text field is consumed by its enclosing scroll state.
    constexpr Point start{2, 5}, end{175, 55};
    if (!check(PointerScrolled{.delta = {0, 24}, .position = start}, field, DispatchStage::scroll, pane) ||
        state.offset().y != 24) return;
    failure = 2;
    if (!check(PointerButton{.button = MouseButton::left, .pressed = true, .position = start},
               field, DispatchStage::target, field) || !text.selection().collapsed) return;

    // The hit has moved to the pane, but selection still belongs to the field.
    failure = 3;
    if (!check(PointerMoved{.position = end}, pane, DispatchStage::text_selection, field) ||
        text.selection().collapsed) return;
    failure = 4;
    if (!check(PointerButton{.button = MouseButton::left, .pressed = false, .position = end},
               pane, DispatchStage::text_selection, field) || text.selection().collapsed) return;
    failure = 0;
  };
  return runtime.run({.size = viewport}, {.request_initial_redraw = false}) == 0 ? failure : 5;
}

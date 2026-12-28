#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/widget_tree.hpp"

#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;

class Pane final : public View {
 public:
  enum class Case { initial, retained, explicit_request, cleared, interrupted,
                    disabled, decoration, removed, ambiguous, unstable };
  Case scenario = Case::initial;
  ElementId strip, field, other, extra;

  AnyElement render(ViewContext& cx) override {
    WidgetTreeBuilder tree(cx);
    const auto add = [&](ElementId& id, bool enabled = true, bool stable = true) {
      tree.add(tree.root(), WidgetNode{.bounds = {{}, {80, 24}},
               .focusable = &id != &field || scenario != Case::decoration, .enabled = enabled},
               stable, &id);
    };
    add(strip);
    tree.request_focus(&strip);
    if (scenario != Case::initial) add(extra); // Reuses the field's previous numeric ID.
    const auto append = [&] {
      if (scenario != Case::removed) add(field, scenario != Case::disabled, scenario != Case::unstable);
      add(other);
      if (scenario == Case::explicit_request) tree.request_focus(&other);
      if (scenario == Case::cleared) tree.request_focus(nullptr);
      if (scenario == Case::interrupted) throw Case::interrupted;
    };
    if (scenario == Case::initial) {
      append();
      tree.request_focus(&field);
    } else {
      if (scenario == Case::ambiguous) other = field;
      try {
        tree.preserve_focus(append);
      } catch (Case reason) {
        if (reason != Case::interrupted) throw;
      }
    }
    tree.install(cx);
    return {};
  }
  void paint(PaintList&, Size) override {}
};
} // namespace

int main() {
  TestApp app;
  auto root = app.open_window(WindowOptions{}.size(300, 180), std::make_unique<Pane>());
  auto child = app.open_window(WindowOptions{}.size(300, 180), std::make_unique<Pane>());
  root.draw_frame();
  const auto before = root.input_state().keyboard_focus_element_owner;
  auto& pane = *child.root_view_as<Pane>();
  using enum Pane::Case;
  for (auto scenario : {retained, explicit_request, cleared, interrupted,
                        disabled, decoration, removed, ambiguous, unstable}) {
    pane.scenario = initial;
    child.draw_frame();
    const auto id = pane.field;
    CHECK(child.input_state().keyboard_focus_element_owner == id);
    pane.scenario = scenario;
    child.draw_frame();
    CHECK(pane.extra == id);
    const auto owner = child.input_state().keyboard_focus_element_owner;
    if (scenario == cleared) {
      // Clearing the host request does not synthesize a new one.
      CHECK(owner != pane.strip && owner != pane.field && owner != pane.other);
    } else {
      const auto expected = scenario == retained ? pane.field : scenario == explicit_request ? pane.other : pane.strip;
      CHECK(expected != id && owner == expected);
    }
    CHECK(root.input_state().keyboard_focus_element_owner == before);
  }
  return 0;
}

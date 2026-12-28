#include "cgpui/testing/driver.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/widget_tree.hpp"

#include <array>

namespace {
using namespace cgpui;
using namespace cgpui::testing;

class Controls final : public View {
 public:
  AnyElement render(ViewContext& context) override {
    std::array<ElementId, 2> panels, buttons, labels;
    WidgetTreeBuilder tree(context);
    for (int i = 0; i < 2; ++i) {
      auto parent = tree.add(tree.root(), WidgetNode{.bounds = {{}, {400, 240}}}, true, &panels[i]);
      tree.add(parent, WidgetNode{.role = AccessibilityRole::button, .name = "Save",
          .bounds = {{10, 10}, {60, 24}}, .hit_testable = true}, true, &buttons[i]);
      tree.add(tree.root(), WidgetNode{.role = AccessibilityRole::label, .name = "Duplicate",
          .bounds = {{10, 50}, {60, 24}}}, true, &labels[i]);
    }
    tree.add(tree.root(), WidgetNode{.name = "Cover", .bounds = {{10, 10}, {60, 24}},
                                    .hit_testable = true, .z_order = 30});
    tree.add(tree.root(), WidgetNode{.name = "Disabled", .bounds = {{100, 40}, {60, 24}},
                                    .hit_testable = true, .enabled = false});
    tree.add(tree.root(), WidgetNode{.name = "Below", .bounds = {{100, 340}, {60, 24}},
                                    .hit_testable = true});
    tree.add(tree.root(), WidgetNode{.name = "Veto", .bounds = {{260, 30}, {80, 24}},
        .on_action = [](const AccessibilityActionRequested&) {
          return EventResult::cancelled_event();
        }});
    tree.install(context);
    for (int i = 0; i < 2; ++i) {
      FrameObserver::tag(context, panels[i], i == 0 ? "left" : "right");
      FrameObserver::tag(context, buttons[i], "save");
      FrameObserver::tag(context, labels[i], "duplicate");
    }
    return {};
  }
  void paint(PaintList&, Size) override {}
  EventResult handle_event(const PlatformEvent& event, const ViewContext&) override {
    if (std::holds_alternative<PointerButton>(event)) ++presses;
    return EventResult::unhandled();
  }
  int presses = 0;
};
} // namespace

int main() {
  TestApp app;
  FrameObserver observer(app);
  auto window = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<Controls>());
  const auto& presses = window.root_view_as<Controls>()->presses;
  Driver driver(observer, window);
  if (driver.refresh() != Step::ok) return 1;
  const auto frame = observer.latest(window);
  const Locator save{.role = AccessibilityRole::button, .name = "Save"};
  auto match = locate(*frame, save);
  if (match.match != Match::ambiguous || match.unique() || match.candidates.size() != 2) return 2;
  if (frame->key_path(match.candidates[0].index) == frame->key_path(match.candidates[1].index)) return 3;
  if (driver.click(save) != Step::ambiguous ||
      driver.click(Locator{.key_path = {"duplicate"}}) != Step::ambiguous) return 4;
  if (driver.click(Locator{.name = "Below"}) != Step::not_visible) return 5;
  if (driver.click(Locator{.name = "Disabled"}) != Step::disabled) return 6;
  if (driver.click(Locator{.key_path = {"left", "save"}}) != Step::occluded) return 7;
  if (driver.click(Locator{.key_path = {"left/save"}}) != Step::missing || presses) return 8;
  if (driver.action(Locator{.name = "Veto"}, {}) != Step::cancelled) return 10;
  return driver.click(Locator{.name = "Cover"}) == Step::ok && presses == 2 ? 0 : 9;
}

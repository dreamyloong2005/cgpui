#include "cgpui/testing/driver.hpp"
#include "cgpui/ui/tree_view.hpp"
#include "../ui/workbench_test_support.hpp"

#include <iostream>
#include <string>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace cgpui::testing;
  TestApp app;
  FrameObserver observer(app);
  TreeView tree;
  std::vector<TreeItem> items;
  for (std::size_t i = 0; i < 100000; ++i) items.push_back({i + 1, "file " + std::to_string(i)});
  tree.set_roots(std::move(items));
  const Rect bounds{{40, 44}, {250, 132}}; // Six rows, plus four overscan rows on either side.
  auto window = app.open_window(WindowOptions{}.size(600, 440),
                                std::make_unique<workbench_test::HostView>());
  auto& view = *window.root_view_as<workbench_test::HostView>();
  view.build = [&](WidgetTreeBuilder& b, const ViewContext& cx) {
    tree.layout(bounds, cx.scale);
    tree.append_elements(b, b.root());
  };
  std::size_t wheels = 0;
  bool centered = true;
  view.on_event = [&](const PlatformEvent& e, const ViewContext& cx) {
    if (auto* wheel = std::get_if<PointerScrolled>(&e)) {
      ++wheels;
      centered &= wheel->position.x == 165 && wheel->position.y == 110 && !wheel->precise;
    }
    return tree.handle_event(e, cx);
  };
  const Driver driver(observer, window);
  const Locator files{.role = AccessibilityRole::tree, .name = "Tree"};
  const auto row = [](int i) {
    return Locator{.role = AccessibilityRole::tree_item, .name = "file " + std::to_string(i)};
  };
  constexpr Point down{0, -1}, up{0, 1};
  CHECK(driver.refresh() == Step::ok);
  const auto first = observer.latest(window);
  const auto overscan = locate(*first, row(8)).unique();
  CHECK(overscan && first->nodes.size() <= 12);
  CHECK(driver.scroll_to(files, row(8), down, 0) == Step::timeout && wheels == 0);
  CHECK(driver.scroll_to(files, row(8), down, 1) == Step::ok && wheels == 1);
  CHECK(!observer.resolve(*overscan) && tree.scroll_offset() == 66);
  CHECK(driver.scroll_to(files, row(8), down, 0) == Step::ok && wheels == 1);
  CHECK(driver.scroll_to(files, row(21), down, 4) == Step::timeout && wheels == 5);
  CHECK(driver.scroll_to(files, row(21), down, 1) == Step::ok && wheels == 6);
  CHECK(locate(*observer.latest(window), row(0)).match == Match::missing);
  CHECK(driver.action(row(21), {.kind = AccessibilityActionKind::select}) == Step::ok);
  CHECK(tree.selected(22));
  CHECK(driver.scroll_to(files, row(0), up, 6) == Step::ok && wheels == 12);
  CHECK(tree.scroll_offset() == 0 && tree.selected(22));
  // A large wheel delta is still one event. Neither the driver nor the
  // collector needs to materialize the intervening rows.
  CHECK(driver.scroll_to(files, row(99999), {0, -40000}, 1) == Step::ok && wheels == 13);
  CHECK(driver.action(row(99999), {.kind = AccessibilityActionKind::select}) == Step::ok);
  CHECK(tree.selected(100000) && !tree.selected(22));
  CHECK(driver.scroll_to(files, row(100000), down, 2) == Step::timeout && wheels == 15);
  CHECK(centered && observer.latest(window)->nodes.size() <= 12);
  std::cout << "virtual tree: " << tree.row_count() << " rows, " << wheels << " wheel events, "
            << observer.latest(window)->nodes.size() << " final nodes\n";
  return 0;
}

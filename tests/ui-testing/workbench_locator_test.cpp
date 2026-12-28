#include "cgpui/testing/driver.hpp"
#include "cgpui/ui/tab_strip.hpp"
#include "cgpui/ui/tree_view.hpp"
#include "../ui/workbench_test_support.hpp"

int main() {
  using namespace cgpui;
  using namespace cgpui::testing;
  TreeView tree;
  tree.set_roots({TreeItem{.id = 12, .label = "main.cpp"}});
  TabStrip tabs;
  tabs.set_tabs({TabItem{.id = 33, .title = "main.cpp"}});
  TestApp app;
  FrameObserver observer(app);
  auto window = app.open_window(WindowOptions{}.size(600, 400),
                                std::make_unique<workbench_test::HostView>());
  window.root_view_as<workbench_test::HostView>()->build =
      [&](WidgetTreeBuilder& builder, const ViewContext& context) {
        tree.layout({{0, 0}, {200, 400}}, context.scale);
        tabs.layout({{200, 0}, {400, 34}}, context.scale, workbench_theme(SystemAppearance{}, nullptr));
        tree.append_elements(builder, builder.root());
        tabs.append_elements(builder, builder.root());
      };
  window.draw_frame();
  const auto frame = observer.latest(window);
  if (!frame || locate(*frame, Locator{.name = "main.cpp"}).match != Match::ambiguous) return 1;
  const auto row = locate(*frame, Locator{.role = AccessibilityRole::tree_item, .name = "main.cpp"}).unique();
  const auto tab = locate(*frame, Locator{.role = AccessibilityRole::tab, .name = "main.cpp"}).unique();
  if (!row || !tab || row == tab) return 2;
  const auto item = observer.resolve(*row);
  const auto page = observer.resolve(*tab);
  if (!item || !page || !item->bounds || !page->bounds || !item->element_id || !page->element_id) return 3;
  if (item->bounds->origin.x >= 200 || page->bounds->origin.x < 200) return 4;
  bool selected = false;
  tabs.on_event([&](const TabStripEvent& event) {
    selected = event.kind == TabStripEventKind::select && event.tab == 33;
  });
  if (Driver(observer, window).action(Locator{.role = AccessibilityRole::tab, .name = "main.cpp"},
                                     {.kind = AccessibilityActionKind::select}) != Step::ok ||
      !selected) return 7;
  tree.set_roots({TreeItem{.id = 14, .label = "new.cpp"}});
  window.draw_frame();
  if (observer.resolve(*row) || observer.resolve(*tab)) return 5;
  const auto latest = observer.latest(window);
  return locate(*latest, Locator{.name = "main.cpp"}).unique() &&
         locate(*latest, Locator{.name = "new.cpp"}).unique() ? 0 : 6;
}

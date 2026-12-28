#include "cgpui/dock/host.hpp"

#include "../ui/workbench_test_support.hpp"

#include <cmath>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace workbench_test;
  TestApp app;
  DockSession session({{1, "One"}, {2, "Two"}, {3, "Three"}, {4, "Four"}});
  DockHost host(session);
  const auto theme = workbench_theme({});
  auto window = app.open_window(WindowOptions{}.size(1000, 600), std::make_unique<HostView>());
  auto* view = window.root_view_as<HostView>();
  bool content_lost = false;
  view->build = [&](WidgetTreeBuilder& builder, const ViewContext& cx) {
    host.layout({{}, cx.viewport_size}, cx.scale, theme);
    host.append_elements(builder, builder.root());
    if (content_lost) host.fallback_to_tabs(builder);
  };
  view->on_event = [&](const PlatformEvent& event, const ViewContext& cx) {
    return host.handle_event(event, cx);
  };
  view->on_paint = [&](PaintList& list) { host.paint(list, theme, {}); };
  const auto start = [&](PanelId id, Point end) {
    window.dispatch_pointer_button(MouseButton::left, true, center(*host.tab_rect(id)));
    window.dispatch_pointer_move(end);
  };
  const auto drop = [&](Point point) {
    window.dispatch_pointer_button(MouseButton::left, false, point);
    window.draw_frame();
  };
  window.draw_frame();
  const auto& layout = session.layout();
  CHECK(host.panes().size() == 1 && host.tab_rect(4));
  start(2, {975, 300});
  CHECK(host.preview() && host.preview()->drop.edge == DockEdge::right);
  CHECK(window.input_state().pointer_captured && layout.nodes.size() == 1);
  key(window, 27);
  drop({975, 300});
  CHECK(!host.preview() && !window.input_state().pointer_captured && layout.tabs(1)->active == 1);
  start(2, {975, 300});
  (void)window.dispatch_platform_event(PointerCaptureChanged{.captured = false});
  drop({975, 300});
  CHECK(!host.preview() && layout.nodes.size() == 1);
  start(2, {975, 300});
  CHECK(session.select(4));
  drop({975, 300});
  CHECK(!host.preview() && !window.input_state().pointer_captured && layout.nodes.size() == 1);
  start(2, {975, 300});
  drop({975, 300});
  CHECK(host.panes().size() == 2 && layout.group_of(2) != 1);
  start(3, {750, 250});
  drop({750, 250});
  CHECK(layout.group_of(2) == layout.group_of(3));
  start(2, {980, 16});
  drop({980, 16});
  CHECK(layout.tabs(layout.group_of(3))->panels.front() == 3);
  start(4, {120, 598});
  CHECK(host.preview() && host.preview()->drop.outer);
  drop({120, 598});
  CHECK(host.panes().size() == 3 && host.panes().back().bounds.size.width == 1000);
  key(window, 13, {.control = true});
  window.draw_frame();
  CHECK(host.panes().size() == 1 && host.panes().front().active == 4);
  key(window, 13, {.control = true});
  window.draw_frame();
  key(window, 33, {.control = true});
  window.draw_frame();
  CHECK(host.panes().size() == 2 && layout.group_of(4) == layout.group_of(2));
  key(window, 38, {.control = true});
  window.draw_frame();
  CHECK(host.panes().size() == 3 && host.panes()[1].active == 4);
  window.simulate_resize({1500, 900}, DpiScale{1.5F});
  window.draw_frame();
  auto pane = host.panes()[0].bounds;
  CHECK(std::fabs(pane.size.width - 500) <= 1);
  window.dispatch_pointer_button(MouseButton::left, true, {pane.size.width, 200});
  const auto divider = window.input_state().keyboard_focus_element_owner;
  content_lost = true;
  window.dispatch_pointer_move({60, 200});
  drop({60, 200});
  CHECK(divider && window.input_state().keyboard_focus_element_owner == divider);
  content_lost = false;
  CHECK(host.panes()[0].bounds.size.width >= 139 && host.panes()[0].bounds.size.width <= 141);
  start(1, {300, 300});
  CHECK(session.close(1));
  drop({300, 300});
  CHECK(!layout.group_of(1) && layout.valid() && !host.preview());
}

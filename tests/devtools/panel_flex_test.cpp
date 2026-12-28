#include "panel_layout_test_support.hpp"

namespace {
Point screen(Point logical) {
  return {24 + logical.x * 1.22F, 95.6F + logical.y * 1.22F};
}

enum class Highlight { none, line, item };

std::string paint(Panel& panel, int expected, std::optional<Point> origin = {}, Highlight focus = Highlight::item) {
  PaintList list;
  panel.paint(list, {840, 588});
  std::string text;
  int outlines = 0, lines = 0, items = 0;
  for (const auto& cmd : list.commands()) {
    if (cmd.kind == PaintCommandKind::text) text += cmd.text.content + '\n';
    const auto& shape = cmd.rounded_rect;
    if (cmd.kind != PaintCommandKind::rounded_rect || !shape.border_color) continue;
    check(cmd.clip_rect && close_to(cmd.clip_rect->origin.x, 24) && close_to(cmd.clip_rect->origin.y, 95.6F) &&
          close_to(cmd.clip_rect->size.width, 488) && close_to(cmd.clip_rect->size.height, 292.8F), "preview clip");
    if (!shape.fill_enabled && shape.border_width == 1) ++outlines;
    if (!shape.fill_enabled && shape.border_width == 2) ++lines;
    if (shape.fill_enabled && shape.border_width == 3) {
      ++items;
      if (origin)
        check(close_to(shape.rect.origin.x, screen(*origin).x) && close_to(shape.rect.origin.y, screen(*origin).y),
              "selected item not mapped to the preview");
    }
  }
  check(outlines == expected && lines == (focus != Highlight::none) && items == (focus == Highlight::item),
        "line and item overlays");
  return text;
}
} // namespace

int main() {
  Session limited;
  limited.flex_mode = true;
  const int result = run_layout_panel(limited, {.max_flex_items = 1},
      [&](WindowRuntime&, Desktop&, Panel& panel, FakeWindow&, const int&) {
    const auto frame = limited.ticket.frame();
    check(frame && frame->flex_samples_incomplete && frame->flexes.empty() && !panel.selected() &&
          paint(panel, 0, {}, Highlight::none).contains("Incomplete flex samples"), "dropped containers");
  });
  if (result) return result;
  Session session;
  session.flex_mode = true;
  return run_layout_panel(session, {.max_flex_items = 4096},
      [&](WindowRuntime& runtime, Desktop& desktop, Panel& panel, FakeWindow& window, const int& forwarded) {
    const auto key = [&](unsigned code) { window.callback(KeyboardKey{.key_code = code}); };
    const auto click = [&](Point where) {
      for (bool down : {true, false})
        window.callback(PointerButton{.button = MouseButton::left, .pressed = down, .position = where});
    };
    const auto first = session.ticket.frame();
    check(first && first->flexes.size() == 2 && !first->flex_samples_incomplete && first->grids.empty() &&
          panel.selected() == NodeHandle{first->key, 0}, "root selection");
    const auto initial = paint(panel, 7, Point{32, 17});
    for (auto label : {"Flex A / Forward", "Main X   /   gap 10", "Cross Y   /   line gap 12",
                       "Line 1/2   /   free 40   /   auto share 20   /   spacing 10", "Item 1/3   /   order -1",
                       "96 x 92", "before 20 auto", "after 20 auto"})
      check(initial.contains(label), label);
    for (auto label : {"Item 2/3", "Item 3/3", "Line 2/2   /   free 36   /   auto share 0   /   spacing 28"}) {
      key(117);
      check(paint(panel, 7).contains(label), "F6 item cycle");
    }
    click(screen({318, 170}));
    check(paint(panel, 7, Point{280, 131}).contains("Item 3/3   /   order 2"), "click sorted item");
    key(117);
    check(paint(panel, 7, Point{32, 17}).contains("order -1"), "wrap to first item");
    click(screen({125, 170})); // Distributed space between Assets and Docs.
    const auto gap = paint(panel, 7, {}, Highlight::line);
    check(gap.contains("Line 2/2") && !gap.contains("Item ") && !gap.contains("order "), "line gap selected item");
    key(117);
    check(paint(panel, 7, Point{12, 131}).contains("Item 1/3"), "F6 starts on the selected line");
    click(screen({125, 120})); // Between the two lines.
    const auto between = paint(panel, 8, {}, Highlight::none);
    check(panel.selected() == NodeHandle{first->key, 0} && !between.contains("Line ") && !between.contains("Item "),
          "cross gap must select only the container");
    key(117);
    check(paint(panel, 7, Point{32, 17}).contains("order -1"), "F6 starts on the first line");
    click(screen({20, 46})); // The automatic margin is outside Draft's border.
    check(paint(panel, 7, {}, Highlight::line).contains("Line 1/2"), "margin selected item");
    window.callback(TextInput{.text = "review"});
    const auto selected = panel.selected();
    const auto nested = paint(panel, 2, Point{166, 25});
    check(selected && first->nodes.at(selected->index).key == "review" && nested.contains("flex > review") &&
          nested.contains("Main Y   /   gap 6") && nested.contains("spacing 8"), "key selection");
    key(38);
    check(panel.selected() == NodeHandle{first->key, 0}, "Up");
    click({560, 180});
    check(panel.selected() == selected && paint(panel, 2).contains("Tree"), "tree selection");
    key(38);
    click(screen({200, 82}));
    const auto picked = paint(panel, 2, Point{166, 67});
    check(panel.selected() == selected && picked.contains("Flex bounds") && picked.contains("Item 2/2"), "pick");
    check(session.observer->latest(session.root) == first && !session.observer->latest(session.tool), "feedback");
    check(runtime.try_draw_frame().has_value(), "scene redraw");
    window.request_redraw();
    key(38);
    click(screen({200, 82}));
    check(panel.selected() == selected && paint(panel, 2, Point{166, 67}).contains("Historical frame"), "stale");
    click(screen({200, 63}));
    const auto stale = paint(panel, 2, {}, Highlight::line);
    check(panel.selected() == selected && stale.contains("Historical frame") && !stale.contains("Item "),
          "stale nested spacing selected item");
    key(9);
    if (session.ticket.status() == CaptureStatus::pending) desktop.windows.at(1)->request_redraw();
    window.request_redraw();
    const auto second = session.ticket.frame();
    check(second && second->key.window == session.other && panel.selected() == NodeHandle{second->key, 0},
          "switch target");
    const auto reversed = paint(panel, 7, Point{272, 131});
    check(reversed.contains("Flex B / Reverse") && reversed.contains("Main X reversed") &&
          reversed.contains("Cross Y reversed") && !forwarded, "reversed axes or leaked input");
  });
}

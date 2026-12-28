#include "panel_layout_test_support.hpp"
#include "../../examples/component_lab/progress.hpp"

namespace {
std::string paint(Panel& panel, int expected, float rail = -1) {
  PaintList list;
  panel.paint(list, {840, 588});
  std::string text;
  int outlines = 0, active = 0;
  for (const auto& cmd : list.commands()) {
    if (cmd.kind == PaintCommandKind::text) text += cmd.text.content + '\n';
    const auto& shape = cmd.rounded_rect;
    if (cmd.kind != PaintCommandKind::rounded_rect || !shape.border_color) continue;
    check(cmd.clip_rect && close_to(cmd.clip_rect->origin.x, 24) && close_to(cmd.clip_rect->origin.y, 95.6F) &&
          close_to(cmd.clip_rect->size.width, 488) && close_to(cmd.clip_rect->size.height, 292.8F), "preview clip");
    if (!shape.fill_enabled && shape.border_width == 1) ++outlines;
    if (shape.fill_enabled && shape.border_width == 3) {
      ++active;
      if (rail >= 0)
        check(close_to(shape.rect.origin.x, 24 + rail * 1.22F) && close_to(shape.rect.size.width, 96 * 1.22F),
              "selected rail not mapped to the preview");
    }
  }
  check(outlines == expected && active == 1, "track outlines or active overlay");
  return text;
}
} // namespace

int main() {
  Session session;
  for (bool secondary : {false, true}) {
    const auto view = session.make_scene(secondary);
    const auto* progress = dynamic_cast<const lab::Progress*>(view.get());
    check(progress && progress->percent() == (secondary ? 75 : 25), "default progress changed");
  }
  session.grid_mode = true;
  return run_layout_panel(session, {.max_grid_tracks = 4096},
      [&](WindowRuntime& runtime, Desktop& desktop, Panel& panel, FakeWindow& window, const int& forwarded) {
    const auto key = [&](unsigned code) { window.callback(KeyboardKey{.key_code = code}); };
    const auto click = [&] {
      for (bool down : {true, false})
        window.callback(PointerButton{.button = MouseButton::left, .pressed = down, .position = {268, 242}});
    };
    const auto first = session.ticket.frame();
    check(first && first->grids.size() == 2 && panel.selected() == NodeHandle{first->key, 0}, "root selection");
    const auto initial = paint(panel, 5, 12);
    for (auto label : {"Grid A / LTR", "Column 1/3", "96.00 px", "gap 12", "separation 12",
                       "explicit lines", "[rail]", "[main]"})
      check(initial.contains(label), label);
    for (auto label : {"Column 2/3", "Column 3/3", "Row 1/2", "Row 2/2", "Column 1/3"}) {
      key(117);
      check(paint(panel, 5).contains(label), "F6 track cycle");
    }
    window.callback(TextInput{.text = "nested"});
    const auto selected = panel.selected();
    const auto nested = paint(panel, 4);
    check(selected && first->nodes.at(selected->index).key == "nested" && nested.contains("subgrid lines") &&
          nested.contains("main cards") && nested.contains("grid > nested"), "key selection");
    key(38);
    check(panel.selected() == NodeHandle{first->key, 0}, "Up");
    click();
    check(panel.selected() == selected && paint(panel, 4).contains("Grid bounds"), "click");
    check(session.observer->latest(session.root) == first && !session.observer->latest(session.tool), "feedback");
    check(runtime.try_draw_frame().has_value(), "scene redraw");
    window.request_redraw();
    key(38);
    click();
    check(panel.selected() == selected && paint(panel, 4).contains("Historical frame"), "stale geometry");
    key(9);
    if (session.ticket.status() == CaptureStatus::pending) desktop.windows.at(1)->request_redraw();
    window.request_redraw();
    const auto second = session.ticket.frame();
    check(second && second->key.window == session.other && panel.selected() == NodeHandle{second->key, 0},
          "switch target");
    const auto rtl = paint(panel, 5, 292);
    check(rtl.contains("Grid B / RTL") && rtl.contains("X reversed") && !forwarded, "RTL or leaked input");
  });
}

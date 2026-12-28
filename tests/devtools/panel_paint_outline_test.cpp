#include "panel_layout_test_support.hpp"
#include "../../examples/inspector/paint_outline.hpp"

#include <limits>
#include <string>

namespace {
void projection() {
  const devtools::Preview preview{{{10, 20}, {200, 150}}, {100, 50}};
  PaintSample draw{.kind = PaintCommandKind::solid_rect,
      .clip = Rect{{-10, 6}, {50, 30}},
      .metadata = {.opacity = 0, .transform = {.scale_x = 0, .skew_y = 1, .skew_x = -1,
          .scale_y = 0, .translate_x = 30, .translate_y = 4}},
      .local_bounds = {{2, 3}, {15, 7}}};
  PaintList list;
  paint_outline(list, preview, draw);
  check(list.commands().size() == 1, "one overlay per command");
  const auto& command = list.commands().front();
  const auto& t = command.metadata.transform;
  check(command.kind == PaintCommandKind::rounded_rect && command.metadata.opacity == 1 &&
        t.scale_x == 0 && t.scale_y == 0 && t.skew_x == -2 && t.skew_y == 3 &&
        t.translate_x == 70 && t.translate_y == 32, "rotate then map, not the reverse");
  check(command.clip_rect && command.clip_rect->origin.x == 10 && command.clip_rect->origin.y == 38 &&
        command.clip_rect->size.width == 80 && command.clip_rect->size.height == 90,
        "window clip was transformed twice");
  draw.clip = Rect{{110, 0}, {20, 20}};
  paint_outline(list, preview, draw);
  draw.clip.reset();
  draw.metadata.transform.skew_x = std::numeric_limits<float>::infinity();
  paint_outline(list, preview, draw);
  draw.metadata.transform = {};
  draw.local_bounds.size.width = 0;
  paint_outline(list, preview, draw);
  check(list.commands().size() == 1, "invalid or offscreen geometry");
  list.fill_rect({}, {});
  check(!list.commands().back().clip_rect &&
        list.commands().back().metadata.transform == AffineTransform::identity(), "panel state leaked");
}

void inspect(Panel& panel, float width, bool historical = false) {
  PaintList list;
  panel.paint(list, {840, 588});
  std::string text;
  unsigned outlines = 0;
  for (const auto& cmd : list.commands()) {
    if (cmd.kind == PaintCommandKind::text) text += cmd.text.content;
    if (cmd.kind != PaintCommandKind::rounded_rect || !cmd.clip_rect || !cmd.rounded_rect.border_color) continue;
    const auto& t = cmd.metadata.transform;
    check(close_to(cmd.rounded_rect.rect.size.width, width) && close_to(t.scale_x, 1.22F) &&
          close_to(t.translate_x, 24) && close_to(t.translate_y, 95.6F), "wrong command or ticket");
    ++outlines;
  }
  check(outlines == 1 && text.contains(width == 100 ? "Paint #4" : "Paint #5"), "F6 details mismatch");
  check(text.contains("Historical frame") == historical, "ticket status");
}
} // namespace

int main() {
  projection();
  Session session;
  return run_layout_panel(session, {.max_paint_commands = 32},
      [&](WindowRuntime& runtime, Desktop& desktop, Panel& panel, FakeWindow& window, const int& forwarded) {
    const auto key = [&](unsigned code) { window.callback(KeyboardKey{.key_code = code}); };
    window.callback(TextInput{.text = "demo/bar"});
    inspect(panel, 100);
    key(117);
    inspect(panel, 25);
    check(runtime.try_draw_frame().has_value(), "redraw");
    window.request_redraw();
    inspect(panel, 25, true);
    key(9);
    if (session.ticket.status() == CaptureStatus::pending) desktop.windows.at(1)->request_redraw();
    window.request_redraw();
    inspect(panel, 100);
    key(117);
    inspect(panel, 75);
    check(!forwarded && !session.observer->latest(session.tool), "inspector feedback");
  });
}

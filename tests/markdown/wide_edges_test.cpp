#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;

struct Pane {
  const TextPaint* text = nullptr;
  const TextSelectionPaint* selection = nullptr;
  const TextCaretPaint* caret = nullptr;
};

bool close_to(float a, float b) { return std::abs(a - b) < 0.01F; }

bool geometry(const Pane& pane, std::size_t anchor, std::size_t head, bool active) {
  CHECK(pane.text && pane.selection && bool(pane.caret) == active);
  const auto& text = *pane.text;
  CHECK(text.lines.size() == 1);
  TextModel model{text.content};
  Style style;
  style.font = text.font;
  style.font_size = text.font_size;
  TextInputElement reference(model, style);
  reference.place_layout(text.bounds);
  model.set_selection(anchor, anchor);
  const auto from = reference.caret_rect(text.scale);
  model.set_selection(anchor, head);
  const auto to = reference.caret_rect(text.scale);
  CHECK(from && to);
  const auto& strip = *pane.selection;
  CHECK(strip.range.start == std::min(anchor, head) && strip.range.end == std::max(anchor, head));
  CHECK(!strip.range.collapsed && close_to(strip.rect.origin.y, text.bounds.origin.y));
  CHECK(close_to(strip.rect.origin.x, std::min(from->origin.x, to->origin.x)));
  CHECK(close_to(strip.rect.size.width, std::abs(to->origin.x - from->origin.x)));
  CHECK(close_to(strip.rect.size.height, text.font_size + 4));
  if (active) {
    const auto& caret = *pane.caret;
    CHECK(caret.byte_offset == head && close_to(caret.rect.origin.x, to->origin.x));
    CHECK(close_to(caret.rect.origin.y, to->origin.y) && close_to(caret.rect.size.height, to->size.height));
  }
  return true;
}

bool run() {
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& view = *scene;
  auto& w = view.workspace;
  auto& e = w.editor();
  std::string line;
  for (int i = 0; i < 500; ++i) line += "River 海🌊e\u0301 ";
  CHECK(e.reset(line));
  auto win = app.open_window(WindowOptions{}.size(1120, 680), std::move(scene));
  const auto inspect = [&](std::size_t anchor, std::size_t head, bool full) {
    CHECK(e.select(anchor, head));
    win.draw_frame();
    const auto slice = w.source_window();
    CHECK(slice && slice->begin <= head && head <= slice->end && slice->end <= line.size());
    const auto text = std::string_view(line).substr(slice->begin, slice->end - slice->begin);
    CHECK(!text.empty() && text.size() <= 3840 && slice->line_bytes == line.size());
    const auto a = std::clamp(anchor, slice->begin, slice->end) - slice->begin;
    const auto b = head - slice->begin;
    if (full) CHECK(std::min(a, b) == 0 && std::max(a, b) == text.size());
    else CHECK(std::min(a, b) > 0 && std::max(a, b) < text.size());
    PaintList list;
    list.set_scale(win.scale());
    view.paint(list, win.viewport_size());
    std::array<Pane, 2> panes{};
    for (const auto& cmd : list.commands()) {
      // The text origin can pan far past the left edge of either pane.
      if (!cmd.clip_rect) continue;
      auto& pane = panes[cmd.clip_rect->origin.x > win.viewport_size().width / 2];
      if (cmd.kind == PaintCommandKind::text && cmd.text.content == text) {
        CHECK(!pane.text);
        pane.text = &cmd.text;
      } else if (cmd.kind == PaintCommandKind::text_selection) {
        CHECK(!pane.selection);
        pane.selection = &cmd.text_selection;
      } else if (cmd.kind == PaintCommandKind::text_caret) {
        CHECK(!pane.caret);
        pane.caret = &cmd.text_caret;
      }
    }
    return geometry(panes[0], a, b, !w.preview_active()) && geometry(panes[1], a, b, w.preview_active());
  };
  const auto middle = line.find("海", line.size() / 2);
  const auto right = line.find("River", middle);
  CHECK(inspect(0, line.size(), true) && !w.preview_active());
  CHECK(inspect(line.size(), 0, true));
  CHECK(inspect(middle, right, false));
  win.dispatch_keystroke({.key_code = 117}); // F6
  CHECK(inspect(right, middle, false) && w.preview_active());
  CHECK(inspect(0, line.size(), true));
  win.simulate_resize({1680, 1020}, {1.5F});
  CHECK(inspect(0, line.size(), true) && win.scale().value == 1.5F);
  CHECK(inspect(line.size(), 0, true) && w.preview_active());
  CHECK(inspect(middle, right, false));
  return true;
}
} // namespace

int main() { return run() ? 0 : 1; }

#include "selection_fixture.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <cmath>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace selection_fixture;
  using enum SelectionPhase;
  constexpr KeyboardModifiers ctrl{.control = true}, cmd{.super = true};
  Rig t;
  t.win.dispatch_window_focus(true);
  FrameObserver observer(t.app);
  auto& reader = t.reader;
  const auto& view = t.view;
  const auto description = [&] {
    const auto frame = observer.latest(t.win);
    if (!frame) return std::string{};
    const auto item = std::ranges::find(frame->nodes, "PDF reader", &NodeSample::name);
    return item == frame->nodes.end() ? std::string{} : item->value;
  };
  const auto result = [&] { return reader.status().selection; };
  const auto selected = [&](std::string_view text) {
    const auto s = result();
    return s.enabled && s.phase == ready && s.error.empty() &&
           s.bytes == text.size() && reader.selected_text() == text;
  };
  reader.open("three");
  CHECK(t.update() && !result().enabled && result().phase == idle);
  CHECK(t.app.write_to_clipboard("untouched"));
  t.key('T');
  CHECK(result().enabled && description().ends_with(", select text"));
  CHECK(t.win.dispatch_platform_event(KeyboardKey{.key_code = 'T', .repeated = true}) && result().enabled);
  t.key('C', ctrl);
  CHECK(t.app.read_from_clipboard() == "untouched" && !reader.status().continuous);
  // A point inside the widget but outside the paper has no text target.
  const Point margin{viewport.origin.x + 2, viewport.origin.y + 40};
  t.button(true, margin);
  CHECK(!t.win.input_state().pointer_captured);
  t.button(false, margin);
  CHECK(t.settle() && result().phase == idle && reader.selected_text().empty());

  CHECK(t.drag(t.at(2), t.at(2)) && selected("🌊"));
  CHECK(view.marks.size() == 1 && result().rectangles == 1 && view.marked(t.at(2)));
  t.key('C', ctrl);
  CHECK(t.app.read_from_clipboard() == "🌊" && !reader.status().continuous);
  CHECK(t.drag(t.at(2), t.at(1)) && selected("海🌊"));
  CHECK(description().ends_with(", 7 bytes selected"));
  CHECK(!result().first_page && !result().last_page && result().rectangles == 2);
  CHECK(view.marked(t.at(1)) && view.marked(t.at(2)) && !view.marked(t.at(0)) && !view.marked(t.at(3)));
  t.key('C', cmd);
  CHECK(t.app.read_from_clipboard() == "海🌊");
  CHECK(reader.find(reader.selected_text()) && t.update());
  CHECK(reader.status().search.phase == SearchPhase::match && reader.status().search.byte_offset == 1);
  CHECK(t.drag(t.at(1), t.at(2)) && selected("海🌊"));

  // Existing marks follow raster changes. Then hit the same glyphs using
  // coordinates calculated from the newly painted, rotated page.
  CHECK(reader.zoom_by(1) && t.update());
  for (int angle = 0; angle < 360; angle += 90) {
    if (angle) t.key('R');
    CHECK(t.settle() && reader.status().rotation == angle && reader.status().zoom == 125);
    CHECK(selected("海🌊") && view.marked(t.at(1)) && view.marked(t.at(2)));
    CHECK(t.drag(t.at(0), t.at(0)) && selected("A") && view.marked(t.at(0)));
    CHECK(t.drag(t.at(1), t.at(2)) && selected("海🌊"));
  }
  t.key('0');
  CHECK(t.settle() && reader.status().rotation == 0 && selected("海🌊"));
  CHECK(reader.zoom_by(4) && t.update() && view.marked(t.at(2)));
  // At 200% the bottom of this glyph is outside the viewport.
  const auto paper = reader.status().page_bounds;
  CHECK(paper.origin.y + paper.size.height * 0.77F > viewport.origin.y + viewport.size.height);
  CHECK(view.valid);
  t.key(27);
  CHECK(result().phase == idle && result().enabled && reader.selected_text().empty() && view.marks.empty());
  CHECK(description().ends_with(", select text"));

  // With text mode disabled, a drag at the same zoom still pans the image.
  t.key('T');
  CHECK(!result().enabled);
  CHECK(t.drag({160, 170}, {178, 182}));
  const auto shifted = reader.status().page_bounds.origin;
  CHECK(std::abs(shifted.x - paper.origin.x - 18) < 0.1F && std::abs(shifted.y - paper.origin.y - 12) < 0.1F);
  CHECK(reader.selected_text().empty());

  reader.reset_view();
  reader.set_continuous(true);
  CHECK(reader.zoom_by(-2) && reader.go_to(1) && t.update());
  reader.set_text_selection(true);
  CHECK(t.update() && view.pages.size() == 3);
  const auto start = glyph(view.pages[0], 2), end = glyph(view.pages[2], 1);
  CHECK(contains(viewport, start) && contains(viewport, end));
  constexpr std::string_view whole = "🌊Z\nB湾帆Y\nC岛";
  CHECK(t.drag(start, end) && selected(whole));
  CHECK(result().first_page == 0 && result().last_page == 2 && result().rectangles == 8);
  CHECK(view.marks.size() == 8 && view.marked(start) && view.marked(end) && view.valid);
  for (unsigned i = 0; i < 4; ++i) CHECK(view.marked(t.at(i)));
  CHECK(t.drag(end, start) && selected(whole));
  t.key('C', ctrl);
  CHECK(t.app.read_from_clipboard() == whole && reader.status().continuous);
  CHECK(reader.status().page == 1 && !reader.status().page_offset);
  CHECK(reader.go_to(0) && t.update() && result().phase == idle && view.marks.empty());
  CHECK(t.drag(t.at(1), t.at(1)) && selected("海"));
  CHECK(reader.find("灯") && reader.selected_text().empty() && t.update());
  CHECK(reader.status().search.phase == SearchPhase::match && reader.status().page == 2);
  CHECK(result().phase == idle && !result().rectangles && view.marks.empty() && !t.log->violated);
  return 0;
}

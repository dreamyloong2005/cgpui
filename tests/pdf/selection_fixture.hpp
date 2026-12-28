#pragma once

#include "reader_search_fixture.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace selection_fixture {
using namespace cgpui;
using namespace cgpui::pdf;
using namespace std::chrono_literals;
using search_fixture::Trace;
constexpr Rect viewport{{20, 15}, {300, 320}};
constexpr Rect glyphs[]{{{0.24F, 0.22F}, {0.10F, 0.10F}}, {{0.58F, 0.22F}, {0.14F, 0.10F}},
                        {{0.27F, 0.67F}, {0.12F, 0.10F}}, {{0.55F, 0.67F}, {0.10F, 0.10F}}};

struct Layers final : search_fixture::Provider {
  using Provider::Provider;
  PdfResult<PdfTextLayer> text_layer(std::uint32_t page, std::stop_token stop) override {
    search_fixture::Call call(*trace);
    if (page >= 3) return std::unexpected(PdfError::invalid_page);
    trace->extract(stop); // May complete successfully after cancellation.
    if (path == "locked") return std::unexpected(PdfError::unsupported);
    if (path == "blank") return PdfTextLayer{};
    constexpr std::string_view labels[][4]{{"A", "海", "🌊", "Z"}, {"B", "湾", "帆", "Y"},
                                            {"C", "岛", "灯", "X"}};
    PdfTextLayer result;
    for (unsigned i = 0; i < 4; ++i) {
      const auto begin = result.text.size();
      result.text += labels[page][i];
      result.boxes.push_back({begin, result.text.size(), glyphs[i]});
    }
    return result;
  }
  PdfResult<std::string> text(std::uint32_t page, std::stop_token stop) override {
    const auto layer = text_layer(page, stop);
    if (!layer) return std::unexpected(layer.error());
    return layer->text;
  }
};

inline Point glyph(Rect page, unsigned index, int rotation = 0) {
  const auto [p, size] = glyphs[index];
  float x = p.x + size.width / 2, y = p.y + size.height / 2;
  for (int turn = 0; turn < rotation; turn += 90) {
    std::swap(x, y);
    x = 1 - x;
  }
  return {page.origin.x + x * page.size.width, page.origin.y + y * page.size.height};
}

struct Surface final : View {
  Reader& reader;
  bool hidden = false, first = true, valid = true;
  std::vector<Rect> pages;
  struct Mark { Rect box, clip; };
  std::vector<Mark> marks;
  explicit Surface(Reader& model) : reader(model) {}
  AnyElement render(ViewContext& cx) override {
    WidgetTreeBuilder tree(cx);
    if (hidden) reader.suspend(cx);
    else {
      reader.layout(viewport, cx);
      reader.append_elements(tree, tree.root(), first);
    }
    tree.install(cx);
    first = hidden;
    return {};
  }
  void paint(PaintList& list, Size) override {
    pages.clear();
    marks.clear();
    if (hidden) return;
    const auto begin = list.commands().size();
    reader.paint(list, {});
    for (const auto& cmd : list.commands().subspan(begin)) {
      if (cmd.kind == PaintCommandKind::image) pages.push_back(cmd.image.bounds);
      if (cmd.kind != PaintCommandKind::solid_rect) continue;
      if (!cmd.clip_rect || pages.empty()) { valid = false; continue; }
      const auto [p, size] = *cmd.clip_rect;
      if (p.x < viewport.origin.x || p.y < viewport.origin.y ||
          p.x + size.width > viewport.origin.x + viewport.size.width + 0.01F ||
          p.y + size.height > viewport.origin.y + viewport.size.height + 0.01F) valid = false;
      marks.push_back({cmd.solid_rect.rect, *cmd.clip_rect});
    }
    std::ranges::sort(pages, {}, [](Rect page) { return page.origin.y; });
  }
  bool marked(Point p) const {
    return std::ranges::any_of(marks, [&](Mark m) { return contains(m.clip, p) && contains(m.box, p); });
  }
  EventResult handle_event(const PlatformEvent& e, const ViewContext& cx) override {
    return reader.handle_event(e, cx);
  }
};

struct Rig {
  std::shared_ptr<Trace> log = std::make_shared<Trace>();
  Reader reader{{950}, [t = log] { return std::make_unique<Layers>(t); }};
  TestApp app;
  TestAppWindow win = app.open_window(WindowOptions{}.size(340, 350), std::make_unique<Surface>(reader));
  Surface& view = *win.root_view_as<Surface>();

  bool until(auto check) {
    const auto end = std::chrono::steady_clock::now() + 5s;
    do {
      app.run_until_parked();
      if (check()) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < end);
    return false;
  }
  bool drained() {
    bool clean = false;
    win.window().with_context([&](const auto& cx) { clean = cx.diagnostics_snapshot().task_count == 0; });
    return clean && !log->active;
  }
  bool settle() {
    return until([&] {
      const auto s = reader.status();
      return s.ready && s.selection.phase != SelectionPhase::loading && s.search.phase != SearchPhase::searching &&
             s.images.ready == s.images.visible && !s.images.jobs.active && !s.images.jobs.queued && drained();
    });
  }
  bool update() { win.draw_frame(); return settle(); }
  Point at(unsigned i) const {
    const auto s = reader.status();
    return glyph(s.page_bounds, i, s.rotation);
  }
  void key(unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    win.draw_frame();
  }
  void button(bool down, Point p) { win.dispatch_pointer_button(MouseButton::left, down, p); }
  bool drag(Point from, Point to) {
    button(true, from);
    if (!win.input_state().pointer_captured) return false;
    if (from.x != to.x || from.y != to.y) win.dispatch_pointer_move(to);
    button(false, to);
    return !win.input_state().pointer_captured && settle();
  }
};

} // namespace selection_fixture

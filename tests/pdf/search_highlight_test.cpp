#include "reader_search_fixture.hpp"
#include "cgpui/ui/paint.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace search_fixture;
constexpr Rect viewport{{17, 23}, {240, 260}};
constexpr Rect first{{0.78F, 0.84F}, {0.12F, 0.06F}}, second{{0.79F, 0.78F}, {0.07F, 0.04F}};

struct Geometry final : Provider {
  using Provider::Provider;
  PdfResult<std::vector<Rect>> text_bounds(std::uint32_t page, std::size_t begin, std::size_t end,
                                           std::stop_token) override {
    Call guard(*trace);
    // Page 19 contains "海ababa". These are byte ranges, not glyph indices.
    if (page != 19 || end != begin + 3) trace->violated = true;
    if (begin == 0) return std::vector<Rect>(257, first);
    if (begin == 5) return std::unexpected(PdfError::unsupported);
    if (begin != 3) trace->violated = true;
    return std::vector<Rect>{{}, {{-0.1F, 0}, {0.2F, 0.1F}}, first,
        {{0, 0}, {0.1F, std::numeric_limits<float>::infinity()}},
        {{std::numeric_limits<float>::quiet_NaN(), 0}, {0.1F, 0.2F}},
        {{0, 0.95F}, {0.1F, 0.1F}}, second};
  }
};

struct HighlightView final : View {
  Reader& reader;
  std::vector<Rect> marks;
  unsigned images = 0;
  bool valid = true;
  explicit HighlightView(Reader& r) : reader(r) {}
  AnyElement render(ViewContext& cx) override {
    reader.layout(viewport, cx);
    return {};
  }
  void paint(PaintList& list, Size) override {
    const auto begin = list.commands().size();
    reader.paint(list, {});
    marks.clear();
    images = 0;
    for (const auto& cmd : list.commands().subspan(begin)) {
      if (cmd.kind == PaintCommandKind::image) ++images;
      if (cmd.kind != PaintCommandKind::solid_rect) continue;
      const auto alpha = cmd.solid_rect.color.a;
      const auto [p, size] = cmd.solid_rect.rect;
      if (!images || !cmd.clip_rect || !contains(*cmd.clip_rect, {p.x + size.width / 2, p.y + size.height / 2}) ||
          !(alpha > 0 && alpha < 1)) valid = false;
      marks.push_back({p, size});
    }
  }
};

// Compare normalized centers and extents against the actual page after
// fit, pan and scroll. The first hit starts offscreen at 300% in every turn.
bool placed(Rect painted, Rect page, Rect source, int degrees) {
  auto [w, h] = source.size;
  float x = source.origin.x + w / 2, y = source.origin.y + h / 2;
  for (int angle = 0; angle < degrees; angle += 90) {
    std::swap(x, y);
    x = 1 - x;
    std::swap(w, h);
  }
  const Point center{painted.origin.x + painted.size.width / 2, painted.origin.y + painted.size.height / 2};
  return contains(viewport, center) && std::abs(center.x - page.origin.x - x * page.size.width) < 0.1F &&
         std::abs(center.y - page.origin.y - y * page.size.height) < 0.1F &&
         std::abs(painted.size.width - w * page.size.width) < 0.1F &&
         std::abs(painted.size.height - h * page.size.height) < 0.1F;
}
} // namespace

int main() {
  using enum SearchPhase;
  auto log = std::make_shared<Trace>();
  Reader reader{{910}, [log] { return std::make_unique<Geometry>(log); }};
  TestApp app;
  auto win = app.open_window(WindowOptions{}.size(300, 310), std::make_unique<HighlightView>(reader));
  auto& view = *win.root_view_as<HighlightView>();
  const auto until = [&](auto check) {
    const auto end = std::chrono::steady_clock::now() + 5s;
    do {
      app.run_until_parked();
      if (check()) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < end);
    return false;
  };
  const auto settled = [&] {
    const auto s = reader.status();
    return s.ready && s.search.phase != searching && s.images.ready == s.images.visible &&
           !s.images.jobs.active && !s.images.jobs.queued;
  };
  const auto update = [&] {
    win.draw_frame();
    return until(settled);
  };
  const auto marked = [&] {
    const auto s = reader.status();
    return s.search.phase == match && s.search.byte_offset == 3 && s.page == 19 &&
           s.search.rectangles == 2 && view.valid && view.marks.size() == 2 &&
           placed(view.marks[0], s.page_bounds, first, s.rotation) &&
           placed(view.marks[1], s.page_bounds, second, s.rotation);
  };
  reader.open("long");
  CHECK(update() && view.marks.empty());
  for (const bool flow : {false, true}) {
    reader.set_continuous(flow);
    reader.reset_view();
    CHECK(reader.zoom_by(8));
    for (int degrees = 0; degrees < 360; degrees += 90) {
      if (degrees) reader.rotate();
      CHECK(reader.find("aba") && update() && marked());
      const auto s = reader.status();
      CHECK(s.rotation == degrees && s.zoom == 300 && s.continuous == flow);
      CHECK(s.page_offset >= -0.5 && s.page_offset < 0.5 && s.search.page == s.page && view.images == 1);
      reader.clear_search();
      CHECK(update() && reader.status().search.phase == idle && view.marks.empty());
    }
  }
  reader.reset_view();
  CHECK(reader.zoom_by(-2) && reader.find("aba") && update() && marked());
  CHECK(view.images == 3); // Adjacent slots have no highlights.
  const auto reads = log->reads.load();
  reader.rotate();
  CHECK(reader.zoom_by(10) && update() && marked() && log->reads == reads);
  reader.reset_view();
  CHECK(update() && marked() && log->reads == reads);
  CHECK(reader.find("aba") && update());
  CHECK(reader.status().search.byte_offset == 5 && reader.status().search.phase == match);
  CHECK(!reader.status().search.rectangles && view.marks.empty() && reader.status().search.error.empty());
  CHECK(reader.find("海") && update());
  CHECK(reader.status().search.phase == match && !reader.status().search.rectangles && view.marks.empty());

  CHECK(reader.find("aba") && update() && marked());
  log->arm(1);
  CHECK(reader.find("aba"));
  win.draw_frame();
  CHECK(until([&] { return log->blocked.load(); }));
  CHECK(view.marks.empty() && !reader.status().search.rectangles);
  reader.clear_search();
  log->resume.release();
  CHECK(log->stopped && update() && reader.status().search.phase == idle && view.marks.empty());
  CHECK(reader.find("aba") && update() && marked());
  CHECK(reader.go_to(18) && update() && view.marks.empty() && !reader.status().search.rectangles);
  CHECK(!log->violated);
  return 0;
}

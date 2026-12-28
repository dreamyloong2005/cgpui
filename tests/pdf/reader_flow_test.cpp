#include "cgpui/pdf/reader.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <thread>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::pdf;
using namespace std::chrono_literals;
constexpr std::size_t page_bytes = 16 * 1024 * 1024;
constexpr Rect viewport{{10, 10}, {400, 400}};

struct Mock final : PdfDocumentProvider {
  bool single = false;
  PdfResult<void> open(const std::filesystem::path& path, std::stop_token) override {
    single = path == "single";
    return {};
  }
  std::uint32_t page_count() const override { return single ? 1 : 40; }
  PdfResult<Size> page_size(std::uint32_t page, std::stop_token) override {
    if (page >= page_count()) return std::unexpected(PdfError::invalid_page);
    return page % 2 ? Size{600, 300} : Size{300, 600};
  }
  PdfResult<DecodedImageBitmap> render(std::uint32_t page, std::uint32_t w, std::uint32_t h,
                                      int, std::stop_token) override {
    if (page >= page_count() || !w || !h || w > page_bytes / 4 / h)
      return std::unexpected(PdfError::limit);
    DecodedImageBitmap image{.width = w, .height = h, .stride = 4 * w};
    image.pixels.assign(w * h * 4, static_cast<std::uint8_t>(single ? 200 : page));
    return image;
  }
  PdfResult<std::string> text(std::uint32_t, std::stop_token) override { return std::string{}; }
  PdfResult<std::vector<PdfLink>> links(std::uint32_t, std::stop_token) override { return std::vector<PdfLink>{}; }
};

bool near_value(double a, double b) { return std::abs(a - b) < 0.0001; }

struct Scene final : View {
  Reader reader{{710}, [] { return std::make_unique<Mock>(); }};
  bool first = true, blocked = false, valid = true, anchor_first = false;
  resources::UploadBudget grant{};
  std::map<std::uint64_t, unsigned> tags;
  std::map<unsigned, Rect> painted;
  std::vector<unsigned> uploads;

  AnyElement render(ViewContext& cx) override {
    reader.layout(viewport, cx);
    grant = blocked ? resources::UploadBudget{} : resources::UploadBudget{page_bytes, 8};
    reader.reserve_uploads(grant);
    WidgetTreeBuilder builder(cx);
    reader.append_elements(builder, builder.root(), first);
    builder.install(cx);
    first = false;
    return {};
  }
  void paint(PaintList& list, Size) override {
    reader.paint(list, {});
    painted.clear();
    if (list.image_uploads().size() > 1 || (blocked && !list.image_uploads().empty())) valid = false;
    for (auto id : list.image_invalidations()) tags.erase(id.value);
    for (auto image : list.image_uploads()) {
      uploads.push_back(image->bitmap.pixels.front());
      tags[image->id.value] = uploads.back();
    }
    // Resolve the actual draws against uploaded pixel tags, not page IDs
    // inferred from the anchor or the pool's reusable renderer slots.
    for (const auto& cmd : list.commands()) {
      if (cmd.kind != PaintCommandKind::image) continue;
      const auto tag = tags.find(cmd.image.asset.id.value);
      if (tag == tags.end() || !cmd.clip_rect || cmd.clip_rect->origin.y < 10 ||
          cmd.clip_rect->origin.y + cmd.clip_rect->size.height > 410 ||
          !painted.emplace(tag->second, cmd.image.bounds).second) valid = false;
    }
    const auto s = reader.status();
    if (s.images.visible == 3 && s.images.ready == 1 && s.ready && painted.contains(s.page))
      anchor_first = true;
  }
  bool page(unsigned tag, float y, float width, float height) const {
    const auto it = painted.find(tag);
    if (it == painted.end()) return false;
    const auto [origin, size] = it->second;
    return near_value(origin.x + size.width / 2, 210) && near_value(origin.y + size.height / 2, y) &&
           near_value(size.width, width) && near_value(size.height, height);
  }
  EventResult handle_event(const PlatformEvent& event, const ViewContext& cx) override {
    return reader.handle_event(event, cx);
  }
};
} // namespace

int main() {
  TestApp app;
  auto win = app.open_window(WindowOptions{}.size(420, 420), std::make_unique<Scene>());
  auto& scene = *win.root_view_as<Scene>();
  auto& r = scene.reader;
  const auto settle = [&](std::size_t visible) {
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    do {
      app.drain_task_completions();
      win.draw_frame();
      const auto s = r.status();
      const auto& m = s.images;
      if (!scene.valid || !s.error.empty() || m.entries > 8 || m.peak_resident > 3 * page_bytes ||
          m.jobs.peak_active > 1 || m.jobs.peak_queued > 3 || m.jobs.peak_decoded > page_bytes) return false;
      if (s.ready && !m.jobs.active && !m.jobs.queued && m.ready == m.visible)
        return m.visible == visible && scene.painted.size() == visible && m.uploads == scene.uploads.size();
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < deadline);
    return false;
  };
  const auto key = [&](unsigned code) { win.dispatch_keystroke({.key_code = code}); };
  const auto anchor = [&](unsigned page, double offset = 0) {
    const auto s = r.status();
    return s.page == page && near_value(s.page_offset, offset);
  };
  r.open("mixed");
  CHECK(settle(1) && !r.status().continuous && scene.page(0, 210, 200, 400));
  CHECK(scene.uploads.size() == 1 && !r.scroll_by(206));
  key('C');
  CHECK(settle(1) && r.status().continuous && !r.scroll_by(-1) && anchor(0));
  CHECK(!r.scroll_by(std::numeric_limits<double>::infinity()) && anchor(0));
  win.dispatch_pointer_scroll({0, -1}, {210, 210});
  CHECK(anchor(0, 72.0 / 412) && r.status().zoom == 100);
  CHECK(win.dispatch_platform_event(PointerScrolled{.delta = {0, -134}, .position = {210, 210}, .precise = true}));
  CHECK(settle(2) && anchor(1, -0.5) && scene.page(0, 4, 200, 400) && scene.page(1, 416, 400, 200));
  CHECK(near_value(r.status().page_bounds.origin.y, 316) && scene.uploads.size() == 2);
  const auto cached = r.status().images;
  CHECK(r.scroll_by(206) && settle(1) && anchor(1) && scene.page(1, 210, 400, 200));
  CHECK(r.scroll_by(-206) && settle(2) && anchor(1, -0.5));
  CHECK(scene.uploads.size() == 2 && r.status().images.hits > cached.hits);
  win.dispatch_pointer_button(MouseButton::left, true, {210, 300});
  win.dispatch_pointer_move({210, 45});
  CHECK(win.input_state().pointer_captured && anchor(1, 49.0 / 412));
  key(27);
  CHECK(settle(2) && !win.input_state().pointer_captured && anchor(1, -0.5));
  win.dispatch_pointer_button(MouseButton::left, false, {210, 45});
  key(40);
  CHECK(anchor(1, -0.5 + 48.0 / 412));
  CHECK(r.go_to(1) && settle(1) && anchor(1));

  CHECK(r.go_to(4) && r.zoom_by(-2) && settle(3) && anchor(4) && r.status().zoom == 50);
  CHECK(scene.page(3, -2, 200, 100) && scene.page(4, 210, 100, 200) && scene.page(5, 422, 200, 100));
  // Three cached images need new GPU uploads. A depleted shared budget
  // defers, then the anchor must paint first without a fresh decode.
  const auto before = r.status().images;
  scene.blocked = true;
  r.request_upload();
  win.draw_frame();
  CHECK(scene.grant.deferred == 1 && !r.status().ready && !r.status().images.ready && scene.painted.empty());
  scene.blocked = false;
  scene.anchor_first = false;
  CHECK(settle(3) && scene.anchor_first && scene.uploads.size() == before.uploads + 3);
  CHECK(scene.uploads[before.uploads] == 4);
  CHECK(r.status().images.uploads == before.uploads + 3 && r.status().images.jobs.started == before.jobs.started);
  CHECK(r.status().images.upload_bytes == before.upload_bytes + 3 * 100 * 200 * 4);
  key('R');
  CHECK(settle(3) && scene.page(4, 210, 200, 100) && scene.page(5, 422, 100, 200));
  CHECK(r.scroll_by(1e12) && settle(2) && anchor(39) && !r.scroll_by(10));
  CHECK(r.scroll_by(-1e12) && settle(2) && anchor(0) && !r.scroll_by(-10));
  key(34);
  CHECK(settle(3) && anchor(1));
  r.set_continuous(false);
  CHECK(settle(1) && !r.status().continuous && anchor(1));
  r.set_continuous(true);
  CHECK(settle(3) && r.status().continuous);
  CHECK(r.go_to(35));
  win.draw_frame();
  r.open("single");
  CHECK(settle(1) && !r.status().continuous && r.status().pages == 1 && anchor(0));
  CHECK(r.status().zoom == 100 && !r.status().rotation && scene.page(200, 210, 200, 400));
  return 0;
}

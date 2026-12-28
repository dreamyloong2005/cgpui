#include "reader_search_fixture.hpp"
#include "cgpui/ui/paint.hpp"

#include <array>
#include <iostream>
#include <map>
#include <set>
#include <span>
#include <utility>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace search_fixture;
constexpr std::size_t mib = 1024 * 1024;

struct Book final : Provider {
  using Provider::Provider;
  bool fail_once = true;
  PdfResult<DecodedImageBitmap> render(std::uint32_t page, std::uint32_t w, std::uint32_t h,
                                      int rotation, std::stop_token token) override {
    Call call(*trace);
    // Even at 75% zoom the full-size paper has a 384px edge in this viewport.
    const bool small = w <= 256 && h <= 256;
    if (small) trace->extract(token); // Deliberately return pixels after cancellation.
    if (page >= pages) trace->violated = true;
    if (small && rotation == 90 && page == 1 && std::exchange(fail_once, false))
      return std::unexpected(PdfError::render_failed);
    DecodedImageBitmap image{.width = w, .height = h, .stride = 4 * w};
    const auto tag = page + (small ? 32 : 0) + (path == "long" ? 0 : 128);
    image.pixels.assign(w * h * 4, static_cast<std::uint8_t>(tag));
    return image;
  }
};

struct Shelf final : View {
  Reader& reader;
  bool blocked = false, valid = true;
  resources::UploadBudget grant{};
  std::map<std::uint64_t, unsigned> tags;
  std::vector<unsigned> uploads;
  explicit Shelf(Reader& model) : reader(model) {}

  AnyElement render(ViewContext& cx) override {
    reader.layout({{}, {512, 512}}, cx);
    grant = blocked ? resources::UploadBudget{} : resources::UploadBudget{16 * mib, 8};
    reader.reserve_uploads(grant);
    return {};
  }
  void paint(PaintList& list, Size) override {
    reader.paint(list, {});
    if (list.image_uploads().size() > 1 || (blocked && !list.image_uploads().empty())) valid = false;
    for (auto id : list.image_invalidations()) tags.erase(id.value);
    for (auto image : list.image_uploads()) {
      uploads.push_back(image->bitmap.pixels.front());
      tags[image->id.value] = uploads.back();
    }
    for (const auto& cmd : list.commands()) {
      if (cmd.kind != PaintCommandKind::image) continue;
      const auto tag = tags.find(cmd.image.asset.id.value);
      if (tag == tags.end() || (tag->second & 32)) valid = false;
    }
  }
};
} // namespace

int main() {
  auto log = std::make_shared<Trace>();
  std::atomic<unsigned> opens = 0;
  Reader r{{800}, [&] { ++opens; return std::make_unique<Book>(log); }};
  TestApp app;
  auto win = app.open_window(WindowOptions{}.size(512, 512), std::make_unique<Shelf>(r));
  auto& view = *win.root_view_as<Shelf>();
  // After a single explicit draw, only worker completions or a successful
  // one-slot upload can drive the next frame.
  const auto until = [&](auto check) {
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    do {
      app.run_until_parked();
      if (check()) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < deadline);
    return false;
  };
  const auto settled = [&] {
    const auto s = r.status();
    return s.ready && s.error.empty() && !s.images.jobs.active && !s.images.jobs.queued &&
           s.images.ready == s.images.visible && s.thumbnails.ready == s.thumbnails.count;
  };
  const auto update = [&] { win.draw_frame(); return until(settled); };

  r.open("long");
  CHECK(update() && opens == 1 && log->reads == 0 && !r.thumbnail(0));
  r.set_continuous(true);
  CHECK(r.go_to(10) && r.zoom_by(-1) && r.scroll_by(24));
  const auto anchor = r.status();
  CHECK(anchor.page == 10 && anchor.page_offset > 0 && anchor.zoom == 75);
  const auto unchanged = [&] {
    const auto s = r.status();
    return s.continuous && s.page == anchor.page && s.page_offset == anchor.page_offset && s.zoom == anchor.zoom;
  };
  log->arm(1);
  r.set_thumbnails(8, 99);
  win.draw_frame();
  CHECK(until([&] { return log->blocked && r.status().images.ready == 3; }));
  CHECK(r.status().ready && !r.status().thumbnails.ready && view.uploads.at(1) == 10);
  log->resume.release();
  CHECK(until(settled) && unchanged() && opens == 1 && log->reads == 5);
  const auto active = r.status();
  const auto& strip = active.thumbnails;
  CHECK(strip.first == 8 && strip.count == 5 && strip.ready == 5 && !strip.failures);
  CHECK(strip.entries == 5 && strip.resident == 5 * 192 * 256 * 4);
  CHECK(active.images.entries == 8 && active.images.visible == 8 && active.images.uploads == 9);
  CHECK(!r.thumbnail(7) && !r.thumbnail(13));
  std::array<resources::ImageResidency, 8> resident{};
  CHECK(r.thumbnail_residency(resident) == 5);
  std::set<resources::Key> keys;
  std::size_t bytes = 0;
  for (unsigned i = 0; i < 5; ++i) {
    const auto& entry = resident[i];
    CHECK((entry.key >> 63) == 1 && keys.insert(entry.key).second);
    bytes += entry.bytes;
    const auto tag = view.tags.at(entry.id.value);
    CHECK(tag >= 40 && tag <= 44);
    const auto thumb = r.thumbnail(tag - 32);
    CHECK(thumb && thumb->id == entry.id && thumb->pixel_width == 192 && thumb->pixel_height == 256);
  }
  CHECK(bytes == strip.resident && r.thumbnail_residency(std::span(resident).first(2)) == 2);
  r.set_thumbnails(0, 0);
  CHECK(update() && unchanged() && !r.thumbnail(10) && !r.status().thumbnails.count);
  r.set_thumbnails(8, 5);
  CHECK(update() && unchanged() && log->reads == 5 && r.status().images.uploads == 9);

  // A zero shared grant must not consume an upload or schedule a retry.
  view.blocked = true;
  r.request_upload();
  win.draw_frame();
  const auto denied = r.status().images;
  app.run_until_parked();
  CHECK(view.grant.deferred == 1 && denied.ready == 0 && !r.thumbnail(10));
  CHECK(r.status().images.wakeups == denied.wakeups && view.uploads.size() == 9);
  view.blocked = false;
  CHECK(update() && view.uploads.size() == 17 && view.uploads[9] == 10);
  CHECK(view.uploads[10] < 32 && view.uploads[11] < 32 && view.uploads[12] >= 32);
  CHECK(update() && view.uploads.size() == 17 && r.status().images.jobs.started == denied.jobs.started);
  const auto preview = r.thumbnail(10);
  CHECK(r.zoom_by(1) && update() && preview && r.thumbnail(10) && r.thumbnail(10)->id == preview->id);
  CHECK(log->reads == 5);

  // A newly visible paper displaces even a thumbnail still in range.
  log->arm(1);
  r.set_thumbnails(2, 5);
  win.draw_frame();
  CHECK(until([&] { return log->blocked.load(); }));
  const auto next = view.uploads.size();
  CHECK(r.go_to(17));
  win.draw_frame();
  CHECK(log->stopped);
  log->resume.release();
  CHECK(until(settled) && view.uploads.at(next) == 17 && r.thumbnail(2));

  // Scroll away and replace the book while a noncooperative worker holds
  // page zero. The new book immediately reuses that same thumbnail key.
  log->arm(1);
  r.set_thumbnails(0, 1);
  win.draw_frame();
  CHECK(until([&] { return log->blocked.load(); }));
  const auto stale = r.status().images.jobs.stale_bytes;
  r.set_thumbnails(16, 5);
  win.draw_frame();
  r.open("short");
  win.draw_frame();
  CHECK(log->stopped && !r.thumbnail(0) && !r.status().thumbnails.entries && !r.status().images.resident);
  log->resume.release();
  CHECK(until(settled) && opens == 2 && r.status().images.jobs.stale_bytes > stale);
  r.set_thumbnails(0, 5);
  CHECK(update() && r.status().thumbnails.count == 3 && !r.thumbnail(3));
  for (unsigned page = 0; page < 3; ++page)
    CHECK(r.thumbnail(page) && view.tags.at(r.thumbnail(page)->id.value) == 160 + page);
  // A broken preview must not blank the paper or poison sibling previews.
  r.rotate();
  win.draw_frame();
  CHECK(until([&] { return r.status().thumbnails.failures == 1 && r.status().thumbnails.ready == 2; }));
  CHECK(r.status().ready && r.status().error.empty() && r.thumbnail(0) && !r.thumbnail(1) && r.thumbnail(2));
  CHECK(r.thumbnail(0)->pixel_width == 256 && r.thumbnail(0)->pixel_height == 192);
  const auto reads = log->reads.load();
  r.retry();
  CHECK(update() && r.thumbnail(1) && log->reads == reads + 1 && !r.status().thumbnails.failures);
  const auto totals = r.status().images;
  CHECK(view.valid && totals.failures == 1 && totals.peak_resident <= 48 * mib);
  CHECK(totals.jobs.peak_active == 1 && totals.jobs.peak_queued <= 8 && totals.jobs.peak_decoded <= 16 * mib);
  win.window().with_context([&](const WindowRuntimeContext& cx) { r.suspend(cx); });
  CHECK(!r.thumbnail(0) && !r.status().images.visible && r.status().images.resident == totals.resident);
  auto second = app.open_window(WindowOptions{}.size(512, 512), std::make_unique<Shelf>(r));
  second.draw_frame();
  CHECK(until(settled) && !log->violated && opens == 2 && r.status().images.jobs.started == totals.jobs.started);
  const auto& moved = *second.root_view_as<Shelf>();
  CHECK(moved.valid && moved.uploads.size() == 4 && moved.uploads.front() == 128);
  return 0;
}

#include "cgpui/pdf/reader.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <iostream>
#include <semaphore>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::pdf;
using namespace std::chrono_literals;

struct Log {
  const std::thread::id ui = std::this_thread::get_id();
  std::binary_semaphore opening{0}, opened{0}, rendering{0}, rendered{0};
  std::binary_semaphore prefetch{0}, resume{0};
  std::atomic<unsigned> count = 0;
  std::atomic<bool> violated = false, block = true;
};

struct Mock final : PdfDocumentProvider {
  std::shared_ptr<Log> log;
  std::uint32_t pages = 300;
  explicit Mock(std::shared_ptr<Log> record) : log(std::move(record)) {}
  PdfResult<void> open(const std::filesystem::path& path, std::stop_token token) override {
    if (std::this_thread::get_id() == log->ui) log->violated = true;
    if (path == "bad") return std::unexpected(PdfError::password);
    if (path == "blocked") {
      log->opening.release();
      if (!log->opened.try_acquire_for(5s) || !token.stop_requested()) log->violated = true;
    }
    if (path == "short") pages = 1;
    return {};
  }
  std::uint32_t page_count() const override { return pages; }
  PdfResult<Size> page_size(std::uint32_t page, std::stop_token) override {
    if (page >= pages || std::this_thread::get_id() == log->ui) log->violated = true;
    return page % 2 ? Size{600, 300} : Size{300, 600};
  }
  PdfResult<DecodedImageBitmap> render(std::uint32_t page, std::uint32_t w, std::uint32_t h,
                                      int, std::stop_token token) override {
    if (page >= pages || std::this_thread::get_id() == log->ui || w * h > 4 * 1024 * 1024)
      log->violated = true;
    const auto number = log->count++;
    if (!number && page) log->violated = true;
    if (number == 1 && page == 1) {
      log->prefetch.release();
      if (!log->resume.try_acquire_for(5s) || !token.stop_requested()) log->violated = true;
    }
    if (page == 299 && log->block.exchange(false)) {
      log->rendering.release();
      if (!log->rendered.try_acquire_for(5s) || !token.stop_requested()) log->violated = true;
    }
    DecodedImageBitmap image{.width = w, .height = h, .stride = 4 * w};
    image.pixels.assign(4 * w * h, pages == 1 ? 10 : 20);
    return image;
  }
  PdfResult<std::string> text(std::uint32_t, std::stop_token) override { return std::string{}; }
  PdfResult<std::vector<PdfLink>> links(std::uint32_t, std::stop_token) override { return std::vector<PdfLink>{}; }
};

struct Scene final : View {
  std::shared_ptr<Log> log = std::make_shared<Log>();
  Reader reader{{700}, [record = log] { return std::make_unique<Mock>(record); }};
  Rect area{{10, 10}, {400, 400}};
  int pixel = -1;
  bool first = true;
  AnyElement render(ViewContext& cx) override {
    reader.layout(area, cx);
    WidgetTreeBuilder builder(cx);
    reader.append_elements(builder, builder.root(), first);
    builder.install(cx);
    first = false;
    return {};
  }
  void paint(PaintList& list, Size) override {
    reader.paint(list, {});
    if (!list.image_uploads().empty()) pixel = list.image_uploads().front()->bitmap.pixels.front();
  }
  EventResult handle_event(const PlatformEvent& e, const ViewContext& cx) override {
    return reader.handle_event(e, cx);
  }
};
} // namespace

int main() {
  TestApp app;
  auto window = app.open_window(WindowOptions{}.size(420, 420), std::make_unique<Scene>());
  auto& view = *window.root_view_as<Scene>();
  auto& reader = view.reader;
  auto& log = *view.log;
  const auto settle = [&](bool visible_only = false) {
    const auto until = std::chrono::steady_clock::now() + 5s;
    do {
      app.drain_task_completions();
      window.draw_frame();
      auto s = reader.status();
      if (visible_only && s.ready) return true;
      if (!s.opening && !s.images.jobs.active && !s.images.jobs.queued &&
          (s.ready || !s.error.empty())) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < until);
    return false;
  };
  reader.open("blocked");
  window.draw_frame();
  CHECK(log.opening.try_acquire_for(5s));
  reader.open("bad");
  reader.open("long");
  log.opened.release();
  CHECK(settle(true) && reader.status().pages == 300 && reader.status().generation == 3);
  CHECK(log.prefetch.try_acquire_for(5s));
  CHECK(view.pixel == 20 && log.count == 2 && reader.status().images.uploads == 1);
  CHECK(reader.go_to(2)); // Old prefetch page 1 is still adjacent.
  window.draw_frame();
  CHECK(reader.status().images.jobs.cancelled == 1);
  log.resume.release();
  CHECK(settle() && !log.violated);
  CHECK(!reader.go_to(300) && reader.go_to(299));
  window.draw_frame();
  CHECK(log.rendering.try_acquire_for(5s));
  CHECK(reader.zoom_by(1) && reader.go_to(243));
  window.draw_frame();
  reader.open("short");
  window.draw_frame();
  CHECK(!reader.status().ready && !reader.status().images.resident);
  log.rendered.release();
  CHECK(settle() && reader.status().pages == 1 && view.pixel == 10);
  CHECK(reader.status().images.jobs.stale == 2 && reader.status().images.jobs.stale_bytes > 0);
  reader.open("long");
  CHECK(settle() && reader.status().ready);
  CHECK(reader.status().images.resident == 2 * 200 * 400 * 4);
  CHECK(std::abs(reader.status().page_bounds.size.width - 200) < 0.01F);
  window.dispatch_keystroke({.key_code = 39});
  CHECK(settle() && reader.status().page == 1 && std::abs(reader.status().page_bounds.size.height - 200) < 0.01F);
  CHECK(reader.status().images.hits >= 2);
  reader.rotate();
  CHECK(settle() && std::abs(reader.status().page_bounds.size.width - 200) < 0.01F);
  CHECK(reader.zoom_by(1000) && settle() && reader.status().zoom == 400);
  const auto before = reader.status().images;
  reader.request_upload();
  CHECK(settle() && reader.status().images.uploads == before.uploads + 1);
  CHECK(reader.status().images.jobs.started == before.jobs.started);
  for (unsigned i = 10; i <= 100; i += 10) CHECK(reader.go_to(i) && settle());
  const auto after = reader.status().images;
  CHECK(after.peak_resident <= 48 * 1024 * 1024 && after.evicted && after.entries <= 8);
  CHECK(after.jobs.peak_active == 1 && !log.violated);
  reader.open("bad");
  CHECK(settle() && !reader.status().ready && reader.status().error == "Password required");
  // Opening, rendering and prefetching use two private task groups.
  std::size_t retained = 1;
  window.window().with_context([&](const WindowRuntimeContext& cx) {
    retained = cx.diagnostics_snapshot().task_count;
  });
  CHECK(retained == 0);
  reader.close();
  window.draw_frame();
  CHECK(!reader.status().opening && reader.status().error.empty() && !reader.status().pages);
  return 0;
}

#include "cgpui/pdf/reader.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <atomic>
#include <chrono>
#include <iostream>
#include <semaphore>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::pdf;
using namespace std::chrono_literals;

struct Gate {
  std::binary_semaphore resume{0};
  std::atomic<bool> entered = false, stopped = false, timed_out = false;
  void wait(std::stop_token token) {
    std::stop_callback notify(token, [&] { stopped = true; });
    entered = true;
    timed_out = !resume.try_acquire_for(5s);
  }
};

struct Trace {
  Gate first, second, adjacent, visible;
  std::atomic<unsigned> opens = 0, prefetches = 0, draws = 0;
};

struct Provider final : PdfDocumentProvider {
  std::shared_ptr<Trace> log;
  explicit Provider(std::shared_ptr<Trace> record) : log(std::move(record)) {}
  PdfResult<void> open(const std::filesystem::path&, std::stop_token token) override {
    const auto attempt = ++log->opens;
    if (attempt == 1) log->first.wait(token);
    if (attempt == 2) log->second.wait(token);
    return {}; // Even a late success must not become visible after cancellation.
  }
  std::uint32_t page_count() const override { return 4; }
  PdfResult<Size> page_size(std::uint32_t, std::stop_token) override { return Size{100, 100}; }
  PdfResult<DecodedImageBitmap> render(std::uint32_t page, std::uint32_t w, std::uint32_t h,
                                      int, std::stop_token token) override {
    if (page == 1 && ++log->prefetches == 1) log->adjacent.wait(token);
    if (page == 2 && ++log->draws == 1) log->visible.wait(token);
    DecodedImageBitmap image{.width = w, .height = h, .stride = 4 * w};
    image.pixels.assign(w * h * 4, 128);
    return image;
  }
  PdfResult<std::string> text(std::uint32_t, std::stop_token) override { return std::string{}; }
  PdfResult<std::vector<PdfLink>> links(std::uint32_t, std::stop_token) override { return std::vector<PdfLink>{}; }
};

struct Scene final : View {
  Reader& reader;
  bool hidden = false;
  explicit Scene(Reader& model) : reader(model) {}
  AnyElement render(ViewContext& cx) override {
    if (hidden) reader.suspend(cx);
    else reader.layout({{0, 0}, {200, 200}}, cx);
    WidgetTreeBuilder builder(cx);
    reader.append_elements(builder, builder.root());
    builder.install(cx);
    return {};
  }
  void paint(PaintList& list, Size) override { reader.paint(list, {}); }
  EventResult handle_event(const PlatformEvent& event, const ViewContext& cx) override {
    return reader.handle_event(event, cx);
  }
};
} // namespace

int main() {
  auto log = std::make_shared<Trace>();
  Reader reader{{900}, [log] { return std::make_unique<Provider>(log); }};
  TestApp app;
  const auto attach = [&] {
    return app.open_window(WindowOptions{}.size(200, 200), std::make_unique<Scene>(reader));
  };
  // Pump completions, not frames: success requires the latest owner to be woken.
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
    const auto s = reader.status();
    return s.ready && !s.images.jobs.active && !s.images.jobs.queued;
  };
  auto first = attach();
  reader.open("large.pdf");
  first.draw_frame();
  CHECK(until([&] { return log->first.entered.load(); }));
  first.root_view_as<Scene>()->hidden = true;
  first.draw_frame();
  first.draw_frame();
  CHECK(log->first.stopped && !reader.status().opening);
  log->first.resume.release();
  CHECK(until([&] {
    bool idle = false;
    first.window().with_context([&](const WindowRuntimeContext& cx) {
      idle = cx.diagnostics_snapshot().task_count == 0;
    });
    return idle;
  }));
  CHECK(!reader.status().pages && reader.status().error.empty() && log->opens == 1);

  first.root_view_as<Scene>()->hidden = false;
  first.draw_frame();
  CHECK(until([&] { return log->second.entered.load(); }));
  auto second = attach();
  second.draw_frame();
  // A late hide from the old host cannot cancel the new owner's open.
  first.window().with_context([&](const WindowRuntimeContext& cx) { reader.suspend(cx); });
  CHECK(reader.status().opening && !log->second.stopped);
  (void)first.dispatch_platform_event(WindowCloseRequested{});
  CHECK(!first.active() && reader.status().opening && !log->second.stopped);
  log->second.resume.release();
  CHECK(until([&] { return reader.status().ready && log->adjacent.entered; }));
  const auto before = reader.status().images;
  CHECK(before.resident && before.uploads == 1);
  second.root_view_as<Scene>()->hidden = true;
  second.draw_frame();
  CHECK(log->adjacent.stopped && !reader.status().ready && !reader.status().images.visible);
  log->adjacent.resume.release();
  CHECK(until([&] { return !reader.status().images.jobs.active; }));
  CHECK(reader.status().images.resident == before.resident && log->prefetches == 1);
  second.root_view_as<Scene>()->hidden = false;
  second.draw_frame();
  CHECK(until(settled) && log->prefetches == 2 && reader.status().images.uploads == 1);

  CHECK(reader.go_to(2) && reader.zoom_by(1));
  reader.rotate();
  second.draw_frame();
  CHECK(until([&] { return log->visible.entered.load(); }));
  second.root_view_as<Scene>()->hidden = true;
  second.draw_frame();
  CHECK(log->visible.stopped && !reader.status().images.jobs.queued);
  // Resume in another window before the cancelled raster has finished.
  auto third = attach();
  third.draw_frame();
  second.window().with_context([&](const WindowRuntimeContext& cx) { reader.suspend(cx); });
  CHECK(reader.status().images.visible == 1);
  (void)second.dispatch_platform_event(WindowCloseRequested{});
  log->visible.resume.release();
  CHECK(until(settled));
  const auto s = reader.status();
  CHECK(!second.active() && s.generation == 1 && s.page == 2 && s.pages == 4);
  CHECK(s.zoom == 125 && s.rotation == 90 && s.error.empty() && log->opens == 2);
  CHECK(s.images.jobs.stale == 2 && s.images.jobs.peak_active == 1 && log->draws == 2);
  third.dispatch_pointer_button(MouseButton::left, true, {50, 50});
  CHECK(third.input_state().pointer_captured);
  third.root_view_as<Scene>()->hidden = true;
  third.draw_frame();
  CHECK(!third.input_state().pointer_captured && !third.input_state().keyboard_focus_element_owner);
  CHECK(!reader.status().ready && !reader.status().page_bounds.size.width);
  for (int i = 0; i != 128; ++i) third.draw_frame();
  third.root_view_as<Scene>()->hidden = false;
  third.draw_frame();
  CHECK(until(settled) && reader.status().images.uploads == s.images.uploads + 1);
  CHECK(reader.status().images.jobs.started == s.images.jobs.started && log->draws == 2);
  third.draw_frame();
  CHECK(reader.status().images.uploads == s.images.uploads + 1);
  CHECK(!log->first.timed_out && !log->second.timed_out &&
        !log->visible.timed_out && !log->adjacent.timed_out);
  return 0;
}

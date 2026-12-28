#include "reader_search_fixture.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace search_fixture;

struct Book final : Provider {
  using Provider::Provider;
  using Items = std::vector<PdfBookmark>;
  unsigned attempts = 0;

  PdfResult<Items> outline(std::stop_token stop) override {
    Call call(*trace);
    trace->extract(stop); // Return a successful old result even after cancellation.
    ++attempts;
    if (path == "empty") return Items{};
    if (path == "missing") return Provider::outline(stop);
    if (path == "retry" && attempts == 1) throw std::runtime_error("worker failure");
    if (path == "orphan") return Items{{"X", 1, 0}};
    if (path == "skip") return Items{{"Root", 0, {}}, {"X", 2, 1}};
    if (path == "outside") return Items{{"Valid", 0, 0}, {"X", 1, pages}};
    if (path == "deep") {
      Items items;
      for (unsigned i = 0; i < 33; ++i) items.push_back({"X", i, {}});
      return items;
    }
    if (path == "many") return Items(4097, {"X", 0, 0});
    if (path == "long-title") return Items{{std::string(4094, 'x') + "湾", 0, {}}};
    if (path == "empty-title") return Items{{"", 0, {}}};
    if (path == "newline") return Items{{"First\nSecond", 0, {}}};
    if (path == "invalid") return Items{{"\xed\xa0\x80", 0, {}}};
    if (path == "limit" || path == "over") {
      // All four limits are inclusive. Change only total UTF-8 bytes by one.
      Items items(4096, {std::string(256, 'x'), 0, {}});
      for (unsigned i = 0; i < 32; ++i) items[i].depth = i;
      items[0].title.resize(4096, 'x');
      for (unsigned i = 1; i <= 16; ++i) items[i].title.resize(16);
      if (path == "over") items.back().title += 'x';
      return items;
    }
    return Items{{std::to_string(attempts), 0, {}}, {"海湾", 1, pages - 1}, {"Start", 0, 0}};
  }
};
} // namespace

int main() {
  using namespace search_fixture;
  using enum OutlinePhase;
  auto log = std::make_shared<Trace>();
  Reader r{{960}, [log] { return std::make_unique<Book>(log); }};
  TestApp app;
  auto win = app.open_window(WindowOptions{}.size(180, 200), std::make_unique<Scene>(r));
  auto& scene = *win.root_view_as<Scene>();
  const auto phase = [&] { return r.status().outline.phase; };
  const auto clear = [&] {
    return phase() == idle && r.status().outline.error.empty() && r.bookmarks().empty();
  };
  const auto drained = [&] {
    bool done = false;
    win.window().with_context([&](const auto& cx) { done = cx.diagnostics_snapshot().task_count == 0; });
    return done && !log->active;
  };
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
    return s.ready && s.error.empty() && phase() != loading && !s.images.jobs.active &&
           !s.images.jobs.queued && drained();
  };
  const auto update = [&] { win.draw_frame(); return until(settled); };
  const auto open = [&](const char* file) {
    const auto n = log->reads.load();
    r.open(file);
    return clear() && update() && clear() && log->reads == n;
  };
  const auto hold = [&] {
    log->arm(1);
    if (!r.request_outline()) return false;
    win.draw_frame();
    return until([&] { return log->blocked.load(); }) && !log->stopped &&
           phase() == loading && r.bookmarks().empty();
  };

  CHECK(!r.request_outline() && clear() && open("long") && hold());
  CHECK(r.request_outline() && !log->stopped);
  win.draw_frame();
  r.clear_outline();
  CHECK(log->stopped && clear());
  CHECK(r.request_outline() && phase() == loading);
  win.draw_frame();
  log->resume.release();
  CHECK(until(settled) && phase() == ready && log->reads == 2);
  CHECK(r.bookmarks().size() == 3 && !r.bookmarks()[0].page && r.bookmarks()[0].title == "2");
  CHECK(r.bookmarks()[1].title == "海湾" && r.bookmarks()[1].depth == 1 && r.bookmarks()[1].page == 20);
  CHECK(r.request_outline() && r.go_to(*r.bookmarks()[1].page) && update() && r.status().page == 20);
  CHECK(phase() == ready && log->reads == 2 && r.bookmarks()[2].page == 0);

  r.clear_outline();
  CHECK(clear() && hold());
  scene.hidden = true;
  win.draw_frame();
  CHECK(log->stopped && clear() && !r.status().ready);
  log->resume.release();
  CHECK(until(drained) && clear());
  scene.hidden = false;
  CHECK(update() && r.status().page == 20 && hold());
  const auto in_flight = log->reads.load();
  CHECK(r.go_to(10) && r.request_outline());
  win.draw_frame(); // This raster must share the lane without invalidating the document outline.
  CHECK(!log->stopped && phase() == loading);
  log->resume.release();
  CHECK(until(settled) && r.status().page == 10 && phase() == ready && log->reads == in_flight);
  r.clear_outline();
  CHECK(hold());
  r.open("empty");
  CHECK(log->stopped && clear());
  win.draw_frame();
  log->resume.release();
  CHECK(until(settled) && clear() && r.status().pages == 3);
  CHECK(r.request_outline() && update() && phase() == ready && r.bookmarks().empty());
  const auto reads = log->reads.load();
  CHECK(r.request_outline() && update() && log->reads == reads);

  for (auto file : {"missing", "orphan", "skip", "outside", "deep", "many", "long-title",
                    "empty-title", "newline", "invalid", "over", "retry"}) {
    CHECK(open(file) && r.request_outline() && update());
    if (phase() != error) std::cerr << "unexpected success: " << file << '\n';
    CHECK(phase() == error && !r.status().outline.error.empty() && r.bookmarks().empty());
  }
  CHECK(r.request_outline() && update() && phase() == ready && r.status().outline.error.empty());
  CHECK(r.bookmarks().size() == 3 && r.bookmarks()[0].title == "2");
  CHECK(open("limit") && r.request_outline() && update() && phase() == ready);
  CHECK(r.bookmarks().size() == 4096 && r.bookmarks()[0].title.size() == 4096 &&
        r.bookmarks()[31].depth == 31);
  r.clear_outline();
  CHECK(hold());
  r.close();
  CHECK(log->stopped && clear() && !r.request_outline());
  win.draw_frame();
  log->resume.release();
  CHECK(until(drained) && clear() && !r.status().pages && !log->violated);
  return 0;
}

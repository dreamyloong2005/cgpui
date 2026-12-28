#include "reader_search_fixture.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace search_fixture;
  using enum SearchPhase;
  auto log = std::make_shared<Trace>();
  Reader reader{{900}, [log] { return std::make_unique<Provider>(log); }};
  TestApp app;
  auto window = app.open_window(WindowOptions{}.size(180, 200), std::make_unique<Scene>(reader));
  auto& scene = *window.root_view_as<Scene>();
  const auto search = [&] { return reader.status().search; };
  const auto drained = [&] {
    bool empty = false;
    window.window().with_context([&](const WindowRuntimeContext& cx) {
      empty = cx.diagnostics_snapshot().task_count == 0;
    });
    return empty && !log->active;
  };
  // The reader must wake its owner for every batch. Never draw extra frames
  // here to make a stalled search or an image upload appear to complete.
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
    return s.ready && s.search.phase != searching && s.images.ready == s.images.visible &&
           !s.images.jobs.active && !s.images.jobs.queued && drained();
  };
  const auto update = [&] {
    window.draw_frame();
    return until(settled);
  };
  const auto start = [&](std::string_view query, bool previous = false) {
    if (!reader.find(query, previous) || search().phase != searching) return false;
    window.draw_frame();
    return true;
  };
  const auto hold = [&](std::string_view query, unsigned nth = 1) {
    log->arm(nth);
    return start(query) && until([&] { return log->blocked.load(); }) && !log->stopped;
  };
  const auto found = [&](std::size_t byte) {
    const auto s = reader.status();
    return s.search.phase == match && s.search.page == 19 && s.search.byte_offset == byte &&
           s.page == 19 && s.continuous && !s.page_offset && s.zoom == 50 && s.images.ready == 3;
  };

  CHECK(!reader.find("aba"));
  reader.open("long");
  CHECK(update() && reader.status().pages == 21);
  CHECK(!reader.find("") && !reader.find("one\ntwo") && !reader.find("\xc0\x80"));
  CHECK(!reader.find(std::string(4097, 'x')) && !log->reads && search().phase == idle);
  reader.set_continuous(true);
  CHECK(reader.zoom_by(-2) && reader.scroll_by(20) && update() && reader.status().page_offset > 0);

  // A successful but cancelled extraction cannot override the newer query.
  CHECK(hold("stale"));
  CHECK(start("aba") && log->stopped && search().phase == searching);
  log->resume.release();
  CHECK(until(settled) && found(3) && search().scanned == 20);
  CHECK(hold("aba"));
  CHECK(start("aba") && !log->stopped); // coalesce while retaining the previous match
  log->resume.release();
  CHECK(until(settled) && found(5) && search().scanned == 1);
  CHECK(start("aba") && until(settled) && found(3) && search().scanned == 21);
  CHECK(start("aba", true) && until(settled) && found(5) && search().scanned == 21);
  CHECK(reader.go_to(3) && search().phase == idle && update());

  // Hold the first extraction in batch two. Only completed batches count.
  const auto reads = log->reads.load();
  CHECK(hold("absent", 9) && search().phase == searching && search().scanned == 8);
  log->resume.release();
  CHECK(until(settled) && search().phase == not_found && search().scanned == 21);
  CHECK(log->reads == reads + 21 && reader.status().page == 3);

  CHECK(hold("stale"));
  reader.clear_search();
  CHECK(log->stopped && search().phase == idle);
  log->resume.release();
  CHECK(until(drained) && search().phase == idle && reader.status().page == 3);
  CHECK(hold("stale"));
  CHECK(reader.go_to(10) && log->stopped && search().phase == idle);
  window.draw_frame(); // A new raster is needed while the text worker is blocked.
  log->resume.release();
  CHECK(until(settled) && reader.status().page == 10 && search().phase == idle);

  CHECK(hold("stale"));
  scene.hidden = true;
  window.draw_frame();
  CHECK(log->stopped && search().phase == idle && !reader.status().ready);
  log->resume.release();
  CHECK(until(drained) && search().phase == idle);
  scene.hidden = false;
  CHECK(update() && reader.status().page == 10);

  CHECK(hold("stale"));
  reader.open("blank");
  CHECK(log->stopped && search().phase == idle);
  window.draw_frame();
  log->resume.release();
  CHECK(until(settled) && reader.status().pages == 3 && !reader.status().page && search().phase == idle);
  CHECK(start("stale") && until(settled) && search().phase == no_text && search().scanned == 3);
  reader.open("broken");
  CHECK(update() && search().phase == idle);
  CHECK(start("absent") && until(settled) && search().phase == error && !search().error.empty());
  CHECK(reader.status().error.empty() && !reader.status().page && reader.status().ready);
  CHECK(reader.go_to(2) && update() && search().phase == idle && search().error.empty());
  CHECK(hold("stale"));
  reader.close();
  CHECK(log->stopped && search().phase == idle && !reader.status().pages);
  window.draw_frame();
  log->resume.release();
  CHECK(until(drained) && !reader.status().pages && !reader.find("stale") && !log->violated);
  return 0;
}

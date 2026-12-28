#include "cgpui/resources/images.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::resources;
using namespace std::chrono_literals;

struct EmptyView final : View {
  void paint(PaintList&, Size) override {}
};

void update(ImagePool& pool, const TestAppWindow& window, std::uint8_t pixel) {
  window.window().with_context([&](const WindowRuntimeContext& cx) {
    constexpr Demand tile{1, Priority::visible, 8, 16};
    if (!pixel) return pool.update(cx, {}, {});
    pool.update(cx, {&tile, 1}, [pixel](Key, std::stop_token) -> ImageResult {
      DecodedImageBitmap image{.width = 2, .height = 2, .stride = 8};
      image.pixels.assign(16, pixel);
      return image;
    });
  });
}

bool loaded(const TestApp& app, ImagePool& pool, std::uint8_t pixel) {
  const auto until = std::chrono::steady_clock::now() + 5s;
  while (pool.stats().jobs.active || pool.stats().jobs.queued) {
    if (std::chrono::steady_clock::now() >= until) return false;
    app.drain_task_completions();
    std::this_thread::sleep_for(1ms);
  }
  app.run_until_parked();
  PaintList list;
  pool.flush(list);
  const auto uploads = list.image_uploads();
  return uploads.size() == 1 && uploads.front()->bitmap.pixels.front() == pixel &&
         list.image_invalidations().size() == 1 && pool.find(1) && pool.settled();
}

// Check timer cancellation independently of whether a callback requested a frame.
int last_timer(const TestAppWindow& window) {
  int sequence = 0;
  window.window().with_context([&](const WindowRuntimeContext& cx) {
    for (const auto& event : cx.platform_diagnostics())
      if (event.operation == "timer-fired") sequence = event.sequence;
  });
  return sequence;
}
} // namespace

int main() {
  constexpr std::uint64_t maximum = 2'592'000'000;
  for (auto lifetime : {maximum + 1, std::numeric_limits<std::uint64_t>::max()}) {
    try {
      ImagePool invalid({1}, {.cache_lifetime_ms = lifetime});
      CHECK(false);
    } catch (const std::invalid_argument&) {}
  }

  // Destruction order matters: the last armed pool outlives its runtime.
  ImagePool survivor({700}, {.cache_lifetime_ms = maximum});
  TestApp app;
  const auto a = app.open_window(WindowOptions{}, std::make_unique<EmptyView>());
  const auto b = app.open_window(WindowOptions{}, std::make_unique<EmptyView>());
  const auto frames = [&] { return b.render_snapshot().present_count; };
  {
    ImagePool permanent({100});
    update(permanent, b, 10);
    CHECK(loaded(app, permanent, 10));
    const auto before = frames();
    app.advance_time_until_parked(maximum + 1);
    update(permanent, b, 11);
    CHECK(!last_timer(b) && frames() == before && permanent.find(1) && permanent.stats().jobs.started == 1);
  }

  ImagePool pool({400}, {.slots = 1, .cache_lifetime_ms = 10});
  update(pool, a, 0);
  app.advance_time_until_parked(3); // Empty demand must not start the clock.
  update(pool, a, 20);
  CHECK(loaded(app, pool, 20));
  app.advance_time_until_parked(5);
  update(pool, a, 0);
  update(pool, b, 21); // Hit after suspension, but upload to a different renderer.
  CHECK(loaded(app, pool, 20) && pool.stats().hits == 1 && pool.stats().jobs.started == 1);
  CHECK(a.dispatch_platform_event(WindowCloseRequested{}) && !a.active());
  for (int i = 0; i < 8; ++i) update(pool, b, 21);
  const auto before = frames();
  app.advance_time_until_parked(4);
  CHECK(!last_timer(b) && frames() == before);
  app.advance_time_until_parked(1);
  const auto expiry = last_timer(b);
  CHECK(expiry && frames() == before + 1 && pool.stats().resident == 16);
  app.advance_time_until_parked(30);
  CHECK(last_timer(b) == expiry && frames() == before + 1 && pool.stats().jobs.started == 1);

  // Expiry wakes once. Only the next layout may retire borrowed bytes.
  update(pool, b, 22);
  CHECK(!pool.find(1) && !pool.stats().resident && pool.stats().jobs.started == 2);
  {
    PaintList retired;
    pool.flush(retired);
    CHECK(retired.image_uploads().empty() && retired.image_invalidations().size() == 1);
    CHECK(retired.image_invalidations().front().value == 400);
  }
  CHECK(loaded(app, pool, 22));
  update(pool, b, 0);
  const auto hidden = frames();
  app.advance_time_until_parked(10);
  CHECK(frames() == hidden && pool.stats().jobs.started == 2);
  update(pool, b, 23);
  CHECK(loaded(app, pool, 23) && pool.stats().jobs.started == 3);

  // A reset starts a fresh interval, without a callback at the old deadline.
  app.advance_time_until_parked(4);
  pool.reset();
  update(pool, b, 24);
  CHECK(loaded(app, pool, 24));
  const auto restarted = frames();
  const auto previous = last_timer(b);
  app.advance_time_until_parked(6);
  CHECK(last_timer(b) == previous && frames() == restarted);
  app.advance_time_until_parked(4);
  CHECK(last_timer(b) > previous && frames() == restarted + 1);
  {
    ImagePool transient({600}, {.cache_lifetime_ms = 1});
    update(transient, b, 30);
    CHECK(loaded(app, transient, 30));
  }
  const auto destroyed = frames();
  const auto fired = last_timer(b);
  app.advance_time_until_parked(1);
  CHECK(last_timer(b) == fired && frames() == destroyed);
  update(survivor, b, 40);
  CHECK(loaded(app, survivor, 40));
  return 0;
}

#include "cgpui/resources/images.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <initializer_list>
#include <iostream>
#include <semaphore>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::resources;
using namespace std::chrono_literals;

struct EmptyView final : View {
  void paint(PaintList&, Size) override {}
};

struct Source {
  std::binary_semaphore started{0}, release{0};
  std::stop_token token;
  ImageResult load(Key key, std::stop_token stop) {
    if (key != 2) {
      token = stop;
      started.release();
      if (!release.try_acquire_for(5s)) return std::unexpected("timeout");
    }
    DecodedImageBitmap image{2, 2, 8};
    image.pixels.assign(16, static_cast<std::uint8_t>(key));
    return image;
  }
};
} // namespace

int main() {
  TestApp app;
  const auto a = app.open_window(WindowOptions{}, std::make_unique<EmptyView>());
  const auto b = app.open_window(WindowOptions{}, std::make_unique<EmptyView>());
  const auto c = app.open_window(WindowOptions{}, std::make_unique<EmptyView>());
  auto source = std::make_shared<Source>();
  ImagePool pool({700}, {.jobs = {.workers = 1}, .slots = 2, .uploads_per_frame = 1});
  const auto update = [&](const TestAppWindow& w, std::initializer_list<Demand> plan) {
    w.window().with_context([&](const WindowRuntimeContext& cx) {
      if (!plan.size()) pool.update(cx, {}, {});
      else pool.update(cx, {plan.begin(), plan.size()}, [source](Key key, std::stop_token stop) {
        return source->load(key, stop);
      });
    });
  };
  // Drain tickets, deliberately leaving the coalesced redraw deferred.
  const auto drain = [&] {
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    do {
      app.drain_task_completions();
      const auto jobs = pool.stats().jobs;
      if (!jobs.active && !jobs.queued) return !jobs.read_bytes && !jobs.decoded_bytes;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < deadline);
    return false;
  };
  const auto flush = [&](Key key, std::size_t invalidations) {
    PaintList list;
    pool.flush(list);
    if (list.image_invalidations().size() != invalidations) return false;
    const auto uploads = list.image_uploads();
    if (!key) return uploads.empty();
    return uploads.size() == 1 && uploads[0]->bitmap.pixels.front() == key;
  };
  constexpr Demand x{1, Priority::visible, 8, 16}, y{2, Priority::visible, 8, 16};
  constexpr Demand z{3, Priority::visible, 8, 16};

  // A closes while x is running and y is still queued. Neither should
  // restart. Move again after completion but before the deferred redraw.
  update(a, {x, y});
  CHECK(source->started.try_acquire_for(5s));
  update(b, {x, y});
  CHECK(a.dispatch_platform_event(WindowCloseRequested{}) && !a.active());
  CHECK(!source->token.stop_requested() && pool.stats().jobs.queued == 1);
  source->release.release();
  CHECK(drain() && pool.stats().jobs.started == 2 && !pool.stats().jobs.cancelled);
  update(c, {x, y});
  app.run_until_parked();
  // A presentation retry can repeat layout without ever entering paint.
  // Both images are resident, but there is room for just one per flush.
  // Processing deferred work between attempts must not feed a redraw loop.
  for (int i = 0; i != 32; ++i) {
    update(c, {x, y});
    app.run_until_parked();
  }
  if (pool.stats().wakeups != 1) std::cerr << "wakes before paint: " << pool.stats().wakeups << '\n';
  CHECK(pool.stats().wakeups == 1 && pool.stats().uploads == 0);
  UploadBudget denied{16, 0};
  pool.reserve_uploads(denied);
  CHECK(denied.deferred == 1 && flush(0, 0));
  app.run_until_parked(); // The host, not the pool, retries shared-budget contention.
  CHECK(pool.stats().wakeups == 1 && pool.stats().uploads == 0);
  update(c, {x, y});
  CHECK(c.render_snapshot().present_count == 1 && !b.render_snapshot().present_count);
  CHECK(pool.stats().wakeups == 1 && flush(1, 1) && !pool.settled());
  app.run_until_parked();
  CHECK(pool.stats().wakeups == 2 && c.render_snapshot().present_count == 2);
  update(c, {x, y});
  CHECK(flush(2, 1) && pool.settled());

  // B must re-upload even with an identical plan. Its upload-limit wake
  // follows the owner back to C, which also retires its now-hidden y.
  update(b, {x, y});
  CHECK(!pool.find(1) && !pool.find(2) && flush(1, 1));
  update(c, {x});
  app.run_until_parked();
  CHECK(c.render_snapshot().present_count == 3 && !b.render_snapshot().present_count);
  CHECK(!pool.find(1) && flush(1, 2) && pool.settled() && pool.stats().jobs.started == 2);
  update(b, {});
  CHECK(flush(0, 1) && !pool.find(1) && pool.stats().resident == 32);

  // Empty demand transfers ownership too. A late cancelled provider must
  // free its reservation and notify the new owner that work has drained.
  update(b, {z});
  CHECK(source->started.try_acquire_for(5s));
  update(c, {});
  CHECK(source->token.stop_requested() && b.dispatch_platform_event(WindowCloseRequested{}));
  source->release.release();
  CHECK(drain() && pool.settled() && pool.stats().jobs.stale_bytes == 16);
  app.run_until_parked();
  CHECK(c.render_snapshot().present_count == 4 && !pool.find(3));
  std::size_t retained = 1;
  c.window().with_context([&](const WindowRuntimeContext& cx) {
    retained = cx.diagnostics_snapshot().task_count;
  });
  CHECK(!retained);
  return 0;
}

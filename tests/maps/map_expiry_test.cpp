#include "cgpui/maps/map.hpp"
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
using namespace std::chrono_literals;

struct EmptyView final : View {
  void paint(PaintList&, Size) override {}
};

struct Survey final : maps::TileSource {
  mutable std::binary_semaphore started{0}, release{0};
  mutable std::atomic<bool> hold{false};
  mutable std::stop_token token;
  std::atomic<int> version{1};

  std::string attribution() const override { return "Changing survey"; }
  maps::TilePolicy policy() const override { return {1, false}; }
  resources::ImageResult load(maps::TileId, std::stop_token stop) const override {
    const int value = version.load();
    if (hold.exchange(false)) {
      token = stop;
      started.release();
      // Deliberately ignore the stop request and return valid old pixels.
      if (!release.try_acquire_for(5s)) return std::unexpected("timeout");
    }
    if (value == 3) return std::unexpected("survey unavailable");
    DecodedImageBitmap tile{256, 256, 1024};
    tile.pixels.assign(256 * 256 * 4, static_cast<std::uint8_t>(value));
    return tile;
  }
};
} // namespace

int main() {
  TestApp app;
  const auto window = app.open_window(WindowOptions{}.size(240, 180), std::make_unique<EmptyView>());
  const auto source = std::make_shared<Survey>();
  maps::Map map({500}, source, {.jobs = {.workers = 1}, .cache_lifetime_ms = 5000});
  const auto layout = [&] {
    bool ready = false;
    window.window().with_context([&](const WindowRuntimeContext& cx) {
      ready = map.layout({{}, cx.viewport_size}, cx);
    });
    return ready;
  };
  const auto idle = [&] {
    const auto until = std::chrono::steady_clock::now() + 5s;
    do {
      app.drain_task_completions();
      const auto jobs = map.stats().jobs;
      if (!jobs.active && !jobs.queued) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < until);
    return false;
  };
  const auto paint = [&](int expected) {
    PaintList list;
    map.paint(list, {});
    const auto uploads = list.image_uploads();
    if (!expected) return uploads.empty();
    if (uploads.empty()) return false;
    for (const auto* asset : uploads)
      if (asset->bitmap.pixels.empty() || asset->bitmap.pixels.front() != expected) return false;
    return true;
  };

  // Populate Z0, then zoom while Z1 stalls. The uploaded parent is a
  // legitimate fallback only for the remainder of this snapshot.
  CHECK(layout() && idle() && paint(1) && map.visible_ready());
  app.advance_time(999);
  source->hold = true;
  CHECK(map.camera().set({0, 0}, 1) && layout() && source->started.try_acquire_for(5s));
  CHECK(paint(0) && map.last_tile_draws().fallback && !source->token.stop_requested());
  source->version = 2;
  app.advance_time(1);
  CHECK(source->token.stop_requested() && layout() && paint(0));
  CHECK(!map.visible_ready() && !map.last_tile_draws().exact && !map.last_tile_draws().fallback);
  const auto pending = map.stats().jobs;
  CHECK(pending.cancelled == 1 && pending.active == 1 && pending.queued == 4);
  CHECK(pending.read_bytes == 1 << 20 && pending.decoded_bytes == 256 * 256 * 4);
  source->release.release();
  CHECK(idle() && paint(2) && map.visible_ready() && !map.last_tile_draws().fallback);
  const auto done = map.stats().jobs;
  CHECK(done.stale == 1 && done.stale_bytes == 256 * 256 * 4 && done.peak_active == 1);

  // Retry errors only once per new snapshot; jumping many periods ahead
  // must not create a catch-up loop or revalidate old child fallbacks.
  source->version = 3;
  app.advance_time(60000);
  CHECK(map.camera().set({0, 0}, 0) && layout() && idle() && paint(0));
  CHECK(map.visible_error() == "survey unavailable" && !map.last_tile_draws().fallback);
  const auto count = map.stats().jobs.started;
  CHECK(count == done.started + 1);
  source->version = 4;
  app.advance_time(999);
  CHECK(layout() && paint(0) && map.stats().jobs.started == count);
  app.advance_time(1);
  CHECK(layout() && idle() && paint(4) && map.visible_ready() && map.visible_error().empty());
  CHECK(map.stats().jobs.started == count + 1 && map.attribution() == "Changing survey");
  CHECK(map.camera().set({12, 35}, 5) && layout() && idle() && paint(4));
  CHECK(map.stats().jobs.started == count + 1 + map.stats().visible); // no implicit neighbour fetch
  // Panning another tile into view is not permission to retry a failed
  // request that is still on screen. Explicit retry may lift that failure.
  app.advance_time(1000);
  source->version = 3;
  CHECK(map.camera().set({157.5, 74.01954}, 3) && layout() && idle() && paint(0));
  CHECK(map.stats().visible == 1 && !map.visible_error().empty());
  const auto failed = map.stats().jobs.started;
  source->version = 4;
  CHECK(map.camera().set({180, 74.01954}, 3) && layout() && idle() && paint(4));
  CHECK(map.stats().visible == 2 && !map.visible_error().empty() && map.stats().jobs.started == failed + 1);
  map.retry();
  CHECK(layout() && idle() && paint(4) && map.visible_ready() && map.stats().jobs.started == failed + 2);

  resources::ImageLimits fast{.cache_lifetime_ms = 500};
  maps::Map second({900}, source, fast);
  const auto redraw = [&] {
    window.window().with_context([&](const WindowRuntimeContext& cx) {
      (void)second.layout({{}, cx.viewport_size}, cx);
    });
  };
  redraw();
  app.advance_time(499);
  redraw();
  CHECK(second.stats().jobs.started == 1);
  app.advance_time(1);
  redraw();
  CHECK(second.stats().jobs.started == 2); // app may shorten the source lifetime
  return 0;
}

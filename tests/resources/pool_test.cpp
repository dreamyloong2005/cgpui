#include "cgpui/resources/images.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <initializer_list>
#include <iostream>
#include <semaphore>
#include <thread>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::resources;
using namespace std::chrono_literals;

struct EmptyView final : View {
  void paint(PaintList&, Size) override {}
};

DecodedImageBitmap tile(Key key) {
  DecodedImageBitmap image{.width = 2, .height = 2, .stride = 8};
  image.pixels.assign(16, static_cast<std::uint8_t>(key));
  return image;
}

ImageResult load(Key key, std::stop_token) { return tile(key); }

struct Gate {
  std::binary_semaphore started{0}, release{0};
  std::stop_token token;
};
} // namespace

int main() {
  using enum Priority;
  TestApp app;
  auto window = app.open_window(WindowOptions{}, std::make_unique<EmptyView>());
  ImagePool pool({700}, {.jobs = {.workers = 1, .queued = 8, .read_bytes = 8, .decoded_bytes = 32},
                         .cache_bytes = 32, .slots = 2, .upload_bytes = 16, .uploads_per_frame = 1});
  const auto update = [&](std::initializer_list<Demand> demand, Loader loader = load) {
    window.window().with_context([&](const WindowRuntimeContext& cx) {
      pool.update(cx, {demand.begin(), demand.size()}, std::move(loader));
    });
  };
  const auto idle = [&] {
    const auto until = std::chrono::steady_clock::now() + 5s;
    do {
      app.drain_task_completions();
      window.draw_frame();
      const auto jobs = pool.stats().jobs;
      if (!jobs.active && !jobs.queued) {
        // This window has no other tasks. Even stale and rejected images
        // must release their private task records when the queue drains.
        std::size_t retained = 1;
        window.window().with_context([&](const WindowRuntimeContext& cx) {
          retained = cx.diagnostics_snapshot().task_count;
        });
        return retained == 0;
      }
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < until);
    return false;
  };
  // Inspect borrowed uploads only within the flush; no PaintList crosses
  // a cache mutation. Return the key encoded in the raster by our loader.
  const auto flush = [&]() -> int {
    PaintList list;
    pool.flush(list);
    const auto uploads = list.image_uploads();
    if (uploads.empty()) return 0;
    if (uploads.size() != 1 || list.image_invalidations().empty()) return -1;
    const auto& image = *uploads.front();
    if (image.id.value < 700 || image.id.value >= 702 || image.bitmap.pixels.size() != 16) return -1;
    return image.bitmap.pixels.front();
  };
  constexpr Demand a{1, visible, 8, 16}, b{2, visible, 8, 16}, c{3, visible, 8, 16};
  constexpr Demand near{2, adjacent, 8, 16}, far{3, background, 8, 16};

  // Keep a deliberately uncooperative old loader alive across a reset.
  // A new generation may reuse its key, but not its reservation or pixels.
  auto gate = std::make_shared<Gate>();
  update({a}, [gate](Key, std::stop_token stop) -> ImageResult {
    gate->token = stop;
    gate->started.release();
    if (!gate->release.try_acquire_for(5s)) return std::unexpected("timeout");
    return tile(99);
  });
  CHECK(gate->started.try_acquire_for(5s) && !gate->token.stop_requested());
  pool.reset();
  update({a});
  auto jobs = pool.stats().jobs;
  CHECK(gate->token.stop_requested() && jobs.active == 1 && jobs.queued == 1 && jobs.cancelled == 1);
  CHECK(jobs.read_bytes == 8 && jobs.decoded_bytes == 16 && !pool.settled() && !flush());
  gate->release.release();
  CHECK(idle() && !pool.find(1) && !pool.settled() && flush() == 1 && pool.settled());
  jobs = pool.stats().jobs;
  CHECK(jobs.stale == 1 && jobs.stale_bytes == 16 && jobs.peak_active == 1);
  CHECK(jobs.peak_read == 8 && jobs.peak_decoded == 16 && !jobs.read_bytes && !jobs.decoded_bytes);

  // First protect the visible raster; prefetch only the nearest neighbor.
  update({far, near, a, a});
  CHECK(idle() && pool.settled() && pool.find(1) && !pool.find(2) && !flush());
  CHECK(pool.stats().entries == 2 && pool.stats().resident == 32 && pool.stats().dropped == 1);
  const auto started = pool.stats().jobs.started;
  update({a, b});
  CHECK(flush() == 2 && pool.settled() && pool.stats().jobs.started == started);
  update({});
  CHECK(pool.settled() && pool.stats().resident == 32 && pool.stats().visible == 0);
  pool.request_upload();
  CHECK(!pool.find(1) && !pool.find(2) && !flush());
  update({a, b});
  CHECK(flush() == 1 && !pool.settled() && flush() == 2 && pool.settled() && !flush());
  CHECK(pool.stats().uploads == 4 && pool.stats().upload_bytes == 64 && pool.stats().jobs.started == started);

  // A lower-priority, already resident key must not prevent admission
  // of an earlier visible key or count as both ready and failed.
  update({c, a, b});
  CHECK(idle() && flush() == 3 && pool.find(3) && pool.find(1) && !pool.find(2));
  CHECK(!pool.error(2).empty() && pool.settled() && pool.stats().peak_resident == 32);
  pool.reset();
  CHECK(pool.settled() && !pool.stats().entries && !pool.stats().resident && pool.error(2).empty());
  PaintList retired;
  pool.flush(retired);
  CHECK(retired.image_invalidations().size() == 2 && retired.image_uploads().empty());
  retired.clear();
  pool.flush(retired);
  CHECK(retired.image_invalidations().empty());

  const auto before = pool.stats().jobs.started;
  update({{4, visible, 9, 16}, {5, visible, 1, 17}, {6, visible, 1, 0}});
  CHECK(pool.settled() && pool.stats().jobs.started == before && !pool.error(4).empty());
  CHECK(!pool.error(5).empty() && !pool.error(6).empty());
  update({a, b}, [](Key key, std::stop_token) -> ImageResult {
    if (key == 1) return std::unexpected("offline");
    auto image = tile(key);
    image.pixels.resize(17);
    return image;
  });
  CHECK(idle() && pool.settled() && pool.error(1) == "offline" && !pool.error(2).empty());
  CHECK(pool.stats().jobs.rejected == 1 && !pool.stats().resident && !flush());
  update({a, b});
  CHECK(pool.stats().jobs.started == before + 2 && pool.error(1) == "offline");
  pool.retry();
  update({a, b});
  CHECK(idle() && flush() == 1 && flush() == 2 && pool.settled());
  CHECK(pool.error(1).empty() && pool.error(2).empty() && pool.stats().jobs.started == before + 4);
  pool.reset();
  update({a}, [](Key key, std::stop_token) -> ImageResult {
    auto image = tile(key);
    image.pixels.reserve(256);
    return image;
  });
  CHECK(idle() && pool.settled() && !pool.error(1).empty());
  CHECK(!pool.stats().resident && !pool.find(1) && !flush());
  return 0;
}

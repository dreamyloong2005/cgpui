#include "pressure.hpp"
#include "../scene3d/process_sample.hpp"
#include "cgpui/maps/map.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <iostream>
#include <thread>

namespace lab::maps {
namespace {
using namespace cgpui;
using namespace cgpui::maps;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
constexpr std::size_t bytes = 256 * 256 * 4, slots = 32;
constexpr unsigned steps = 16;
constexpr resources::ImageLimits limits{
    .cache_bytes = slots * bytes, .slots = slots, .upload_bytes = 2 * bytes, .uploads_per_frame = 2};

struct Root final : View {
  void paint(PaintList&, Size) override {}
};

struct Source final : TileSource {
  std::string attribution() const override { return "Synthetic pressure survey"; }
  resources::ImageResult load(TileId id, std::stop_token stop) const override {
    if (stop.stop_requested()) return std::unexpected("Cancelled");
    if (id.z != 10 || !id.valid()) return std::unexpected("Bad demand");
    DecodedImageBitmap tile{256, 256, 1024};
    tile.pixels.assign(bytes, static_cast<std::uint8_t>(id.x + id.y));
    return tile;
  }
};

bool until(auto ready) {
  const auto deadline = Clock::now() + 5s;
  do {
    if (ready()) return true;
    std::this_thread::yield();
  } while (Clock::now() < deadline);
  return false;
}

struct Route {
  TestApp& app;
  const TestAppWindow& window;
  RuntimeDiagnosticsSnapshot snapshot() const {
    RuntimeDiagnosticsSnapshot result;
    window.window().with_context([&](const WindowRuntimeContext& cx) { result = cx.diagnostics_snapshot(); });
    return result;
  }
  bool visit(Map& map, unsigned x) const {
    bool ready = false;
    window.window().with_context([&](const WindowRuntimeContext& cx) {
      ready = map.camera().set({x * (360.0 / 1024) - 180, 0}, 10) &&
              map.layout({{}, {240, 180}}, cx);
    });
    return ready;
  }
  bool settle(Map& map, unsigned x, bool adjacent) const {
    if (!visit(map, x) || !until([&] {
      app.drain_task_completions();
      const auto q = map.stats().jobs;
      return !q.active && !q.queued;
    })) return false;
    // Four visible tiles. A one-column move can draw two immediately.
    // Preloads are CPU-only; neither the ring nor the idle frame uploads.
    for (unsigned remaining = adjacent ? 2 : 3; remaining; --remaining) {
      if (!visit(map, x)) return false;
      PaintList list;
      map.paint(list, {});
      if (list.image_uploads().size() != (remaining == 1 ? 0 : 2) ||
          map.last_tile_draws().exact != (remaining == 3 ? 2 : 4) || map.last_tile_draws().fallback)
        return false;
    }
    app.run_until_parked();
    const auto d = snapshot();
    return map.visible_ready() && map.visible_error().empty() && !d.task_count &&
           !d.queued_task_count && d.task_group_count == 1;
  }
  bool step(Map& map, unsigned n) const {
    const unsigned x = (n % 64) * 16;
    // Supersede two tickets without dispatching completions, even if the
    // worker already returned. All three 4x4 demand sets have known overlap.
    if (!visit(map, x + 8) || map.stats().jobs.active != 2 ||
        !settle(map, x, false) || !settle(map, x + 1, true)) return false;
    const auto s = map.stats();
    const auto q = s.jobs;
    const std::size_t count = n + 1;
    return !s.failures && !s.dropped && !q.rejected && !q.read_bytes && !q.decoded_bytes &&
           q.peak_active == 2 && q.peak_queued == 16 && q.peak_read == (2 << 20) && q.peak_decoded == 2 * bytes &&
           q.started == 22 * count && q.cancelled == 2 * count && q.stale == q.cancelled &&
           s.hits == 12 * count && s.uploads == 6 * count && s.upload_bytes == s.uploads * bytes &&
           s.entries + s.evicted == q.started - q.stale && s.resident == s.entries * bytes &&
           s.entries <= slots && s.peak_resident <= limits.cache_bytes;
  }
};
} // namespace

bool pressure(unsigned batches) {
  TestApp app;
  const auto window = app.open_window({}, std::make_unique<Root>());
  const Route route{app, window};
  const auto start = Clock::now();
  Clock::time_point closing;
  auto source = std::make_shared<Source>();
  std::weak_ptr<Source> provider = source;
  if (!scene3d::probe::print_process_sample("map-start", 0)) return false;
  {
    Map map({700}, std::move(source), limits);
    for (unsigned i = 1; i <= batches; ++i) {
      for (unsigned j = 0; j != steps; ++j) {
        const auto n = (i - 1) * steps + j;
        if (route.step(map, n)) continue;
        const auto s = map.stats();
        std::cerr << "map.pressure failed step=" << n << " hits=" << s.hits << " uploads=" << s.uploads
                  << " started=" << s.jobs.started << " stale=" << s.jobs.stale << " error=" << map.visible_error() << '\n';
        return false;
      }
      const auto s = map.stats();
      if (s.entries != slots || !scene3d::probe::print_process_sample("map-live", i)) return false;
      std::cout << "map.route batch=" << i << " steps=" << i * steps << " started=" << s.jobs.started
                << " stale=" << s.jobs.stale << " resident=" << s.resident << " evicted=" << s.evicted
                << " hits=" << s.hits << " uploads=" << s.uploads << " tasks=0 groups=1"
                << " stale_bytes=" << s.jobs.stale_bytes << " wakeups=" << s.wakeups
                << " peak_queued=" << s.jobs.peak_queued << " peak_active=" << s.jobs.peak_active << '\n';
    }
    if (!route.visit(map, 8) || map.stats().jobs.active != 2) return false;
    closing = Clock::now();
  }
  const auto disposed = Clock::now();
  const auto closed = route.snapshot();
  if (closed.task_count || closed.task_group_count || closed.queued_task_count) return false;
  if (!until([&] {
    const auto d = route.snapshot();
    return provider.expired() && !d.task_pool_active_work_count && !d.task_pool_queued_work_count;
  })) return false;
  app.run_until_parked();
  const auto end = route.snapshot();
  const auto drained = Clock::now();
  if (end.task_count || end.task_group_count || end.task_pool_completed_work_count != batches * steps * 22 + 2 ||
      !scene3d::probe::print_process_sample("map-closed", batches)) return false;
  std::cout << "map.pressure batches=" << batches << " worker_jobs=" << end.task_pool_completed_work_count
            << " tasks=0 groups=0 provider=released gpu=0 dispose_us="
            << std::chrono::duration<double, std::micro>(disposed - closing).count()
            << " close_to_idle_us=" << std::chrono::duration<double, std::micro>(drained - closing).count()
            << " elapsed_ms=" << std::chrono::duration<double, std::milli>(drained - start).count() << std::endl;
  return bool(std::cout);
}
} // namespace lab::maps

#include "../../examples/maps_scene/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <iostream>
#include <semaphore>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::maps;
using namespace std::chrono_literals;

struct Source final : TileSource {
  mutable std::binary_semaphore started{0}, release{0};
  mutable std::atomic<bool> hold{true}, cancelled{false};
  std::atomic<int> failure{0};

  std::string attribution() const override { return "Test survey"; }
  resources::ImageResult load(TileId id, std::stop_token stop) const override {
    if (id.z == 4 && hold.exchange(false)) {
      started.release();
      if (!release.try_acquire_for(5s)) return std::unexpected("timeout");
      cancelled = stop.stop_requested(); // Simulate an uncooperative late completion.
    }
    if (id.z == 0 && failure == 1) return std::unexpected("network offline");
    if (id.z == 0 && failure == 2) return std::unexpected("timeout");
    if (id.z == 0 && failure == 3) return DecodedImageBitmap{1, 1, 4};
    DecodedImageBitmap tile{256, 256, 1024};
    tile.pixels.resize(256 * 256 * 4, static_cast<std::uint8_t>(id.z));
    return tile;
  }
};
} // namespace

int main() {
  TestApp app;
  FrameObserver observer(app);
  auto source = std::make_shared<Source>();
  auto w = app.open_window(WindowOptions{}.size(740, 480), std::make_unique<lab::maps::Scene>(source, true));
  auto& scene = *w.root_view_as<lab::maps::Scene>();
  auto& map = scene.map;
  auto& camera = map.camera();
  const auto idle = [&] {
    const auto until = std::chrono::steady_clock::now() + 5s;
    do {
      app.drain_task_completions();
      w.draw_frame();
      const auto jobs = map.stats().jobs;
      if (!jobs.active && !jobs.queued && (map.visible_ready() || !map.visible_error().empty())) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < until);
    return false;
  };
  const auto key = [&](unsigned code) {
    w.dispatch_keystroke({.key_code = code});
    w.draw_frame();
  };
  const auto click = [&](Point p) {
    w.dispatch_pointer_button(MouseButton::left, true, p);
    w.dispatch_pointer_button(MouseButton::left, false, p);
    w.draw_frame();
  };
  const auto node = [&](std::string_view name) {
    const auto frame = observer.latest(w);
    for (const auto& item : frame->nodes) if (item.name == name) return item;
    return NodeSample{};
  };
  CHECK(idle() && scene.ready && map.visible_ready() && map.visible_error().empty());
  const auto initial = map.stats();
  CHECK(initial.visible > 1 && initial.uploads == initial.visible && initial.entries > initial.visible);
  CHECK(node("Map").focusable && node("Attribution").value == "Test survey");
  const auto home = camera.center();
  const auto beacon = camera.project({179.5, 10});
  click(beacon);
  CHECK(map.selected() == 4 && node("Map").value.contains("Beacon"));
  click(camera.project({-151.5, 19.8}));
  CHECK(map.selected() == 5);
  const auto route = node("Strait crossing");
  CHECK(route.element_id && w.dispatch_platform_event(AccessibilityActionRequested{
      .kind = AccessibilityActionKind::invoke, .element_id = route.element_id->value}));
  CHECK(map.selected() == 2);
  click(camera.project({179, -10}));
  CHECK(map.selected() == 1 && map.stats().uploads == initial.uploads);
  const Point anchor{beacon.x - 62, beacon.y + 40};
  w.dispatch_pointer_button(MouseButton::left, true, beacon);
  w.dispatch_pointer_move(anchor);
  w.draw_frame();
  CHECK(w.input_state().pointer_captured && camera.center().lon < 0);
  key(27);
  CHECK(!w.input_state().pointer_captured && camera.center() == home);
  w.dispatch_pointer_button(MouseButton::left, true, beacon);
  w.dispatch_pointer_button(MouseButton::left, false, anchor);
  w.draw_frame();
  CHECK(camera.center().lon < 0 && map.selected() == 1);
  key(36);
  CHECK(camera.center() == home && !map.selected() && map.visible_ready());
  const auto geo = camera.unproject(anchor);
  w.dispatch_pointer_scroll({0, 3}, anchor);
  w.draw_frame();
  CHECK(camera.zoom() == 4);
  // Earlier drag prefetches may still own both reservations. Deliver
  // their completions on this UI thread while waiting for the held job.
  const auto deadline = std::chrono::steady_clock::now() + 5s;
  while (!source->started.try_acquire_for(1ms)) {
    CHECK(std::chrono::steady_clock::now() < deadline);
    app.drain_task_completions();
  }
  CHECK(std::abs(camera.unproject(anchor).lon - geo.lon) < 1e-9);
  CHECK(std::abs(camera.unproject(anchor).lat - geo.lat) < 1e-9);
  // While the level-4 tile is held, the previous zoom level still paints.
  {
    PaintList list;
    map.paint(list, workbench_theme({}));
    CHECK(std::ranges::any_of(list.commands(), [](const PaintCommand& command) {
      return command.kind == PaintCommandKind::image && command.image.source_rect &&
          command.image.source_rect->size.width == 128 && command.image.source_rect->size.height == 128;
    }));
  }
  key(36);
  source->release.release();
  CHECK(idle() && source->cancelled && map.visible_ready() && map.stats().hits >= initial.visible);
  CHECK(map.stats().jobs.stale_bytes >= 256 * 256 * 4 && map.stats().jobs.peak_active <= 2);
  const auto baseline = map.stats();
  map.request_upload();
  CHECK(!map.visible_ready() && idle() && map.visible_ready());
  CHECK(map.stats().jobs.started == baseline.jobs.started && map.stats().uploads == baseline.uploads + initial.visible);

  // Several horizontal worlds, one key. No retry loop, errors are visible
  // and explicit retry can recover without disturbing unrelated cache entries.
  source->failure = 1;
  CHECK(camera.set({0, 0}, 0) && idle() && !map.visible_ready());
  CHECK(map.stats().visible == 1 && map.visible_error() == "network offline");
  const auto before = map.stats().jobs.started;
  w.draw_frame();
  CHECK(map.stats().jobs.started == before && node("Map").value.contains("network offline"));
  source->failure = 2;
  key('R');
  CHECK(idle() && map.visible_error() == "timeout");
  source->failure = 3;
  key('R');
  CHECK(idle() && map.visible_error().contains("256"));
  source->failure = 0;
  key('R');
  CHECK(idle() && map.visible_ready() && map.stats().jobs.started == before + 3);
  CHECK(map.stats().peak_resident <= 32 * 1024 * 1024 && map.stats().jobs.peak_read <= 2 * 1024 * 1024);
  map.clear_features();
  key(36);
  CHECK(!node("Beacon").element_id && !map.selected() && map.visible_ready());

  // Six disjoint z6 views plus their prefetch rings exceed the 128 tile slots.
  const auto evicted = map.stats().evicted;
  for (double lon = -135; lon <= 90; lon += 45) {
    const auto started = map.stats().jobs.started;
    CHECK(camera.set({lon, 0}, 6) && idle() && map.visible_ready());
    const auto stats = map.stats();
    CHECK(stats.jobs.started > started && stats.jobs.peak_active <= 2);
    CHECK(stats.entries <= 128 && map.last_tile_draws().exact == stats.visible);
    std::size_t retained = 1;
    w.window().with_context([&](const WindowRuntimeContext& cx) {
      retained = cx.diagnostics_snapshot().task_count;
    });
    CHECK(retained == 0); // This TestApp has no tasks other than tile loads.
  }
  CHECK(map.stats().evicted > evicted);
  w.simulate_resize({140, 100}, {1});
  w.draw_frame();
  CHECK(!scene.ready && !map.visible_ready() && !map.stats().visible);
  return 0;
}

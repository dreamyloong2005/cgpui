// Opt-in renderer readback with injected input, not a physical device test.
#include "../../examples/maps_scene/scene.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <string_view>

namespace {
using namespace cgpui;
constexpr maps::Geo beacon{179.5, 10};

struct Probe {
  using Clock = std::chrono::steady_clock;
  Clock::time_point start;
  double first_tile_ms = -1;
  std::size_t startup_blank = 0, blank = 0, fallback = 0, fallback_only = 0;
  lab::maps::Scene scene;
  std::unique_ptr<FrameObserver> observer;
  std::optional<RendererBackend> backend;
  CaptureTicket ticket;
  std::string_view phase = "initial";
  std::size_t frames = 0, uploads = 0;
  maps::Geo home{}, anchor_geo{};
  Point anchor{};

  bool readback(Point center) const {
    const auto image = ticket.pixels();
    const auto frame = ticket.frame();
    if (!image || !frame || !image->valid() || (backend && frame->backend.backend != *backend) ||
        frame->viewport.width <= 0 || frame->viewport.height <= 0) return false;
    const double sx = image->width / frame->viewport.width;
    const double sy = image->height / frame->viewport.height;
    int sea = 0, coral = 0;
    for (int y = -2; y <= 2; ++y) for (int x = -2; x <= 2; ++x) {
      const auto sample = [&](float offset) {
        return image->pixel_rgba8(static_cast<int>((center.x + x) * sx),
                                  static_cast<int>((center.y + y + offset) * sy));
      };
      const auto marker = sample(0), water = sample(-84);
      if (!marker || !water) return false;
      const auto [r, g, b, a] = *marker;
      const auto [red, green, blue, alpha] = *water;
      if (a && r > g + 65 && r > b + 80) ++coral;
      if (alpha && green > red + 24 && blue > red + 55 && blue > green + 10) ++sea;
    }
    std::cout << "marker_pixels=" << coral << " sea_pixels=" << sea << '\n';
    return coral >= 16 && sea >= 20;
  }

  bool step(const ViewContext& cx) {
    if (++frames == 1)
      (void)cx.schedule_timer(35'000, [](const ViewContext& f) { f.application.quit(); });
    const auto frame = observer->latest(cx.window_runtime_id);
    auto& map = scene.map;
    const auto& camera = map.camera();
    const auto stats = map.stats();
    if (!frame || !scene.ready || (backend && frame->backend.backend != *backend) ||
        !map.visible_error().empty() || stats.jobs.peak_active > 2 || stats.peak_resident > 32 * 1024 * 1024)
      return false;
    const double ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    const auto draws = map.last_tile_draws();
    if (!draws.exact && !draws.fallback) ++(phase == "initial" ? startup_blank : blank);
    if (draws.exact && first_tile_ms < 0) first_tile_ms = ms;
    if (phase != "initial" && draws.fallback) ++fallback;
    if (phase != "initial" && draws.fallback && !draws.exact) ++fallback_only;
    if (!map.visible_ready()) return true;
    const auto p = camera.project(beacon);
    auto input = cx.test_context();
    if (phase == "initial") {
      const auto credit = std::ranges::find(frame->nodes, "Attribution", &NodeSample::name);
      const auto root = std::ranges::find(frame->nodes, "Map", &NodeSample::name);
      if (credit == frame->nodes.end() || credit->value != map.attribution() ||
          root == frame->nodes.end() || !root->focusable || !root->element_id ||
          std::ranges::find(frame->nodes, "Amber Bay", &NodeSample::name) == frame->nodes.end() ||
          camera.zoom() != 3 || stats.uploads < stats.visible) return false;
      std::cout << frame->backend.adapter_name << " software=" << frame->backend.software_adapter
                << " scale=" << frame->scale.value << " visible=" << stats.visible
                << " first_ready_frame=" << frames << " clock=app_run first_tile_ms=" << first_tile_ms
                << " first_ready_ms=" << ms << " startup_blank_frames=" << startup_blank << '\n';
      input.focus(*root->element_id);
      home = camera.center();
      uploads = stats.uploads;
      phase = "capture";
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
      return true;
    }
    if (phase == "capture") {
      if (ticket.status() == CaptureStatus::pending) return true;
      if (!readback(p) || stats.uploads != uploads) return false;
      const auto east = camera.project({-151.5, 19.8});
      phase = "pick";
      input.dispatch_pointer_button(MouseButton::left, true, east);
      input.dispatch_pointer_button(MouseButton::left, false, east);
    } else if (phase == "pick") {
      if (map.selected() != 5) return false;
      phase = "drag";
      const Point end{p.x - 72, p.y + 28};
      input.dispatch_pointer_button(MouseButton::left, true, p);
      input.dispatch_pointer_move(end);
      input.dispatch_pointer_button(MouseButton::left, false, end);
    } else if (phase == "drag") {
      if (camera.center().lon >= 0 || map.selected() != 5) return false;
      anchor = {p.x + 38, p.y - 52};
      anchor_geo = camera.unproject(anchor);
      phase = "zoom";
      input.dispatch_pointer_scroll({0, 3}, anchor);
    } else if (phase == "zoom") {
      const auto geo = camera.unproject(anchor);
      if (camera.zoom() != 4 || std::abs(geo.lon - anchor_geo.lon) > 1e-8 ||
          std::abs(geo.lat - anchor_geo.lat) > 1e-8) return false;
      phase = "home";
      input.dispatch_keystroke({.key_code = 36});
    } else if (phase == "home") {
      if (camera.center() != home || camera.zoom() != 3 || map.selected() || !stats.hits) return false;
      uploads = stats.uploads;
      phase = "idle";
    } else {
      if (phase != "idle" || stats.uploads != uploads) return false;
      std::cout << "map.offline input=injected pixels=ok dateline_pick=ok drag=ok zoom=ok home=ok"
                << " coverage=tile_draw_commands post_ready_blank_frames=" << blank
                << " fallback_frames=" << fallback << " fallback_only_frames=" << fallback_only
                << " peak_queued=" << stats.jobs.peak_queued << " stale_bytes=" << stats.jobs.stale_bytes
                << " wakeups=" << stats.wakeups << " total_ms=" << ms
                << " hits=" << stats.hits << " peak_active=" << stats.jobs.peak_active
                << " peak_bytes=" << stats.peak_resident << " uploads=" << uploads
                << " idle_uploads=0 frames=" << frames << std::endl;
      phase = !blank && first_tile_ms >= 0 && stats.jobs.peak_queued <= 96 ? "done" : "coverage";
      return false;
    }
    cx.request_render();
    return true;
  }
};
} // namespace

int main(int argc, char** argv) {
  if (argc > 2) return 2;
  Probe probe;
  const std::string_view backend = argc == 2 ? argv[1] : "auto";
  if (backend == "dx12") probe.backend = RendererBackend::dx12;
  else if (backend == "vulkan") probe.backend = RendererBackend::vulkan;
  else if (backend == "metal") probe.backend = RendererBackend::metal;
  else if (argc == 2) return 2;
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("map.offline").size(1080, 690).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!probe.step(frame)) frame.application.quit();
    });
  };
  probe.start = Probe::Clock::now();
  const auto result = app->run(probe.scene, [](const auto& surface) { return create_renderer(surface); }, options);
  if (!result && probe.phase == "done") return 0;
  std::cerr << "map.offline failed backend=" << backend << " phase=" << probe.phase
            << " frames=" << probe.frames << " capture=" << static_cast<int>(probe.ticket.status())
            << " error=" << probe.scene.map.visible_error() << '\n';
  return 4;
}

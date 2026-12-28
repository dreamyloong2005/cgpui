#pragma once

#include "../../examples/maps_scene/scene.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <iostream>
#include <memory>
#include <string_view>

namespace xyz_probe {

// Same three presented frames for every local source. Only the independent
// pixel oracle varies: no fixture, style or optional source dependency here.
template <typename Inspect>
int run(const char* title, std::string_view name, std::string_view credit,
        lab::maps::Scene& scene, Inspect inspect) {
  using namespace cgpui;
  RendererBackend backend;
  if (name == "vulkan") backend = RendererBackend::vulkan;
  else if (name == "dx12") backend = RendererBackend::dx12;
  else if (name == "metal") backend = RendererBackend::metal;
  else return 2;
  auto app = Application::create();
  if (!app) return 3;
  std::unique_ptr<FrameObserver> observer;
  CaptureTicket ticket;
  unsigned stage = 0, frames = 0;
  std::size_t uploads = 0;
  auto& map = scene.map;
  const auto step = [&](const ViewContext& cx) {
    if (++frames == 1) (void)cx.schedule_timer(35'000, [](const auto& f) { f.application.quit(); });
    const auto frame = observer->latest(cx.window_runtime_id);
    const auto stats = map.stats();
    if (!frame || frames > 600 || !scene.ready || frame->backend.backend != backend ||
        stats.failures || !map.visible_error().empty() || stats.jobs.peak_active > 2 ||
        stats.jobs.peak_queued > 96 || stats.peak_resident > 32 * 1024 * 1024) return false;
    if (!map.visible_ready() || ticket.status() == CaptureStatus::pending) return true;
    const auto item = [&](std::string_view key) { return std::ranges::find(frame->nodes, key, &NodeSample::name); };
    const auto attr = item("Attribution"), root = item("Map"), end = frame->nodes.end();
    if (attr == end || attr->value != credit || root == end || !root->element_id ||
        item("Amber Bay") != end || map.last_tile_draws().fallback || !map.last_tile_draws().exact ||
        map.camera().zoom() != (stage == 1 ? 4 : 3)) return false;
    if (ticket.status() == CaptureStatus::unavailable) {
      if (stage == 2 && (stats.uploads != uploads || !stats.hits)) return false;
      if (stage < 2 && stats.uploads <= uploads) return false;
      uploads = stats.uploads;
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
      return ticket.status() == CaptureStatus::pending;
    }
    const auto image = ticket.pixels();
    const auto& renderer = frame->statistics.renderer_frame;
    if (ticket.status() != CaptureStatus::ready || stats.uploads != uploads ||
        !ticket.frame() || ticket.frame()->key != frame->key || !image || !image->valid() ||
        frame->viewport.width <= 0 || frame->viewport.height <= 0 || frame->statistics.present_count != 1 ||
        (renderer && renderer->upload_bytes.image_byte_count)) return false;
    const auto samples = inspect(map.camera(), frame->viewport, *image);
    if (!samples) return false;
    std::cout << "stage=" << stage << " zoom=" << map.camera().zoom() << " samples=" << samples
              << " uploads=" << uploads << " present=" << frame->key.present_sequence << '\n';
    ticket = {};
    if (++stage == 3) {
      std::cout << title << " input=injected xyz=ok dateline=ok credit=ok home_uploads=0 idle_uploads=0"
                << " peak_bytes=" << stats.peak_resident << " peak_active=" << stats.jobs.peak_active
                << " frames=" << frames << " adapter=" << frame->backend.adapter_name
                << " software=" << frame->backend.software_adapter << " scale=" << frame->scale.value << '\n';
      return false;
    }
    const auto input = cx.test_context();
    input.focus(*root->element_id);
    input.dispatch_keystroke({.key_code = stage == 1 ? 33u : 36u});
    cx.request_render();
    return true;
  };
  AppRunnerOptions options;
  options.window = WindowOptions{}.title(title).size(1080, 690).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& f) { if (!step(f)) f.application.quit(); });
  };
  const auto result = app->run(scene, [](const auto& surface) { return create_renderer(surface); }, options);
  if (!result && stage == 3) return 0;
  std::cerr << title << " failed stage=" << stage << " frames=" << frames << " error=" << map.visible_error() << '\n';
  return 4;
}

} // namespace xyz_probe

// Two disjoint views fit together in the CPU pool. The renderer may evict
// the first view after 120 idle frames, even without pressure on that pool.
#include "../../examples/maps_scene/scene.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <cstdint>
#include <iostream>
#include <memory>
#include <string_view>

namespace {
using namespace cgpui;
constexpr unsigned dwell = 128;
constexpr maps::Geo west{-90, 0}, east{90, 0};

struct Source final : maps::TileSource {
  std::string attribution() const override { return "Revisit fixture"; }
  maps::TilePolicy policy() const override { return {.prefetch = false}; }
  resources::ImageResult load(maps::TileId id, std::stop_token stop) const override {
    if (id.z != 6 || stop.stop_requested()) return std::unexpected("Unexpected tile request");
    DecodedImageBitmap tile{256, 256, 1024};
    tile.pixels.resize(256 * 256 * 4);
    for (std::size_t i = 0; i < tile.pixels.size(); i += 4) {
      tile.pixels[i + (id.x < 32 ? 0 : 1)] = 255;
      tile.pixels[i + 3] = 255;
    }
    return tile;
  }
};

// Both centers lie exactly at a four-tile intersection. Check inside each
// quadrant, not just at the join, and clear of the attribution strip.
unsigned inspect(const RendererFramePixels& image, Size viewport, Rect bounds, bool green) {
  const auto [origin, size] = bounds;
  unsigned matching = 0;
  for (int y : {-30, 30}) for (int x : {-30, 30}) {
    const auto px = (origin.x + size.width / 2 + x) * image.width / viewport.width;
    const auto py = (origin.y + size.height / 2 + y) * image.height / viewport.height;
    const auto pixel = image.pixel_rgba8(static_cast<unsigned>(px), static_cast<unsigned>(py));
    if (!pixel) continue;
    const auto [r, g, b, a] = *pixel;
    if (a == 255 && b <= 2 && (green ? (g >= 253 && r <= 2) : (r >= 253 && g <= 2))) ++matching;
  }
  return matching;
}

struct Probe {
  RendererBackend backend;
  lab::maps::Scene scene{std::make_shared<Source>()};
  std::unique_ptr<FrameObserver> observer;
  CaptureTicket ticket;
  unsigned stage = 0, frames = 0, held = 0;
  std::uint64_t last_present = 0;
  std::size_t uploads = 0, loads = 0, dropped = 0;

  bool step(const ViewContext& cx) {
    if (++frames == 1) (void)cx.schedule_timer(35'000, [](const auto& f) { f.application.quit(); });
    const auto frame = observer->latest(cx.window_runtime_id);
    const auto& map = scene.map;
    const auto stats = map.stats();
    if (!frame || frames > 600 || !scene.ready || frame->backend.backend != backend ||
        frame->key.present_sequence <= last_present || frame->statistics.present_count != 1 ||
        !frame->statistics.renderer_frame || stats.failures || stats.evicted || stats.jobs.stale ||
        !map.visible_error().empty() || map.camera().center() != (stage == 1 ? east : west)) return false;
    last_present = frame->key.present_sequence;
    const auto& renderer = *frame->statistics.renderer_frame;
    dropped += renderer.dropped_draws.image_count;
    if (stage == 2 && stats.jobs.started != loads) return false; // No new decoding.
    if (!map.visible_ready()) return !held; // Replay fits the first returning frame.
    const auto draws = map.last_tile_draws();
    if (stats.visible != 4 || draws.exact != 4 || draws.fallback || stats.jobs.active ||
        stats.jobs.queued || stats.entries != (stage ? 8 : 4)) return false;

    if (stage == 1 && held < dwell) {
      if (held && (uploads != stats.uploads || renderer.upload_bytes.image_byte_count)) return false;
      uploads = stats.uploads;
      ++held;
      cx.request_render();
      return true;
    }
    if (ticket.status() == CaptureStatus::unavailable) {
      if (stage == 1 && (uploads != stats.uploads || renderer.upload_bytes.image_byte_count)) return false;
      uploads = stats.uploads;
      loads = stats.jobs.started;
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
      return ticket.status() == CaptureStatus::pending;
    }
    if (ticket.status() == CaptureStatus::pending) return true;
    const auto image = ticket.pixels();
    if (!ticket.frame() || ticket.frame()->key != frame->key || !image || !image->valid() ||
        frame->viewport.width <= 0 || frame->viewport.height <= 0) return false;
    const auto samples = inspect(*image, frame->viewport, map.camera().bounds(), stage == 1);
    std::cout << "stage=" << stage << " samples=" << samples << " present=" << last_present
              << " loads=" << loads << " uploads=" << uploads << " dropped_images=" << dropped
              << " submitted=" << renderer.submitted_draws.image_count << std::endl;
    if (samples != 4 || dropped || uploads != (stage + 1) * 4 || renderer.submitted_draws.image_count != draws.exact ||
        renderer.upload_bytes.image_byte_count || stats.uploads != uploads || stats.jobs.started != loads)
      return false;
    ticket = {};
    if (++stage == 3) {
      std::cout << "map.revisit pixels=ok dwell_frames=" << held << " frames=" << frames
                << " idle_uploads=0 revisit_loads=0 adapter=" << frame->backend.adapter_name
                << " software=" << frame->backend.software_adapter << " scale=" << frame->scale.value << '\n';
      return false;
    }
    if (!scene.map.camera().set(stage == 1 ? east : west, 6)) return false;
    cx.request_render();
    return true;
  }
};
} // namespace

int main(int argc, char** argv) {
  const std::string_view name = argc == 2 ? argv[1] : "";
  Probe probe{};
  if (name == "dx12") probe.backend = RendererBackend::dx12;
  else if (name == "vulkan") probe.backend = RendererBackend::vulkan;
  else if (name == "metal") probe.backend = RendererBackend::metal;
  else return 2;
  auto app = Application::create();
  if (!app || !probe.scene.map.camera().set(west, 6)) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("map.revisit").size(540, 520).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!probe.step(frame)) frame.application.quit();
    });
  };
  const auto result = app->run(probe.scene, [](const auto& surface) { return create_renderer(surface); }, options);
  if (!result && probe.stage == 3) return 0;
  std::cerr << "map.revisit failed backend=" << name << " stage=" << probe.stage
            << " frames=" << probe.frames << " held=" << probe.held << " dropped_images=" << probe.dropped
            << " error=" << probe.scene.map.visible_error() << '\n';
  return 4;
}

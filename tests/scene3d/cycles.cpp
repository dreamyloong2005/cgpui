// Same process and native window, fresh model, view and renderer every time.
#include "../../examples/scene_gltf/viewer.hpp"
#include "heap_probe.hpp"
#include "image_audit.hpp"
#include "probe_loop.hpp"
#include "process_sample.hpp"
#include "target_frame.hpp"
#include "video_memory.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <optional>

namespace {
using namespace cgpui;
using namespace lab::scene3d::probe;
using Clock = std::chrono::steady_clock;
constexpr unsigned cycles = 100;

bool submit(Renderer& renderer, const ScenePass::Handle& pass, unsigned repeat) {
  auto frame = begin_target_frame(renderer, false);
  if (!frame) return false;
  (*frame)->clear({0, 0, 0, 1});
  (*frame)->draw_image({.bounds = {{0, 0}, {256, 160}},
      .asset = {.id = {73}, .logical_size = {256, 160}, .pixel_width = 256, .pixel_height = 160},
      .scene = pass});
  if (auto result = (*frame)->present(); !result) {
    std::cerr << "present: " << result.error().message << '\n';
    return false;
  }
  const auto* stats = renderer.last_frame_diagnostic_snapshot();
  return stats && stats->submitted_draws.image_count == 1 && stats->dropped_resources.empty() &&
         !stats->upload_bytes.image_byte_count && pass->renders() == 1 && pass->reuses() == repeat &&
         pass->texture_uploads() == 1;
}

struct Cycles {
  RendererBackend backend;
  std::filesystem::path directory;
  std::optional<HeapProbe> heap;
  ImageAudit audit;
  RendererBackendInfo info;
  std::weak_ptr<const ScenePass> retired;
  std::weak_ptr<const SceneTexture> texture;
  unsigned cycle = 0;
  Clock::time_point idle_until{};
  bool done = false;

  bool sample(std::string_view stage, bool drained) const {
    return audit.matches({cycle, cycle, cycle}) && audit.sample(stage, cycle, drained) &&
           print_process_sample(stage, cycle) && print_video_memory(stage, cycle, info.adapter_luid);
  }

  bool open(PlatformWindow& window) {
    auto input = cycle % 2 ? lab::model::read_model(directory / "nested.glb") :
        lab::model::read_model(directory / "nested.gltf", directory / "nested.bin");
    if (!input) { std::cerr << input.error().message << '\n'; return false; }
    lab::model::Viewer viewer;
    if (!viewer.prepare(std::move(*input)) || !viewer.model.layout({{}, {256, 160}})) return false;
    const auto pass = viewer.model.pass();
    if (!pass || !pass->textured) return false;
    retired = pass;
    texture = pass->atlas;
    auto renderer = create_renderer({.native_surface = window.native_surface(),
        .framebuffer_size = window.state().framebuffer_size, .scale = {1}});
    if (!renderer) { std::cerr << renderer.error().message << '\n'; return false; }
    const auto actual = (*renderer)->backend_info();
    if (actual.backend != backend || !actual.fallback_reason.empty()) return false;
    if (cycle == 1) {
      info = actual;
      std::cout << "adapter=" << info.adapter_name << " software=" << info.software_adapter << '\n';
    }
    return actual.adapter_name == info.adapter_name && actual.adapter_luid == info.adapter_luid &&
        actual.software_adapter == info.software_adapter && submit(**renderer, pass, 0) &&
        submit(**renderer, pass, 1) && (*renderer)->backend_info().device_generation == actual.device_generation &&
        sample("open", false);
  }

  bool step(PlatformWindow& window, PlatformApplication& app) {
    // Sample after leaving the previous event's scope and autorelease pool.
    if (idle_until != Clock::time_point{}) {
      const auto now = Clock::now();
      if (now < idle_until) {
        app.request_wakeup_after(std::chrono::ceil<std::chrono::milliseconds>(idle_until - now).count());
        return true;
      }
      done = sample("idle", true) && (!heap || heap->idle_trim(std::cerr, cycle));
      return false;
    }
    if (cycle && (!retired.expired() || !texture.expired() || !sample("closed", true))) return false;
    if (cycle && heap && !heap->closed(std::cerr, cycle)) return false;
    if (cycle == cycles) {
      idle_until = Clock::now() + std::chrono::seconds(3);
      app.request_wakeup_after(3000);
    } else {
      ++cycle;
      if (!open(window)) return false;
      app.request_wakeup_after(1);
    }
    return true;
  }
};
} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
  const auto* root = _wgetenv(L"CGPUI_SCENE_FIXTURE");
#else
  const auto* root = std::getenv("CGPUI_SCENE_FIXTURE");
#endif
  const bool heap = argc == 3 && std::string_view(argv[2]) == "--heap-probe";
  if (heap && !HeapProbe::supported()) {
    std::cerr << "--heap-probe requires Linux with glibc 2.33 or newer\n";
    return 2;
  }
  const std::string_view name = argc == 2 || heap ? argv[1] : "";
  const auto backend = name == "dx12" ? RendererBackend::dx12 : name == "vulkan" ? RendererBackend::vulkan :
      name == "metal" ? RendererBackend::metal : RendererBackend::unknown;
  if (!root || !*root || backend == RendererBackend::unknown) {
    std::cerr << "Set CGPUI_SCENE_FIXTURE. Expected lab_scene3d_cycles dx12|vulkan|metal [--heap-probe]\n";
    return 2;
  }
  Cycles probe{backend, root};
  if (heap) probe.heap.emplace();
  auto app = create_platform_application();
  if (!app) return 3;
  guard_probe_exit();
  PlatformWindow* active = nullptr;
  auto window = (*app)->create_window({.title = "scene3d.cycles", .size = {320, 200}},
      [&](const PlatformEvent& event) {
        if (!active) return;
        if (std::holds_alternative<WindowCloseRequested>(event) ||
            (std::holds_alternative<WindowWakeupRequested>(event) && !probe.step(*active, **app))) {
          active = nullptr;
          stop_platform_probe(**app);
        }
      });
  if (!window) return 4;
  active = window->get();
  (*app)->request_wakeup_after(1);
  if ((*app)->run() || !probe.done) {
    std::cerr << "scene3d.cycles failed cycle=" << probe.cycle << '\n';
    return 5;
  }
  std::cout << "scene3d.cycles backend=" << name << " cycles=" << probe.cycle
            << " frames=" << 2 * probe.cycle << " captured=0 idle_ms=3000 retirement=ok\n";
}

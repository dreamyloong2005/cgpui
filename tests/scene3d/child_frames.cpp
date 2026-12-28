// Ordinary native child windows. The root timer never drives the child frame chain.
#include "atlas_probe.hpp"
#include "image_audit.hpp"
#include "probe_loop.hpp"
#include "cgpui/prelude.hpp"

namespace {
using namespace cgpui;
using namespace lab::scene3d::probe;
constexpr unsigned rounds = 3, followups = 120;

struct Child final : View {
  ScenePass::Handle scene;
  void paint(PaintList& list, Size size) override {
    list.fill_rect({{}, size}, {.04f, .06f, .1f, 1});
    (void)list.draw_scene({{16, 16}, {128, 128}}, {77}, scene, {1});
  }
};

struct Root final : View {
  unsigned tick = 0, painted = 0;
  void paint(PaintList& list, Size size) override {
    painted = tick;
    list.fill_rect({{}, size}, {.04f, .06f, .1f, 1});
    list.fill_rect({{16, 16}, {16.f + float(painted % 192), 24}}, {.2f, .8f, .6f, 1});
  }
};

struct Probe {
  RendererBackend expected;
  bool allow_software;
  Root root;
  ImageAudit audit;
  RendererBackendInfo adapter;
  WindowRuntimeId child{};
  std::weak_ptr<const ScenePass> scene;
  std::weak_ptr<const SceneTexture> atlas;
  unsigned round = 0, frames = 0, acknowledged = 0, interleaved = 0, last_child = 0;
  bool started = false, closing = false, done = false, failed = false;

  void fail(const ViewContext& cx, std::string_view reason) {
    std::cerr << "scene3d.children failed: " << reason << " round=" << round << " frames=" << frames
              << " ticks=" << root.tick << " interleaved=" << interleaved << '\n';
    failed = true;
    stop_probe(cx);
  }

  bool open(const ViewContext& cx) {
    auto view = std::make_unique<Child>();
    view->scene = lab::scene3d::texture_probe::square(round % 2);
    if (!view->scene || !view->scene->textured) return false;
    scene = view->scene;
    atlas = view->scene->atlas;
    const auto opened = cx.runtime.try_open_window(
        WindowOptions{}.title("scene3d.child").size(192, 192).resizable(false), std::move(view));
    if (!opened) { std::cerr << opened.error().message << '\n'; return false; }
    const auto* record = cx.runtime.window_runtime_record(opened->runtime_id);
    if (!record || !record->active || !record->owns_window || !record->owns_renderer ||
        record->parent_runtime_id != cx.window_runtime_id || record->descriptor.kind != WindowKind::normal ||
        !record->window || !record->renderer || record->renderer == &cx.renderer) return false;
    child = opened->runtime_id;
    ++round;
    closing = false;
    frames = acknowledged = interleaved = last_child = root.tick = root.painted = 0;
    Window(cx.runtime, child).request_render();
    return true;
  }

  void arm(const ViewContext& cx) {
    if (!cx.schedule_timer(2, [this](const ViewContext& tick) { advance(tick); }).value)
      fail(cx, "root timer");
  }

  void advance(const ViewContext& cx) {
    if (done || failed) return;
    if (cx.window_runtime_id != cx.runtime.root_window_runtime_id()) return fail(cx, "timer routing");
    const auto* record = cx.runtime.window_runtime_record(child);
    if (closing) {
      // Win32 posts WM_CLOSE. Wait for a subsequent wake to reclaim the record.
      if (record) return arm(cx);
      const auto state = cx.diagnostics_snapshot();
      if (!scene.expired() || !atlas.expired() || state.runtime_window_record_count != 1 ||
          state.active_native_child_window_count || state.retired_native_child_window_count ||
          state.opened_window_count) return fail(cx, "child retirement");
      std::cout << "scene3d.child round=" << round << " frames=" << frames << " ticks=" << root.tick
                << " interleaved=" << interleaved << " reclaimed=1\n";
      if (round == rounds) { done = true; return stop_probe(cx); }
      child = {};
    }
    if (!child.value) {
      if (!open(cx)) return fail(cx, "open");
    } else if (!record || !record->active || !record->window) {
      return fail(cx, "early close");
    } else if (frames > followups) {
      if (interleaved < 2) return fail(cx, "root starved");
      if (!audit.matches({round, round, round}) || !audit.sample("live", round, false))
        return fail(cx, "live attachments");
      closing = true;
      record->window->request_close();
    } else if (frames) {
      ++root.tick;
      cx.request_render();
    }
    arm(cx);
  }

  void frame(const ViewContext& cx) {
    if (done || failed) return;
    const auto info = cx.renderer.backend_info();
    const bool primary = cx.window_runtime_id == cx.runtime.root_window_runtime_id();
    if (!started) {
      adapter = info;
      std::cout << "adapter=" << info.adapter_name << " software=" << info.software_adapter
                << " backend=" << int(info.backend) << " fallback=" << info.fallback_reason << '\n';
    }
    if (info.backend != expected || !info.fallback_reason.empty() ||
        info.adapter_name != adapter.adapter_name || info.adapter_luid != adapter.adapter_luid ||
        info.software_adapter != adapter.software_adapter || (info.software_adapter && !allow_software))
      return fail(cx, "backend or software policy");
    const auto* stats = cx.renderer.last_frame_diagnostic_snapshot();
    if (!stats || !stats->dropped_resources.empty() || stats->upload_bytes.image_byte_count ||
        stats->submitted_draws.image_count != unsigned(!primary)) return fail(cx, "draw diagnostics");
    if (primary) {
      if (!started) { started = true; return arm(cx); }
      // Count distinct timer values painted in distinct gaps between child frames.
      if (frames > last_child && frames <= followups && root.painted > acknowledged) {
        last_child = frames;
        acknowledged = root.painted;
        ++interleaved;
      }
      return;
    }
    const auto pass = scene.lock();
    if (cx.window_runtime_id != child || !pass || pass->renders() != 1 ||
        pass->texture_uploads() != 1 || pass->reuses() != frames) return fail(cx, "child scene");
    if (++frames <= followups) cx.request_render();
  }
};

bool run(Probe& probe) {
  auto app = Application::create();
  if (!app) { std::cerr << app.error().message << '\n'; return false; }
  AppRunnerOptions options;
  configure_probe_loop(options);
  options.window = WindowOptions{}.title("scene3d.root").size(256, 120).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    cx.runtime.set_error_callback([](const Error& e) { std::cerr << e.message << '\n'; });
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) { probe.frame(frame); });
    (void)cx.runtime.schedule_timer(60'000, [&](const ViewContext& tick) { probe.fail(tick, "timeout"); });
  };
  return !app->run(probe.root, [](const auto& surface) { return create_renderer(surface); }, options);
}
} // namespace

int main(int argc, char** argv) {
  const std::string_view name = argc >= 2 ? argv[1] : "";
  const auto backend = name == "dx12" ? RendererBackend::dx12 : name == "vulkan" ? RendererBackend::vulkan :
      name == "metal" ? RendererBackend::metal : RendererBackend::unknown;
  const bool software = argc == 3 && std::string_view(argv[2]) == "--allow-software";
  if (backend == RendererBackend::unknown || (argc != 2 && !software)) {
    std::cerr << "Expected lab_scene3d_children dx12|vulkan|metal [--allow-software]\n";
    return 2;
  }
  Probe probe{backend, software};
  // Only the final, post-event-loop checkpoint may wait for GPU retirement.
  if (!run(probe) || probe.failed || !probe.done || !probe.audit.matches({rounds, rounds, rounds}) ||
      !probe.audit.sample("destroyed", rounds, true)) return 3;
  std::cout << "scene3d.children backend=" << name << " cycles=" << rounds << " followups=" << followups
            << " software=" << probe.adapter.software_adapter << " captured=0 retirement=ok\n";
}

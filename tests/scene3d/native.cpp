// Explicit opt-in. Uses real renderer attachments and injected UI input.
#include "probe_pixels.hpp"
#include "probe_churn.hpp"
#include "cgpui/prelude.hpp"

#include <algorithm>
#include <string_view>

namespace {
using namespace cgpui;
using namespace lab::scene3d::probe;

struct Probe {
  RendererBackend backend;
  lab::scene3d::Scene scene{true};
  std::unique_ptr<FrameObserver> observer;
  CaptureTicket ticket;
  ScenePass::Handle saved;
  std::uint64_t renders = 0, reuses = 0;
  unsigned frames = 0;
  std::string_view phase = "start";
  Samples reference{};
  Pixel background{}, dim{};
  Churn churn;

  bool step(const ViewContext& cx) {
    if (++frames == 1) (void)cx.schedule_timer(churn.enabled ? 120'000 : 20'000, stop_probe);
    const auto frame = observer->latest(cx.window_runtime_id);
    const auto pass = scene.model.pass();
    if (!frame || !scene.ready || !pass || !pass->renders() || frames > 1440 ||
        backend != frame->backend.backend || !frame->backend.fallback_reason.empty()) return false;
    if (churn.enabled) {
      phase = "churn";
      if (!churn.step(cx, scene)) return false;
      if (churn.enabled) return true;
      phase = "start";
    }
    if (ticket.status() == CaptureStatus::pending) return true;
    const auto input = cx.test_context();
    const auto capture = [&](std::string_view next, unsigned code = 0) {
      phase = next;
      if (code) input.dispatch_keystroke({.key_code = code});
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
      return ticket.status() == CaptureStatus::pending;
    };
    const auto box = scene.model.bounds();
    const auto left = offset(box, -.11F, 0), right = offset(box, .11F, 0);
    const Readback pixels(ticket);
    if (phase == "start") {
      const auto node = std::ranges::find(frame->nodes, "3D scene", &NodeSample::name);
      if (node == frame->nodes.end() || !node->focusable || !node->element_id) return false;
      std::cout << frame->backend.adapter_name << " software=" << frame->backend.software_adapter
                << " scale=" << frame->scale.value << '\n';
      input.focus(*node->element_id);
      saved = pass;
      renders = pass->renders();
      reuses = pass->reuses();
      phase = "idle";
      next_probe_frame(cx); // No readback requested on this frame.
      return true;
    }
    if (phase == "idle")
      return pass == saved && pass->renders() == renders && pass->reuses() > reuses && capture("first");
    if (phase == "first") {
      if (pass != saved || pass->renders() != renders || !pixels.depth(scene, reference, true)) return false;
      return capture("reverse", 'R');
    }
    if (phase == "reverse") {
      if (pass == saved || !scene.reversed || !pixels.depth(scene, reference)) return false;
      saved = pass;
      renders = pass->renders();
      input.dispatch_pointer_button(MouseButton::left, true, right);
      input.dispatch_pointer_button(MouseButton::left, false, right);
      return capture("selection");
    }
    if (phase == "selection" || phase == "clip" || phase == "opacity" || phase == "menu") {
      if (pass != saved || pass->renders() != renders || scene.model.selected() != 2) return false;
      if (phase == "selection") return pixels.depth(scene, reference) && capture("clip", 'C');
      if (phase == "clip") {
        background = pixels.at(right);
        return scene.clipped && background[3] && background[2] < 120 && background[0] < 90 &&
               close(pixels.at(left), reference[0]) && capture("opacity", 'V');
      }
      if (phase == "opacity") {
        dim = pixels.at(left);
        return scene.faded && close(background, pixels.at(right)) && dim[2] > background[2] + 25 &&
               dim[2] + 20 < reference[0][2] && capture("menu", 'M');
      }
      const auto p = pixels.at({scene.popover.origin.x + 10, scene.popover.origin.y + 119});
      if (!scene.menu || !p[3] || p[2] < background[2] + 20 || p[2] <= p[0]) return false;
      for (char key : std::string_view("MCV")) input.dispatch_keystroke({.key_code = unsigned(key)});
      return capture("inset", 'I');
    }
    if (phase == "inset") {
      if (!scene.inset || scene.menu || scene.clipped || scene.faded || pass == saved ||
          !pixels.depth(scene, reference)) return false;
      saved = pass;
      for (int i = 0; i < 3; ++i) input.dispatch_keystroke({.key_code = 38});
      return capture("orbit");
    }
    if (phase == "orbit") {
      if (pass == saved || scene.model.camera().pitch < .3F || !pixels.tilted(scene)) return false;
      saved = pass;
      return capture("reset", 36);
    }
    if (phase == "reset" && pass != saved && !scene.model.selected() && scene.model.camera().pitch == 0 &&
        pixels.depth(scene, reference)) phase = "done";
    return false;
  }
};
} // namespace

int main(int argc, char** argv) {
  Probe probe{};
  probe.churn.enabled = argc == 3 && std::string_view(argv[2]) == "--stress";
  const std::string_view name = argc == 2 || probe.churn.enabled ? argv[1] : "";
  if (name == "dx12") probe.backend = RendererBackend::dx12;
  else if (name == "vulkan") probe.backend = RendererBackend::vulkan;
  else if (name == "metal") probe.backend = RendererBackend::metal;
  else { std::cerr << "Expected lab_scene3d_probe dx12|vulkan|metal [--stress]\n"; return 2; }
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  configure_probe_loop(options);
  options.window = WindowOptions{}.title("scene3d.orbit").size(840, 580).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    cx.runtime.set_error_callback([](const cgpui::Error& e) { std::cerr << "scene3d: " << e.message << '\n'; });
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!probe.step(frame)) stop_probe(frame);
    });
  };
  const auto result = app->run(probe.scene, [](const auto& surface) { return create_renderer(surface); }, options);
  if (!result && probe.phase == "done") {
    std::cout << "scene3d.orbit backend=" << name << " input=injected depth=ok idle_reuse=ok"
              << " selection=ok clip=ok opacity=ok menu=ok resize=ok orbit=ok reset=ok frames=" << probe.frames << '\n';
    return 0;
  }
  std::cerr << "scene3d.orbit failed result=" << result << " phase=" << probe.phase << " frames=" << probe.frames
            << " ready=" << probe.scene.ready << " renders=" << probe.scene.model.pass()->renders()
            << " reuses=" << probe.scene.model.pass()->reuses() << '\n';
  return 4;
}

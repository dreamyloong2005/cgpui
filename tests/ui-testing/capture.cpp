// Opt-in native pixel check. The key is injected through the root test context, not the OS.
#include "cgpui/prelude.hpp"
#include "cgpui/testing/locator.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "../support/native_probe_frames.hpp"
#include "../support/native_probe_loop.hpp"
#include "../support/native_probe_surface.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <memory>
#include <string_view>

namespace {
using namespace cgpui;
using namespace cgpui::testing;
using Verdict = native_probe::Result;
using Pixel = std::array<int, 4>;
constexpr Pixel red{255, 0, 0, 255}, blue{0, 0, 255, 255}, green{0, 255, 0, 255};

bool sample(const CaptureTicket& ticket, Point point, Pixel expected) {
  const auto viewport = ticket.frame()->viewport;
  const auto pixels = ticket.pixels();
  if (!contains(Rect{{}, viewport}, point)) return false;
  const auto value = pixels->pixel_rgba8(
      static_cast<std::uint32_t>(point.x * pixels->width / viewport.width),
      static_cast<std::uint32_t>(point.y * pixels->height / viewport.height));
  if (!value) return false;
  for (int i = 0; i < 4; ++i) {
    if (std::abs(int((*value)[i]) - expected[i]) > 2) {
      std::cerr << "pixel mismatch at " << point.x << ',' << point.y
                << " channel " << i << ": " << int((*value)[i]) << " != " << expected[i] << '\n';
      return false;
    }
  }
  return true;
}

std::optional<ElementId> verify(const CaptureTicket& ticket, WindowRuntimeId window,
                                RendererBackend backend, Pixel background, bool advanced,
                                std::string_view system) {
  const auto frame = ticket.frame();
  if (!frame || !ticket.pixels() || frame->key.window != window ||
      frame->key != ticket.id().earliest || frame->backend.backend != backend ||
      frame->statistics.present_count != 1 || !sample(ticket, {8, 8}, background)) return {};
  const auto slider = locate(*frame, {.key_path = {"demo/slider"}}).unique();
  const auto bar = locate(*frame, {.key_path = {"demo/bar"}}).unique();
  if (!slider || !bar) return {};
  const auto& control = frame->nodes[slider->index];
  const auto bounds = frame->nodes[bar->index].bounds;
  if (!bounds || bounds->size.width != 100 || bounds->size.height != 20 ||
      control.value != (advanced ? "75%" : "25%") || (advanced && !control.focused)) return {};
  const auto [x, y] = bounds->origin;
  if (!sample(ticket, {x + 10, y + 10}, green) ||
      !sample(ticket, {x + 60, y + 10}, advanced ? green : blue)) return {};
  std::cout << "window=" << window.value << " seq=" << frame->key.present_sequence
            << " dpi=" << frame->scale.value << " size=" << ticket.pixels()->width
            << 'x' << ticket.pixels()->height << " slider=" << control.value
            << " pixel(60,10)=" << (advanced ? "green" : "blue")
            << " backend=" << native_probe::backend_name(frame->backend.backend) << " system=" << system
            << " software=" << frame->backend.software_adapter << " " << frame->backend.adapter_name << '\n';
  return control.element_id;
}

struct Run {
  std::unique_ptr<FrameObserver> observer;
  native_probe::Frames frames;
  WindowRuntimeId root, child;
  CaptureTicket first, second, changed;
  std::string_view system;
  bool injected = false;

  bool valid_tickets() const {
    for (const auto* ticket : {&first, &second, &changed}) {
      if (ticket == &changed && !injected) continue;
      if (ticket->status() != CaptureStatus::ready && ticket->status() != CaptureStatus::pending) {
        std::cerr << "capture " << ticket->id().request << " status=" << int(ticket->status()) << '\n';
        return false;
      }
    }
    return true;
  }

  Verdict step(const ViewContext& cx, RendererBackend backend) {
    if (system.empty()) {
      if (cx.window_runtime_id != root) return Verdict::pending;
      system = native_probe::system_of(cx, root);
      if (system.empty() || native_probe::system_of(cx, child) != system) return Verdict::failed;
      first = observer->request_capture(cx.runtime, root);
      second = observer->request_capture(cx.runtime, child);
    }
    if (!valid_tickets()) return Verdict::failed;
    if (!injected && cx.window_runtime_id == root && first.status() == CaptureStatus::ready) {
      auto id = verify(first, root, backend, red, false, system);
      if (!id || first.frame() != observer->latest(root)) return Verdict::failed;
      cx.test_context().focus(*id);
      cx.test_context().dispatch_keystroke(KeyboardKey{.key_code = 39});
      changed = observer->request_capture(cx.runtime, root);
      injected = true;
      // The child can finish or invalidate its ticket during key dispatch.
      if (!valid_tickets()) return Verdict::failed;
    }
    if (!injected || changed.status() != CaptureStatus::ready || second.status() != CaptureStatus::ready)
      return Verdict::pending;
    if (first.id().request == second.id().request || !changed.frame() || !second.frame() ||
        changed.frame()->key.present_sequence <= first.frame()->key.present_sequence ||
        !native_probe::same_device(first.frame()->backend, changed.frame()->backend) ||
        !native_probe::same_device(first.frame()->backend, second.frame()->backend) ||
        !verify(changed, root, backend, red, true, system) ||
        !verify(second, child, backend, blue, false, system)) return Verdict::failed;
    return Verdict::passed;
  }
};
} // namespace

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const std::string_view requested = argv[1];
  const auto backend = requested == "dx12" ? RendererBackend::dx12 :
      requested == "vulkan" ? RendererBackend::vulkan :
      requested == "metal" ? RendererBackend::metal : RendererBackend::unknown;
  if (backend == RendererBackend::unknown) return 2;
  auto app = Application::create();
  if (!app) return 3;
  lab::Progress scene;
  Run run;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("Capture - Red").size(400, 240).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    run.root = cx.runtime.root_window_runtime_id();
    run.child = cx.open_window(WindowOptions{}.title("Capture - Blue").size(400, 240),
                               std::make_unique<lab::Progress>()).runtime_id;
    cx.set_window_theme(run.root, Theme{}.set_color(theme_token("demo.surface"), {1, 0, 0, 1}));
    cx.set_window_theme(run.child, Theme{}.set_color(theme_token("demo.surface"), {0, 0, 1, 1}));
    run.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& context) {
      if (run.frames.finished_now([&] { return run.step(context, backend); }))
        native_probe::stop_platform_probe(context.application);
    });
  };
  native_probe::configure_probe_loop(options);
  const int status = app->run(scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return !status && run.frames.passed() && run.first.pixels()->valid() &&
      !run.observer->latest(run.root) && !run.observer->latest(run.child) ? 0 : 4;
}

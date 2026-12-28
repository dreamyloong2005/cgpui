// Opt-in tests/ci/live_effect_probe.py: native captures, runtime-injected input only.
#include "../../examples/inspector/session.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "cgpui/prelude.hpp"
#include "../support/native_probe_loop.hpp"
#if defined(_WIN32)
#include "../support/win32_desktop_test_support.hpp"
#endif
#include "shader_arguments.hpp"
#include "shader_capture.hpp"
#include "shader_rejection.hpp"
#include "shader_timeline.hpp"
#include "shader_async.hpp"
#include <chrono>
#include <iostream>

namespace {
using namespace cgpui;
using Clock = std::chrono::steady_clock;
using namespace shader_probe;
struct Probe {
  inspector::Session session;
  RendererBackend backend;
  std::string_view system;
  RendererBackendInfo device;
  Step step = initial;
  CaptureTicket a, b;
  std::uint64_t previous = 0, last_invocation = 0;
  EffectHandle program;
  WindowRuntimeId replacement;
  TimerId timer;
  Clock::time_point deadline;
  bool success = false, reject_target = false;
  int remaining = 0;

  bool isolate(const ViewContext& cx) {
    auto& observer = *session.observer;
    if (b.status() == CaptureStatus::pending) return true;
    const auto old = session.other;
    if (!replacement.value) {
      auto scene = std::make_unique<lab::Progress>();
      scene->set_effect(session.effect);
      auto opened = cx.app_context().try_open_window(WindowOptions{}.title("Progress C").size(400, 240),
                                                      std::move(scene));
      if (!opened) return false;
      replacement = opened->runtime_id;
      const auto* retiring = cx.runtime.window_runtime_record(old);
      if (!retiring || !retiring->window) return false;
      retiring->window->request_close();
      // Wayland may not expose C: paint once before requesting its readback.
      Window(cx.runtime, replacement).request_render();
      return true;
    }
    if (Window(cx.runtime, old).active() || !observer.latest(replacement)) return true;
    if (system_of(cx, replacement) != system || system_of(cx, session.root) != system) return false;
    if (observer.latest(old) || observer.request_capture(cx.runtime, old).status() != CaptureStatus::unavailable)
      return false;
    if (!a.id().request) a = observer.request_capture(cx.runtime, replacement);
    if (a.status() == CaptureStatus::pending) return true;
    // Retained B is still at 75%; C is a distinct ticket and starts at 25%.
    const auto frame = a.frame();
    if (!frame || !a.pixels() || !b.frame() || b.frame()->key.window != old ||
        frame->key.window != replacement || a.id() == b.id() || frame->resource_revision != previous ||
        !same_device(device, frame->backend) || !same_device(device, b.frame()->backend) ||
        frame->nodes.size() != 3 || !frame->nodes[1].bounds ||
        frame->nodes[2].value != "25%" || frame->statistics.effect_command_count != 1 ||
        !verify(b, old, backend, fixed, false, previous)) return false;
    auto [x, y] = frame->nodes[1].bounds->origin;
    if (!matches(a, {x + 60, y + 10}, blue)) return false;
    // Deliberately ask for a red 8x8 region inside the blue track.
    std::cout << "diff " << frame->key.window.value << ' ' << frame->key.present_sequence
              << ' ' << previous << ' ' << frame->scale.value << ' ' << a.pixels()->width << ' '
              << a.pixels()->height << ' ' << int(a.pixels()->encoding) << ' ';
    constexpr auto hex = "0123456789abcdef";
    for (int j = 6; j < 14; ++j) for (int i = 56; i < 64; ++i) {
      const auto rgba = pixel(a, {x + i, y + j});
      if (!rgba) return false;
      for (auto v : *rgba) std::cout << hex[v / 16] << hex[v % 16];
    }
    std::cout << std::endl;
    success = true;
    return false;
  }

  bool tick(const ViewContext& cx) {
    if (Clock::now() > deadline) return false;
    const auto* live = session.live_progress();
    if (!live || !session.observer) return true;
    if (step == isolated && !remaining) return isolate(cx);
    const auto revision = live->revision();
    if (step == broken) {
      if (revision != 3 || revision != previous || live->effect() != program) return false;
      if (!live->error()) return true;
      if (!Window(cx.runtime, session.root).active() || !Window(cx.runtime, session.other).active() ||
          !expected_rejection(reject_target, *live->error(), backend, session.root, session.other)) return false;
    } else if (step != key && revision == previous) return true;
    else if (live->error() || revision < previous || !session.effect) return false;
    const auto& observer = *session.observer;
    const auto root = observer.latest(session.root), other = observer.latest(session.other);
    if (!root || !other || root->resource_revision != revision || other->resource_revision != revision ||
        session.ticket.status() == CaptureStatus::pending) return true;
    if (system.empty()) {
      system = system_of(cx, session.root);
      if ((system == "cocoa") != (backend == RendererBackend::metal)) return false;
      device = root->backend;
    }
    if (system.empty() || system_of(cx, session.root) != system || system_of(cx, session.other) != system ||
        system_of(cx, session.tool) != system ||
        !same_device(device, root->backend) || !same_device(device, other->backend)) return false;
    if (step == isolated) {
      if (root->backend.backend != backend || other->backend.backend != backend ||
          root->statistics.effect_command_count != 1 || other->statistics.effect_command_count != 1 ||
          !root->nodes.at(2).focused || root->nodes.at(2).value != "75%" ||
          program == session.effect) return false;
      previous = revision;
      program = session.effect;
      std::cout << "present " << revision << ' ' << root->key.present_sequence << ' '
                << other->key.present_sequence << std::endl;
      deadline = Clock::now() + std::chrono::seconds(30);
      if (!--remaining) b = session.observer->request_capture(cx.runtime, session.other);
      return true;
    }
    if (step == key && root->nodes.at(2).value != "75%") return true;
    if (!a.id().request) {
      a = session.observer->request_capture(cx.runtime, session.root);
      b = session.observer->request_capture(cx.runtime, session.other);
    }
    if (a.status() == CaptureStatus::pending || b.status() == CaptureStatus::pending) return true;
    if (!verify(a, session.root, backend, step, true, revision) ||
        !verify(b, session.other, backend, step, false, revision)) return false;
    if ((step == gap || step == key || step == broken) && program != session.effect) return false;
    if ((step == changed || step == fixed) && program == session.effect) return false;
    const auto& info = a.frame()->backend;
    if (!same_device(device, info) || !same_device(device, b.frame()->backend)) return false;
    if (session.timeline.active() != (remaining == 0) || session.timeline.paused()) return false;
    if (!remaining && !trace_matches(session, step, *a.frame(), *b.frame(), reject_target)) {
      std::cerr << "Timeline missing expected frame, dispatch or reload record\n";
      return false;
    }
    if (!remaining && !paired_requests(session, timer, revision, last_invocation)) {
      std::cerr << "Timeline missing paired timer requests for r" << revision << '\n';
      return false;
    }
    if (reject_target && step == broken) std::cout << "rejection revision=4 active=3 reason=missing-target\n";
    std::cout << "step " << int(step) << " revision=" << revision << " frame="
              << a.frame()->key.present_sequence << " other_frame=" << b.frame()->key.present_sequence
              << " system=" << system << " pixels=ok attribution=ok trace="
              << (session.timeline.active() ? "ok" : "off") << " software="
              << info.software_adapter << " " << info.adapter_name << std::endl;
    if (step == initial) {
      cx.test_context().focus(*a.frame()->nodes[2].element_id);
      cx.test_context().dispatch_keystroke(KeyboardKey{.key_code = 39});
    }
    previous = revision;
    program = session.effect;
    a = {};
    if (step != fixed) b = {};
    step = Step(int(step) + 1);
    deadline = Clock::now() + std::chrono::seconds(30);
    return true;
  }
};
} // namespace

int main(int argc, char** argv) {
  const auto args = shader_arguments(argc, argv);
  if (!args) return 2;
#if defined(_WIN32)
  cgpui_test::Win32DesktopTestLease desktop(cgpui_test::DesktopTestAccess::try_exclusive);
  if (!desktop.ready()) return 6;
#endif
  Probe probe;
  probe.backend = args->backend;
  probe.remaining = args->mode == ShaderMode::measure ? 50 : 0;
  probe.reject_target = args->mode == ShaderMode::reject_target;
  probe.session.watch_effect = true;
  probe.session.live_path = args->path;
  auto app = Application::create();
  if (!app) return 3;
  lab::Progress scene;
  scene.set_effect({}, true);
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("Progress A").size(400, 240).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.session.controls_locked = true;
    probe.session.attach(cx, false);
    if (!probe.remaining) probe.session.trace_control(inspector::TraceControl::open);
    probe.deadline = Clock::now() + std::chrono::seconds(30);
    probe.timer = cx.runtime.schedule_repeating_timer(10, [&](const ViewContext& tick) {
      if (!probe.tick(tick)) {
        (void)tick.runtime.cancel_timer(probe.timer);
        if (!probe.success) std::cerr << "Failed shader step " << int(probe.step) << " " << probe.session.live_status() << '\n';
        native_probe::stop_platform_probe(tick.application);
      }
    });
  };
  native_probe::configure_probe_loop(options);
  const int result = app->run(scene, [](const RenderSurfaceDescriptor& s) { return create_renderer(s); }, options);
  return !result && probe.success ? 0 : 4;
}

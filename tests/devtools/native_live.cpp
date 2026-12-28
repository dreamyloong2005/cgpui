// Exercise the inspector's actual watcher and timer. No direct calls to apply().
#include "../../examples/inspector/session.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "../../examples/component_lab/effect_file.hpp"
#include "live_fixture.hpp"
#include "live_saves.hpp"
#include "../support/native_probe_surface.hpp"
#include "../support/native_probe_loop.hpp"
#include "cgpui/prelude.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace {
using namespace cgpui;
using Clock = std::chrono::steady_clock;
using Pixel = std::array<int, 4>;
constexpr Pixel red{255, 0, 0, 255}, green{0, 255, 0, 255}, white{255, 255, 255, 255};
constexpr Pixel blue{0, 0, 255, 255}, black{0, 0, 0, 255};

bool pixel(const CaptureTicket& ticket, Point logical, Pixel expected) {
  const auto viewport = ticket.frame()->viewport;
  const auto pixels = ticket.pixels();
  if (!pixels || !contains(Rect{{}, viewport}, logical)) return false;
  const auto value = pixels->pixel_rgba8(
      static_cast<std::uint32_t>(logical.x * pixels->width / viewport.width),
      static_cast<std::uint32_t>(logical.y * pixels->height / viewport.height));
  if (!value) return false;
  for (int i = 0; i < 4; ++i) if (std::abs(int((*value)[i]) - expected[i]) > 2) return false;
  return true;
}

enum class Step { initial, edited, rejected, fixed, removed, timing };

struct Probe {
  live_test::Fixture fixture;
  inspector::Session session;
  RendererBackend backend;
  RendererBackendInfo device;
  TimerId timer;
  Step step = Step::initial;
  std::uint64_t previous = 0;
  CaptureTicket a, b;
  bool success = false, measure = false;
  Clock::time_point saved, deadline;
  std::vector<long long> readings;

  bool verify(const CaptureTicket& ticket, bool primary, std::uint64_t revision) const {
    const auto frame = ticket.frame();
    if (!frame || !native_probe::same_device(device, frame->backend) || frame->resource_revision != revision ||
        frame->statistics.effect_command_count != (session.effect ? 1u : 0u) ||
        frame->key.window != (primary ? session.root : session.other) || frame->nodes.size() != 3)
      return false;
    const auto& bar = frame->nodes[1];
    const auto& slider = frame->nodes[2];
    const bool changed = step == Step::edited || step == Step::rejected;
    const float gap = changed ? 20 : step == Step::fixed ? 12 : 10;
    const auto surface = changed ? green : step == Step::fixed ? blue : black;
    if (slider.key != "demo/slider" || slider.value != "75%" || (primary && !slider.focused) ||
        !slider.bounds || slider.bounds->origin.y != frame->viewport.height / 2 + 18 + (primary ? gap : 4) ||
        slider.bounds->size.width != (changed ? 128 : 200) ||
        slider.bounds->origin.x != (frame->viewport.width - slider.bounds->size.width) / 2 ||
        bar.key != "demo/bar" || !bar.bounds || bar.bounds->size.width != 100 ||
        bar.bounds->size.height != 20) return false;
    const auto origin = bar.bounds->origin;
    return pixel(ticket, {8, 8}, primary ? surface : white) &&
           pixel(ticket, {origin.x + 60, origin.y + 10}, changed ? red : green) &&
           pixel(ticket, {origin.x + 90, origin.y + 10}, changed ? white : blue);
  }

  void save(std::string_view text) {
    saved = Clock::now();
    fixture.replace(text);
    deadline = saved + std::chrono::seconds(5);
  }

  bool tick(const ViewContext& cx) {
    if (Clock::now() > deadline || session.timeline.active()) return false;
    const auto* live = session.live_progress();
    if (!live) return true;
    auto& observer = *session.observer;
    const auto revision = live->revision();
    auto frame = observer.latest(session.root);
    if (step == Step::initial) {
      if (!frame || session.ticket.status() == CaptureStatus::pending) return true;
      if (frame->nodes.size() != 3 || !frame->nodes[2].element_id ||
          frame->nodes[2].value != "25%") return false;
      const auto system = native_probe::system_of(cx, session.root);
      device = frame->backend;
      if (device.backend != backend || system.empty() || native_probe::system_of(cx, session.other) != system ||
          native_probe::system_of(cx, session.tool) != system) return false;
      std::cout << "adapter=" << device.adapter_name << " software=" << device.software_adapter
                << " system=" << system << " backend=" << native_probe::backend_name(device.backend)
                << " effects=" << bool(session.effect) << '\n';
      cx.test_context().focus(*frame->nodes[2].element_id);
      cx.test_context().dispatch_keystroke(KeyboardKey{.key_code = 39});
      step = Step::edited;
      save(live_test::narrow);
      return true;
    }
    if (step == Step::rejected) {
      if (revision != previous) return false;
      if (!live->error()) return true;
    } else if (revision == previous) return true;
    else if (live->error() || revision < previous) return false;

    const auto other = observer.latest(session.other);
    if (!frame || !other || frame->resource_revision != revision ||
        other->resource_revision != revision) return true;
    if (!native_probe::same_device(device, frame->backend) || !native_probe::same_device(device, other->backend))
      return false;
    if (step == Step::timing) {
      const auto us = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - saved).count();
      if (frame->nodes.at(2).value != "75%" || !frame->nodes.at(2).focused) return false;
      readings.push_back(us);
      std::cout << "sample=" << readings.size() << " revision=" << revision << " us=" << us
                << " frame=" << frame->key.present_sequence << " other_frame=" << other->key.present_sequence << '\n';
      if (readings.size() == 50) {
        std::ranges::sort(readings);
        std::cout << "two-window observed p50_us=" << readings[24] << " p95_us=" << readings[47] << '\n';
        success = true;
        return false;
      }
      previous = revision;
      save(readings.size() % 2 ? live_test::fixed : live_test::edited);
      return true;
    }
    if (a.status() == CaptureStatus::unavailable) {
      a = observer.request_capture(cx.runtime, session.root);
      b = observer.request_capture(cx.runtime, session.other);
      if (a.status() == CaptureStatus::unavailable || b.status() == CaptureStatus::unavailable)
        return false;
    }
    if (a.status() == CaptureStatus::pending || b.status() == CaptureStatus::pending) return true;
    if (!verify(a, true, revision) || !verify(b, false, revision)) return false;
    // Saving a live resource must not silently replace the inspector's historical screenshot.
    const auto label = session.live_status();
    if (!session.ticket.frame() || session.ticket.frame()->resource_revision != 0 ||
        !label.starts_with("Live r" + std::to_string(revision) + " ") ||
        !label.contains(step == Step::rejected ? "expected #RRGGBB" : "Snapshot r0")) return false;
    std::cout << "phase=" << int(step) << " revision=" << revision << " two windows=ok"
              << " focus=ok slider=75% pixels=ok error=" << bool(live->error())
              << " width=" << a.frame()->nodes[2].bounds->size.width << std::endl;
    previous = revision;
    a = b = {};
    if (step == Step::edited) { step = Step::rejected; save(live_test::broken); }
    else if (step == Step::rejected) { step = Step::fixed; save(live_test::fixed); }
    else if (step == Step::fixed) {
      step = Step::removed;
      if (!std::filesystem::remove(fixture.file)) return false;
      deadline = Clock::now() + std::chrono::seconds(5);
    } else if (measure) {
      std::cout << "baseline revision=" << revision << " frame=" << frame->key.present_sequence
                << " other_frame=" << other->key.present_sequence << " trace=off" << std::endl;
      step = Step::timing;
      save(live_test::edited);
    } else { success = true; return false; }
    return true;
  }
};
} // namespace

int main(int argc, char** argv) {
  if (argc < 2 || argc > 4) return 2;
  const std::string_view name = argv[1];
  Probe probe;
  probe.measure = argc == 3 && std::string_view(argv[2]) == "--measure";
  probe.backend = name == "dx12" ? RendererBackend::dx12 : name == "vulkan" ?
      RendererBackend::vulkan : name == "metal" ? RendererBackend::metal : RendererBackend::unknown;
  if (probe.backend == RendererBackend::unknown || (argc == 3 && !probe.measure)) return 2;
  if (argc == 4) {
    if (std::string_view(argv[2]) != "--effect") return 2;
    auto program = lab::load_effect(argv[3]);
    if (!program) { std::cerr << program.error().message << '\n'; return 2; }
    probe.session.effect = *program;
  }
  auto app = Application::create();
  if (!app) return 3;
  lab::Progress scene;
  scene.set_effect(probe.session.effect);
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("Live probe").size(400, 240).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    cx.set_app_theme(Theme{}.set_color(theme_token("demo.surface"), {0, 0, 0, 1}));
    probe.session.live_path = probe.fixture.file;
    probe.session.controls_locked = true;
    probe.session.attach(cx, false);
    cx.set_window_theme(probe.session.other, Theme{}.set_color(theme_token("demo.surface"), {1, 1, 1, 1})
                                                   .set_spacing(theme_token("demo.gap"), 4));
    probe.deadline = Clock::now() + std::chrono::seconds(10);
    probe.timer = cx.runtime.schedule_repeating_timer(10, [&](const ViewContext& tick) {
      if (!probe.tick(tick)) {
        // The runtime may fire overdue intervals before the platform processes quit().
        (void)tick.runtime.cancel_timer(probe.timer);
        if (!probe.success) std::cerr << name << " failed phase=" << int(probe.step) << '\n';
        native_probe::stop_platform_probe(tick.application);
      }
    });
  };
  native_probe::configure_probe_loop(options);
  const int status = app->run(scene, [](const RenderSurfaceDescriptor& s) { return create_renderer(s); }, options);
  return !status && probe.success && probe.readings.size() == (probe.measure ? 50u : 0u) ? 0 : 4;
}

// Explicit opt-in only. Uses the real default endpoint with gain fixed at zero.
#include <iostream>
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
#include "../../examples/media/scene.hpp"
#include "probe_frames.hpp"
#include "probe_launch.hpp"
#include "probe_loop.hpp"
#ifdef _WIN32
#include "probe_window.hpp"
#else
#include "probe_output.hpp"
#endif
#include "cgpui/prelude.hpp"

#include <string_view>

namespace {
using namespace cgpui;
using namespace cgpui::media;
using namespace std::chrono_literals;
#ifdef _WIN32
using lab::media::probe::WindowCycle;
#else
using WindowCycle = lab::media::probe::OutputCycle;
#endif

struct Probe {
  lab::media::Scene scene;
  std::optional<RendererBackend> backend;
  bool mjpeg = false;
  std::unique_ptr<FrameObserver> observer;
  CaptureTicket ticket;
  lab::media::probe::Measurements measurements;
  WindowCycle window;
  std::string_view phase = "initial";
  std::uint64_t generation = 0, played = 0;
  std::size_t uploads = 0;
  unsigned frames = 0;

  bool step(const ViewContext& cx) {
    ++frames;
    if (window.transitioning()) return frames <= 3000;
    const auto frame = observer->latest(cx.window_runtime_id);
    if (!frame || !scene.ready || frames > 3000 || (backend && *backend != frame->backend.backend)) return false;
#ifndef _WIN32
    if (!window.observe(cx, frame->backend)) return false;
#endif
    auto& player = scene.player;
    const auto& s = player.playback();
    const auto& m = s.metrics;
    if (s.error || s.phase == Phase::failed || m.peak_buffers > output_slots || m.peak_video_bytes > 64 * 1024 * 1024)
      return false;
    if (phase == "closing") return window.close(cx, s);
    if (!s.muted || s.volume != 0 || s.phase == Phase::ended) return false;
    if (s.phase == Phase::opening || s.phase == Phase::buffering) return true;
    const auto box = player.video_bounds();
    if (!lab::media::probe::valid_frame(s, box, mjpeg)) return false;
    const auto input = cx.test_context();
    const auto press = [&](unsigned code, std::string_view next) {
      phase = next;
      input.dispatch_keystroke({.key_code = code});
      cx.request_render();
      return true;
    };
    const auto capture = [&](std::string_view next) {
      phase = next;
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
      return true;
    };
    if (ticket.status() == CaptureStatus::pending) return true;
    if (phase == "initial") {
      const auto id = lab::media::probe::initial_controls(*frame);
      if (!id || s.phase != Phase::paused || s.position != 0us || m.played || !player.uploads()) return false;
      generation = s.generation;
      input.focus(*id);
      return capture("first");
    }
    if (phase == "first") {
      const auto node = std::ranges::find(frame->nodes, "Media player", &NodeSample::name);
      if (node == frame->nodes.end() || !node->focused || (mjpeg && s.frame->pts != 0us) ||
          !lab::media::probe::timecode(ticket, box, false, mjpeg)) return false;
      return press(32, "playing");
    }
    if (phase == "playing") {
      if (s.generation != generation || !s.wants_play) return false;
      if (s.phase != Phase::playing) return true;
      if (!measurements.record(s, frame->statistics.frame_time_ms)) return false;
      if (m.played < 72000 || measurements.difference.size() < 3) return true;
      return s.position >= 1s && press(32, "paused");
    }
    if (phase == "paused") {
      if (s.phase != Phase::paused) return true;
      if (s.wants_play || m.played < measurements.metrics.played) return false;
      played = m.played;
      uploads = player.uploads();
      phase = "idle";
      cx.request_render();
      return true;
    }
    if (phase == "window") {
      const auto result = window.step(cx, scene);
      if (result != WindowCycle::Result::complete) return result == WindowCycle::Result::pending;
      uploads = player.uploads();
      scene.session.close();
      phase = "closing";
      cx.request_render();
      return true;
    }
    if (s.phase != Phase::paused || s.wants_play) return false;
    if (phase == "idle") return m.played == played && player.uploads() == uploads && press(36, "rewind");
    if (phase == "rewind") {
      if (s.generation <= generation || s.position != 0us || s.frame->pts != 0us) return false;
      generation = s.generation;
      return press(39, "seek");
    }
    if (phase == "seek") {
      if (s.generation <= generation || std::chrono::abs(s.position - 1s) > 40ms ||
          std::chrono::abs(s.frame->pts - 1s) > 40ms) return false;
      uploads = player.uploads();
      return capture("second");
    }
    if (phase == "second") {
      if (player.uploads() != uploads || (mjpeg && s.frame->pts != 1s) ||
          !lab::media::probe::timecode(ticket, box, true, mjpeg)) return false;
      player.request_upload();
      phase = "reupload";
      cx.request_render();
      return true;
    }
    return phase == "reupload" && player.uploads() == uploads + 1 && press(32, "window");
  }
};
} // namespace

int main(int argc, char** argv) {
  lab::media::probe::Launch launch;
  if (!launch.load(argc, argv)) { launch.usage(); return 2; }
  Probe probe{lab::media::Scene(launch.file, launch.decode, launch.output), launch.backend, launch.mjpeg};
  probe.scene.session.set_volume(0);
  probe.scene.session.set_muted(true);
  auto app = Application::create();
  if (!app) { std::cerr << "Cannot initialize application\n"; return 3; }
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("media.sync").size(900, 660).to_descriptor();
  lab::media::probe::Loop loop;
  loop.configure(options, probe, [&](const ViewContext& frame) {
    if (!probe.window.verified() && !probe.step(frame)) loop.stop(frame);
  });
  const auto result = app->run(probe.scene, [](const auto& surface) { return create_renderer(surface); }, options);
  if (!result && !loop.failed && probe.window.verified() && launch.verified()) {
    probe.measurements.report(probe.uploads, probe.frames, probe.mjpeg);
    return 0;
  }
  const auto s = probe.scene.session.status();
  std::cerr << "media.sync failed result=" << result << " phase=" << probe.phase << " frames=" << probe.frames
            << " ready=" << probe.scene.ready << " transition=" << probe.window.transitioning()
            << " played=" << s.metrics.played << " error=" << (s.error ? static_cast<int>(*s.error) : -1) << '\n';
  return 4;
}
#else
int main() { std::cerr << "media.sync requires native Windows, Linux or macOS\n"; return 2; }
#endif

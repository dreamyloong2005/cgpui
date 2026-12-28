#pragma once

#include "../../examples/studio/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "probe_loop.hpp"
#include "cgpui/dock/persistence.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/renderer/scene_pass.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <string_view>
#include <utility>
#include <vector>

namespace studio_probe {
using namespace cgpui;
using namespace lab::studio;
using Clock = std::chrono::steady_clock;

inline double elapsed(Clock::time_point before) {
  return std::chrono::duration<double, std::milli>(Clock::now() - before).count();
}

inline const NodeSample* control(const FrameSample& f, std::string_view name) {
  for (const auto& n : f.nodes)
    if (n.role != AccessibilityRole::tab && n.name == name && n.focusable &&
        n.element_id && n.bounds && n.bounds->size.width > 0) return &n;
  return nullptr;
}

struct Probe {
  explicit Probe(Files files) : check_movie(!files.movie.empty()), panels(std::move(files)) {}
  const bool check_movie;
  Panels panels;
  lab::dock::Workspace workspace{lab::dock::native_desktop(), &panels};
  std::unique_ptr<lab::dock::Scene> main = lab::dock::make_workspace(workspace);
  std::unique_ptr<FrameObserver> observer;
  CaptureTicket capture;
  RendererBackend backend{};
  std::string_view system, phase = "start";
  std::string snapshot;
  RuntimeDiagnosticsSnapshot baseline;
  Clock::time_point start, switched;
  unsigned frames = 0;
  bool busy = false, stopped = false;
  std::vector<double> frame_times;
  std::uint64_t generation = 0, played = 0, document = 0;
  media::Time pts{};
  std::size_t images = 0, pages = 0, tiles = 0, visible = 0, deferred = 0, rounds = 0;

  bool press(const ViewContext& cx, unsigned key, std::string_view next, bool ctrl = true) {
    phase = next;
    switched = Clock::now();
    cx.test_context().dispatch_keystroke({.key_code = key, .modifiers = {.control = ctrl}});
    return true;
  }

  bool child(const ViewContext& cx, const FrameSample& frame);
  bool data(const ViewContext& cx, const FrameSample& frame);
  bool documents(const ViewContext& cx, const FrameSample& frame);
  bool journal(const ViewContext& cx, const FrameSample& frame);
  bool field(const ViewContext& cx, const FrameSample& frame);
  bool contention(const ViewContext& cx, const FrameSample& frame);

  void stop(const ViewContext& frame) {
    if (stopped) return;
    stopped = true;
    stop_loop(frame.application);
  }

  bool step(const ViewContext& cx) {
    if (++frames == 1) {
      const auto timer = cx.schedule_timer(60'000, [this](const ViewContext& frame) { stop(frame); });
      if (!timer.value) return false;
    }
    const auto frame = observer->latest(cx.window_runtime_id);
    if (frames > 1500 || !frame || backend != frame->backend.backend || !workspace.session.layout().valid() ||
        system != lab::dock::system_name(workspace.system) || !frame->backend.fallback_reason.empty()) return false;
    frame_times.push_back(frame->statistics.frame_time_ms);
    if (frame_times.back() > 100 && frame->statistics.renderer_frame) {
      const auto& t = frame->statistics.renderer_frame->timings;
      std::cout << "slow_frame=" << frames << " phase=" << phase << " total_ms=" << frame_times.back()
                << " pacing_ms=" << t.pacing_wait_nanoseconds / 1e6
                << " prep_ms=" << t.resource_preparation_nanoseconds / 1e6
                << " acquire_ms=" << t.image_acquisition_nanoseconds / 1e6
                << " record_ms=" << t.command_recording_nanoseconds / 1e6
                << " submit_ms=" << t.queue_submission_nanoseconds / 1e6
                << " present_ms=" << t.presentation_nanoseconds / 1e6 << std::endl;
    }
    const bool primary = cx.runtime.root_window_runtime_id() == cx.window_runtime_id;
    const bool floating = phase == "child" || phase == "changed";
    if (primary == floating) return true;
    if (floating) return child(cx, *frame);
    if (phase == "journal" || phase == "anchor" || phase == "period") return journal(cx, *frame);
    if (phase == "documents" || phase == "turn" || phase == "reopen") return documents(cx, *frame);
    if (phase == "field" || phase == "playing" || phase == "resumed") return field(cx, *frame);
    if (phase == "warm" || phase == "share" || phase == "capture" || phase == "idle")
      return contention(cx, *frame);
    return data(cx, *frame);
  }
};

} // namespace studio_probe

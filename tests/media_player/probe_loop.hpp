#pragma once

#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"
#if defined(__APPLE__)
#include "../support/native_probe_loop.hpp"
#endif

#include <iostream>
#include <memory>

namespace lab::media::probe {

// A timeout or failed frame must remain a failure if a redraw races with
// stopping the Cocoa run loop. Never rely on the process exit code alone.
struct Loop {
  bool failed = false;
  bool stopped = false;

  void stop(const cgpui::ViewContext& frame, bool ok = false) {
    if (stopped) return;
    stopped = true;
    if (!ok) failed = true;
#if defined(__APPLE__)
    native_probe::stop_platform_probe(frame.application);
#else
    frame.application.quit();
#endif
  }

  void configure(cgpui::AppRunnerOptions& options, auto& probe, auto tick, std::uint64_t timeout_ms = 30'000,
                 cgpui::ObservationLimits limits = {}) {
#if defined(__APPLE__)
    native_probe::configure_probe_loop(options);
#endif
    options.setup_context = [this, &probe, tick, timeout_ms, limits](cgpui::AppContext& cx) {
      cx.runtime.set_error_callback([this](const cgpui::Error& e) {
        failed = true;
        std::cerr << "media probe error: " << e.message << '\n';
      });
      probe.observer = std::make_unique<cgpui::FrameObserver>(cx.runtime, limits);
      if (!cx.runtime.schedule_timer(timeout_ms, [this](const auto& frame) { stop(frame); }).value)
        failed = true;
      cx.runtime.set_after_frame_callback([this, tick](const cgpui::ViewContext& frame) {
        if (stopped) return;
        if (failed) return stop(frame);
        tick(frame);
      });
    };
  }
};

} // namespace lab::media::probe

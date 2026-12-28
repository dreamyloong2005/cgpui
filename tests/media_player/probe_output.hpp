#pragma once

#include "../../examples/media/scene.hpp"
#include "../support/native_probe_surface.hpp"
#if defined(__APPLE__)
#include "../support/native_probe_loop.hpp"
#endif

#include <chrono>
#include <iostream>
#include <optional>
#include <variant>

namespace lab::media::probe {

// Exercise a live output replacement without depending on a compositor's
// minimization policy. This is not a device hotplug test.
class OutputCycle {
  using Context = cgpui::WindowRuntimeContext;
  using Playback = cgpui::media::Playback;
  using Phase = cgpui::media::Phase;
  using Time = cgpui::media::Time;

 public:
  enum class Result { pending, complete, failed };
  bool transitioning() const { return false; }
  bool verified() const { return resolved; }

  bool observe(const Context& cx, const cgpui::RendererBackendInfo& backend) {
#if defined(__APPLE__)
    if (!device) {
      device = backend;
      surface = cx.platform_window.native_surface();
    }
    return backend.backend == cgpui::RendererBackend::metal && !backend.software_adapter &&
           native_probe::same_device(*device, backend) && native_probe::system_of(surface) == "cocoa" &&
           same_window(cx);
#else
    (void)cx;
    return backend.fallback_reason.empty();
#endif
  }

  Result step(const Context& cx, Scene& scene) {
    const auto& s = scene.player.playback();
    if (!s.wants_play || !s.frame || !s.source || s.output_lost || s.rate != 1 ||
        s.metrics.played > s.metrics.submitted) return Result::failed;
    if (s.phase != Phase::playing || !s.metrics.played) return Result::pending;
    if (!source) {
#if !defined(__APPLE__)
      surface = cx.platform_window.native_surface();
#endif
      const auto system = native_probe::system_of(surface);
#if !defined(__APPLE__)
      if (system != "x11" && system != "wayland") return Result::failed;
#endif
      if (!same_window(cx)) return Result::failed;
      source = s.source;
      generation = s.generation + 1;
      uploads = scene.player.uploads();
      const auto before = s.position;
      cx.test_context().dispatch_keystroke({.key_code = 'O'});
      // The worker can advance between the last render and the command,
      // or even start the new endpoint before status() returns.
      const auto next = scene.session.status();
      if (next.source != source || next.generation != generation || !next.wants_play ||
          next.error || next.output_lost || !next.muted || next.volume != 0) return Result::failed;
      base = next.position - elapsed(next);
      if (base < before) return Result::failed;
      std::cout << "media.sync system=" << system << " output_key=O source=" << source
                << " generation=" << generation << " base_us=" << base.count() << '\n';
      cx.request_render();
      return Result::pending;
    }
    if (!same_window(cx) || s.source != source || s.generation != generation ||
        s.position != base + elapsed(s) || s.frame->pts > s.position || s.frame->pts < base)
      return Result::failed;
    if (elapsed(s) < std::chrono::milliseconds(250)) return Result::pending;
    if (s.frame->pts <= base || s.position >= s.frame->pts + s.frame->duration ||
        scene.player.uploads() <= uploads) return Result::failed;
    std::cout << "media.sync output_reopen=ok fresh_frame=ok pts_us=" << s.frame->pts.count()
              << " played=" << s.metrics.played << " uploads=" << scene.player.uploads()
              << " minimize=untested hotplug=untested\n";
    return Result::complete;
  }

  bool close(const Context& cx, const Playback& s) {
    if (s.phase != Phase::closed || s.source || s.frame || s.wants_play || !same_window(cx)) return false;
    if (requested) return true;
    requested = true;
    cx.runtime.set_close_requested_callback([this](const Context& next) {
      const auto request = next.platform_window.close_request_state();
      const bool valid = same_window(next) && request.pending &&
          request.source == cgpui::WindowCloseRequestSource::application;
#if defined(__APPLE__)
      // Accepting a Cocoa root close calls terminate: before main can verify
      // the run. Confirm a real cancellable request; stop the loop instead.
      const bool cancelled = next.cancel_window_close();
      const auto after = next.platform_window.close_request_state();
      resolved = valid && cancelled && same_window(next) && !after.pending && !after.accepted &&
          after.sequence == request.sequence && after.cancelled_count == request.cancelled_count + 1;
      native_probe::stop_platform_probe(next.application);
#else
      resolved = valid && next.accept_window_close();
#endif
    });
    cx.platform_window.request_close();
    return true;
  }

 private:
  static Time elapsed(const Playback& s) { return Time(s.metrics.played * 1'000'000 / 48'000); }

  bool same_window(const Context& cx) const {
    const auto state = cx.platform_window.lifecycle_state();
    if (cx.window_runtime_id != cx.runtime.root_window_runtime_id() ||
        !state.native_window_created || !state.initial_configure_complete) return false;
    const auto current = cx.platform_window.native_surface();
#if defined(__APPLE__)
    const auto* layer = std::get_if<cgpui::MetalSurfaceHandle>(&surface);
    const auto* other = std::get_if<cgpui::MetalSurfaceHandle>(&current);
    return layer && layer->layer && other && layer->layer == other->layer;
#else
    if (const auto* x = std::get_if<cgpui::X11SurfaceHandle>(&surface)) {
      const auto* other = std::get_if<cgpui::X11SurfaceHandle>(&current);
      return other && x->display == other->display && x->window == other->window;
    }
    const auto* w = std::get_if<cgpui::WaylandSurfaceHandle>(&surface);
    const auto* other = std::get_if<cgpui::WaylandSurfaceHandle>(&current);
    return w && other && w->display == other->display && w->surface == other->surface;
#endif
  }

#if defined(__APPLE__)
  std::optional<cgpui::RendererBackendInfo> device;
#endif
  cgpui::NativeSurfaceHandle surface{};
  std::uint64_t source = 0, generation = 0;
  std::size_t uploads = 0;
  Time base{};
  bool requested = false, resolved = false;
};

} // namespace lab::media::probe

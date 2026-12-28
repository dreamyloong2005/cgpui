#pragma once

#include "../../examples/media/scene.hpp"
#include "cgpui/platform/platform_application.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <chrono>
#include <iostream>
#include <variant>

namespace lab::media::probe {

class WindowCycle {
  using Context = cgpui::WindowRuntimeContext;
  using Display = cgpui::PlatformWindowDisplayState;
  using Playback = cgpui::media::Playback;
  using Phase = cgpui::media::Phase;
  using Clock = std::chrono::steady_clock;

 public:
  enum class Result { pending, complete, failed };
  bool transitioning() const { return transition; }
  bool verified() const { return accepted; }

  Result step(const Context& cx, Scene& scene) {
    const auto& s = scene.player.playback();
    if (!s.wants_play || !s.frame) return Result::failed;
    if (s.phase != Phase::playing || !s.metrics.played) return Result::pending;
    if (!hwnd) {
      const auto surface = cx.platform_window.native_surface();
      const auto* win = std::get_if<cgpui::Win32SurfaceHandle>(&surface);
      if (!win || !win->hwnd) return Result::failed;
      hwnd = win->hwnd;
      generation = s.generation;
      transition = true;
      std::cout << "media.sync before_minimize played=" << s.metrics.played << '\n';
      // ShowWindow synchronously dispatches resize. Leave the render callback
      // before minimizing, and don't rely on any paint while iconic.
      cx.defer([this, &scene](const Context& next) {
        if (!minimize(next, scene)) next.application.quit();
      });
      return Result::pending;
    }
    if (!display(cx, Display::normal) || !playing(s) || s.metrics.played < hidden_played ||
        s.frame->pts < hidden_pts) return Result::failed;
    if (s.metrics.played == hidden_played || s.frame->pts == hidden_pts) return Result::pending;
    if (scene.player.uploads() <= uploads) return Result::failed;
    std::cout << "media.sync restore=ok fresh_frame=ok pts_us=" << s.frame->pts.count()
              << " played=" << s.metrics.played << " uploads=" << scene.player.uploads() << '\n';
    return Result::complete;
  }

  bool close(const Context& cx, const Playback& s) {
    if (s.phase != Phase::closed || s.frame || s.wants_play || !display(cx, Display::normal)) return false;
    if (requested) return true;
    requested = true;
    cx.runtime.set_close_requested_callback([this](const Context& next) {
      const auto request = next.platform_window.close_request_state();
      accepted = display(next, Display::normal) && request.pending &&
          request.source == cgpui::WindowCloseRequestSource::application && next.accept_window_close();
    });
    cx.platform_window.request_close();
    return true;
  }

 private:
  bool display(const Context& cx, Display expected) const {
    const auto surface = cx.platform_window.native_surface();
    const auto* win = std::get_if<cgpui::Win32SurfaceHandle>(&surface);
    const auto state = cx.platform_window.lifecycle_state(); // Win32 reads IsIconic/IsZoomed.
    const bool same = cx.window_runtime_id == cx.runtime.root_window_runtime_id() && win && win->hwnd == hwnd;
    if (same && state.native_window_created && state.display_state == expected) return true;
    std::cerr << "media.sync display expected=" << int(expected) << " actual=" << int(state.display_state)
              << " same=" << same << " created=" << state.native_window_created << '\n';
    return false;
  }

  bool playing(const Playback& s) const {
    return s.generation == generation && s.phase == Phase::playing && !s.error && s.wants_play &&
           s.muted && s.volume == 0 && s.frame;
  }

  bool minimize(const Context& cx, Scene& scene) {
    if (!display(cx, Display::normal) || !cx.platform_window.request_display_state(Display::minimized) ||
        !display(cx, Display::minimized)) return false;
    const auto start = scene.session.status();
    if (!playing(start)) {
      std::cerr << "media.sync stopped on minimize phase=" << int(start.phase) << '\n';
      return false;
    }
    const auto since = Clock::now();
    // The Win32 runtime wakes via a threadpool timer + thread message even
    // without WM_PAINT. Allow one extra ms for the runtime's ms granularity.
    const auto played = start.metrics.played;
    const auto timer = cx.schedule_timer(251, [this, &scene, since, played, at = start.position](const Context& next) {
      const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - since);
      const auto s = scene.session.status(); // Worker snapshot, not the last rendered frame.
      if (elapsed.count() < 250 || !display(next, Display::minimized) || !playing(s) ||
          s.metrics.played <= played || s.position <= at) {
        std::cerr << "media.sync minimized clock check failed ms=" << elapsed.count()
                  << " from=" << played << " to=" << s.metrics.played << '\n';
        next.application.quit();
        return;
      }
      hidden_played = s.metrics.played;
      hidden_pts = s.frame->pts;
      uploads = scene.player.uploads();
      std::cout << "media.sync minimize=ok minimized_ms=" << elapsed.count()
                << " minimized_played_delta=" << hidden_played - played
                << " position_delta_us=" << (s.position - at).count() << " pts_us=" << hidden_pts.count() << '\n';
      if (!next.platform_window.request_display_state(Display::normal) || !display(next, Display::normal)) {
        next.application.quit();
        return;
      }
      transition = false;
      next.request_render();
    });
    std::cout << "media.sync minimized timer=" << timer.value << '\n';
    return timer.value != 0;
  }

  void* hwnd = nullptr;
  bool transition = false, requested = false, accepted = false;
  std::uint64_t generation = 0, hidden_played = 0;
  std::size_t uploads = 0;
  cgpui::media::Time hidden_pts{};
};

} // namespace lab::media::probe

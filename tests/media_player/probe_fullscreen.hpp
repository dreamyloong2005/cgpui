#pragma once

#include "../../examples/media/scene.hpp"
#include "caption_pixels.hpp"
#include "caption_surface.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace lab::media::probe {

class FullscreenCycle {
  using Display = cgpui::PlatformWindowDisplayState;
  using Size = cgpui::Size;
  enum class Step { initial, entering, capturing, restoring, done, failed };

 public:
  bool complete() const { return step == Step::done; }

  bool tick(const cgpui::ViewContext& cx, Scene& scene, cgpui::FrameObserver& observer, CaptionSurface& surface) {
    if (complete() || step == Step::failed) return false;
    const auto frame = observer.latest(cx.window_runtime_id);
    const auto state = cx.platform_window.lifecycle_state();
    const auto& player = scene.player;
    const auto& s = player.playback();
    if (!frame || !frame->backend.fallback_reason.empty() || !state.native_window_created ||
        !state.initial_configure_complete || state.close_requested) return fail("window");
    if (!scene.ready || !s.source || !s.frame || s.error || !s.muted || s.volume || s.wants_play ||
        s.phase != cgpui::media::Phase::paused || s.rate_pending || s.rate != 1.25F ||
        s.position != std::chrono::seconds(3) || s.frame->pts != s.position) return fail("playback");
    const auto size = frame->viewport;
    const auto pixels = cx.platform_window.state().framebuffer_size;
    if (step == Step::initial) {
      original = size;
      original_pixels = pixels;
      first = frame->key;
      source = s.source;
      generation = s.generation;
      uploads = player.uploads();
      video = s.frame;
      text = player.subtitle();
      if (state.display_state != Display::normal || !uploads || !text.contains('\n')) return fail("baseline");
    } else if (source != s.source || generation != s.generation || uploads != player.uploads() ||
               video != s.frame || text != player.subtitle() || first.window != frame->key.window ||
               first.generation != frame->key.generation || first.session != frame->key.session ||
               first.present_sequence >= frame->key.present_sequence) return fail("identity");

    const bool full = step == Step::entering || step == Step::capturing;
    if (step != Step::initial && !surface.settled(full)) {
      if (step == Step::capturing) return fail("transition during capture");
      return cx.schedule_timer(32, [](const auto& next) { next.request_render(); }).value != 0;
    }
    const auto expected = full ? Display::fullscreen : Display::normal;
    // X11 may acknowledge the request locally without ever being resized by
    // the window manager. Require the native framebuffer AND presented viewport.
    const auto matches = [&](Size actual, Size before) {
      if (full) return actual.width > before.width + 1 && actual.height > before.height + 1;
      return within_pixel(actual.width, before.width) && within_pixel(actual.height, before.height);
    };
    if (state.display_state != expected || !matches(size, original) || !matches(pixels, original_pixels)) {
      if (step == Step::capturing) return fail("lost fullscreen");
      if (!waiting) std::cerr << "media.fullscreen awaiting native resize: expected=" << int(expected)
          << " actual=" << int(state.display_state) << " viewport=" << size.width << 'x' << size.height
          << " framebuffer=" << pixels.width << 'x' << pixels.height << '\n';
      waiting = true;
      return true; // Wait for native configure; the enclosing probe fails on timeout.
    }
    if (!within_pixel(size.width * frame->scale.value, pixels.width) ||
        !within_pixel(size.height * frame->scale.value, pixels.height)) return fail("framebuffer scale");
#ifdef _WIN32
    if (!native_bounds(cx, full)) return fail("monitor bounds");
#endif
    const auto node = [&](std::string_view name) {
      return std::ranges::find(frame->nodes, name, &cgpui::NodeSample::name);
    };
    const auto root = node("Media player"), cue = node("Subtitle"), end = frame->nodes.end();
    if (root == end || !root->focused || cue == end || !cue->bounds || cue->value != text ||
        (node("Play") != end) == full || (node("Show controls") != end) != full ||
        (node("Hide subtitles") != end) == full) return fail("controls");
    const auto press = [&](unsigned key, Step next) {
      if (!surface.request(next == Step::entering)) return fail("unexpected fullscreen action");
      waiting = false;
      step = next;
      cx.test_context().dispatch_keystroke({.key_code = key});
      cx.request_render();
      return true;
    };
    std::cout << "media.fullscreen step=" << int(step) << " viewport=" << size.width << 'x' << size.height
              << " framebuffer=" << pixels.width << 'x' << pixels.height << '\n';
    if (step == Step::initial) return press('F', Step::entering);
    if (step == Step::restoring) {
      step = Step::done;
      std::cout << "media.fullscreen enter=ok aspect=ok captions=ok restore=ok extra_uploads=0\n";
      return false;
    }
    const auto box = player.video_bounds();
    if (!s.format.width || !s.format.height) return fail("format");
    const float k = std::min(size.width / s.format.width, size.height / s.format.height);
    if (!within_pixel(box.size.width, k * s.format.width) || !within_pixel(box.size.height, k * s.format.height) ||
        !within_pixel(box.origin.x, (size.width - box.size.width) / 2) ||
        !within_pixel(box.origin.y, (size.height - box.size.height) / 2)) return fail("video fit");
    if (step == Step::entering) {
      step = Step::capturing;
      ticket = observer.request_capture(cx.runtime, cx.window_runtime_id);
      return ticket.status() == cgpui::CaptureStatus::pending || fail("capture request");
    }
    if (ticket.status() == cgpui::CaptureStatus::pending) return true;
    if (ticket.status() != cgpui::CaptureStatus::ready || ticket.frame() != frame ||
        !caption_pixels(ticket, *cue->bounds, text, false, true)) return fail("caption pixels");
    ticket = {};
    return press(27, Step::restoring);
  }

 private:
  static bool within_pixel(float a, float b) { return std::abs(a - b) <= 1; }
  bool fail(std::string_view why) {
    std::cerr << "media.fullscreen failed step=" << int(step) << " reason=" << why
              << " capture=" << int(ticket.status()) << '\n';
    step = Step::failed;
    return false;
  }
#ifdef _WIN32
  bool native_bounds(const cgpui::ViewContext& cx, bool full) {
    const auto surface = cx.platform_window.native_surface();
    const auto* win = std::get_if<cgpui::Win32SurfaceHandle>(&surface);
    if (!win || !win->hwnd) return false;
    if (step == Step::initial) hwnd = static_cast<HWND>(win->hwnd);
    RECT rect{};
    if (win->hwnd != hwnd || !GetWindowRect(hwnd, &rect)) return false;
    if (step == Step::initial) windowed = rect;
    if (!full) return EqualRect(&rect, &windowed);
    MONITORINFO monitor{.cbSize = sizeof(MONITORINFO)};
    return GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL), &monitor) &&
           EqualRect(&rect, &monitor.rcMonitor) && !(GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_OVERLAPPEDWINDOW);
  }
  HWND hwnd = nullptr;
  RECT windowed{};
#endif
  Step step = Step::initial;
  bool waiting = false;
  Size original{}, original_pixels{};
  cgpui::FrameKey first{};
  cgpui::CaptureTicket ticket;
  std::uint64_t source = 0, generation = 0;
  std::size_t uploads = 0;
  std::shared_ptr<const cgpui::media::VideoFrame> video;
  std::string text;
};

} // namespace lab::media::probe

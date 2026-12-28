#pragma once

#include "cgpui/media/session.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "probe_mjpeg.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <optional>

namespace lab::media::probe {

inline bool valid_frame(const cgpui::media::Playback& s, cgpui::Rect box, bool mjpeg) {
  const auto& f = s.format;
  if (!s.frame || f.duration != std::chrono::seconds(6) || f.sample_rate != 48000 || f.channels != 2 ||
      !(box.size.width > 0 && box.size.height > 0)) return false;
  if (mjpeg)
    return f.width == 128 && f.height == 80 && s.frame->rgba.size() == 128 * 80 * 4 &&
           std::abs(box.size.width - box.size.height * 8 / 5) <= 1.5F;
  return f.width == 320 && f.height == 180 && std::abs(box.size.width - box.size.height * 16 / 9) <= 1.5F;
}

inline std::optional<cgpui::ElementId> initial_controls(const cgpui::FrameSample& frame) {
  const auto node = std::ranges::find(frame.nodes, "Media player", &cgpui::NodeSample::name);
  if (node == frame.nodes.end() || !node->focusable || !node->element_id) return {};
  for (const auto* name : {"Play", "Seek", "Unmute", "Volume"})
    if (std::ranges::find(frame.nodes, name, &cgpui::NodeSample::name) == frame.nodes.end()) return {};
  std::cout << frame.backend.adapter_name << " software=" << frame.backend.software_adapter
            << " scale=" << frame.scale.value << '\n';
  return node->element_id;
}

// Sample flat patches in display coordinates. The DIB probe checks hue
// ordering, while the MJPG probe checks the counter and transfer as well.
inline bool timecode(const cgpui::CaptureTicket& ticket, cgpui::Rect box, bool second, bool mjpeg) {
  const auto image = ticket.pixels();
  const auto frame = ticket.frame();
  if (!image || !frame || !image->valid() || frame->viewport.width <= 0 || frame->viewport.height <= 0)
    return false;
  const auto at = [&](unsigned u, unsigned v) -> std::optional<std::array<std::uint8_t, 4>> {
    const auto x = (box.origin.x + u * box.size.width / (mjpeg ? 128 : 320)) * image->width / frame->viewport.width;
    const auto y = (box.origin.y + v * box.size.height / (mjpeg ? 80 : 180)) * image->height / frame->viewport.height;
    if (!(x >= 0 && y >= 0 && x < image->width && y < image->height)) return {};
    return image->pixel_rgba8(static_cast<unsigned>(x), static_cast<unsigned>(y));
  };
  if (mjpeg) {
    const unsigned expected = second ? 25 : 0;
    if (!mjpeg_pixels(expected, at)) return false;
    std::cout << "media.sync mjpeg_readback=ok frame=" << expected << " size=128x80\n";
    return true;
  }
  const auto accent = at(28, 34), background = at(28, 145), pulse = at(280, 116);
  if (!accent || !background || !pulse) return false;
  const auto [r, g, b, a] = *accent;
  std::cout << "timecode_s=" << second << " rgb=" << +r << ',' << +g << ',' << +b << '\n';
  return a && (second ? r > g + 18 && g > b + 35 : g > b && b > r + 35) &&
         (*background)[2] < 130 && (*pulse)[0] > 230 && (*pulse)[1] > 230 && (*pulse)[2] > 230;
}

struct Measurements {
  cgpui::media::PlaybackMetrics metrics;
  std::vector<double> difference, render;

  bool record(const cgpui::media::Playback& s, double renderer_ms) {
    if (!s.frame || s.metrics.played < metrics.played || s.metrics.played > s.metrics.submitted) return false;
    metrics = s.metrics;
    if (metrics.played) {
      // During the initial uninterrupted run the output starts at PTS zero.
      const auto source_us = metrics.played * 1'000'000.0 / s.format.sample_rate;
      if (std::abs(source_us - s.position.count()) > 40'000) return false;
      // These are synchronized application snapshots for presented frames,
      // not measurements of acoustic delay or physical panel scanout.
      difference.push_back(std::abs((s.position - s.frame->pts).count()) / 1000.0);
      render.push_back(renderer_ms);
    }
    return true;
  }

  void report(std::size_t uploads, unsigned frames, [[maybe_unused]] bool mjpeg) {
    const auto p95 = [](auto& values) {
      std::ranges::sort(values);
      return values[(values.size() * 95 - 1) / 100];
    };
#ifdef _WIN32
    constexpr auto source = "decoder=MF output=XAudio";
#elif defined(__APPLE__)
    const auto source = mjpeg ? "decoder=AVI/MJPG output=CoreAudio" : "decoder=AVI output=CoreAudio";
#else
    const auto source = mjpeg ? "decoder=AVI/MJPG output=PulseAudio" : "decoder=AVI output=PulseAudio";
#endif
    if (metrics.output_starvations) std::cout << "media.sync output_starvations=" << *metrics.output_starvations << '\n';
    std::cout << "media.sync input=injected " << source << " muted=1 physical_sync=untested"
              << " play_pause=ok seek=ok focus=ok pixels=ok aspect=ok idle_uploads=0 reupload=ok close=ok"
#if defined(__APPLE__)
              << " backend=metal system=cocoa close_request=cancelled native_close=untested"
#else
              << " native_close=ok"
#endif
              << " played=" << metrics.played << " submitted=" << metrics.submitted
              << " peak_buffers=" << metrics.peak_buffers << " peak_video_bytes=" << metrics.peak_video_bytes
              << " decoded=" << metrics.decoded_video << " dropped=" << metrics.dropped_video
              << " underruns=" << metrics.underruns << " silence_frames=" << metrics.silence_frames
              << " trimmed_frames=" << metrics.trimmed_frames << " samples=" << difference.size()
              << " clock_pts_abs_p95_ms=" << p95(difference) << " renderer_p95_ms=" << p95(render)
              << " uploads=" << uploads << " frames=" << frames << std::endl;
  }
};

} // namespace lab::media::probe

#pragma once

#include "probe.hpp"
#include "probe_pixels.hpp"

namespace studio_probe {
using namespace std::chrono_literals;

inline bool Probe::field(const ViewContext& cx, const FrameSample& frame) {
  auto& map = panels.atlas.map;
  const auto pass = panels.object.model.pass();
  if (!panels.ready(islands) || !panels.ready(orbit) || !control(frame, "Map") || !control(frame, "3D scene") ||
      !pass || !pass->renders() || !map.visible_error().empty() || panels.owner(paper).value ||
      panels.book.reader.status().images.visible) return false;
  if (!map.visible_ready()) return true;
  const auto stats = map.stats();
  if (!map.last_tile_draws().exact || !stats.wakeups || !stats.uploads || stats.jobs.peak_active > 2 ||
      stats.peak_resident > 32 * 1024 * 1024) return false;
  const auto* player = control(frame, "Media player");
  const auto movie = panels.movie.status();
  if (!check_movie) {
    if (player || panels.ready(video) || panels.movie.ticking() || panels.movie.uploads() ||
        movie.phase != media::Phase::closed || movie.source || movie.wants_play) return false;
    if (phase == "resumed") return press(cx, '4', "reopen");
#if (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
    constexpr auto reason = "audio-not-authorized";
#else
    constexpr auto reason = "no-native-decoder";
#endif
    std::cout << "media=skipped reason=" << reason << " field_ready_ms=" << elapsed(switched)
              << " tile_uploads=" << stats.uploads << " scene_renders=" << pass->renders() << std::endl;
    return press(cx, '6', "warm");
  }
  if (!player || !panels.ready(video) || movie.error || !movie.muted || movie.volume ||
      movie.phase == media::Phase::ended) return false;
  if (movie.phase == media::Phase::opening || movie.phase == media::Phase::buffering) return true;
  if (!movie.format.channels || !movie.format.width || movie.format.duration < 2s) return false;
  if (phase == "field") {
    if (movie.phase != media::Phase::paused || movie.wants_play || movie.metrics.played) return false;
    if (!panels.movie.uploads()) return panels.movie.ticking();
    std::cout << "field_ready_ms=" << elapsed(switched) << " tile_uploads=" << stats.uploads
              << " scene_renders=" << pass->renders() << std::endl;
    generation = movie.generation;
    images = panels.movie.uploads();
    cx.test_context().focus(*player->element_id);
    return press(cx, 32, "playing", false);
  }
  if (movie.generation != generation || !movie.wants_play || !panels.movie.ticking()) return false;
  if (movie.phase != media::Phase::playing || !movie.frame || movie.metrics.played <= played ||
      movie.frame->pts < pts + 160ms || panels.movie.uploads() <= images) return true;
  std::cout << "media=" << phase << " muted=1 played=" << movie.metrics.played
            << " pts_us=" << movie.frame->pts.count() << " uploads=" << panels.movie.uploads()
            << " dropped=" << movie.metrics.dropped_video << " underruns=" << movie.metrics.underruns << std::endl;
  played = movie.metrics.played;
  if (phase == "resumed") return press(cx, '4', "reopen");
  return press(cx, '6', "warm");
}

inline bool Probe::contention(const ViewContext& cx, const FrameSample& frame) {
  auto& map = panels.atlas.map;
  auto& reader = panels.book.reader;
  const auto pdf = reader.status();
  const auto stats = map.stats();
  if (!panels.ready(paper) || !panels.ready(islands) || !control(frame, "PDF reader") || !control(frame, "Map") ||
      !pdf.error.empty() || !map.visible_error().empty() || pdf.generation != document ||
      pdf.page + 1 != pdf.pages || panels.owner(video).value || panels.movie.ticking()) return false;
  const auto movie = panels.movie.status();
  if (check_movie && (movie.error || movie.wants_play || movie.generation != generation ||
      movie.metrics.played < played || !movie.muted || movie.volume || !movie.frame)) return false;
  if (phase == "warm") {
    if (!map.visible_ready() || !pdf.ready) return true;
    // Force two pools to compete in the same layout, independent of the
    // order in which asynchronous worker completions happened to arrive.
    visible = stats.visible;
    tiles = stats.uploads;
    pages = pdf.images.uploads;
    deferred = panels.deferred;
    map.request_upload();
    reader.request_upload();
    phase = "share";
    cx.request_render();
    return true;
  }
  const auto maps_sent = stats.uploads - tiles;
  const auto pages_sent = pdf.images.uploads - pages;
  if (phase == "share") {
    // Exactly one visible image per round; no starvation of either pool.
    ++rounds;
    if (stats.visible != visible || maps_sent + pages_sent != rounds || maps_sent > visible || pages_sent > 1 ||
        (rounds >= 2 && (!maps_sent || !pages_sent))) return false;
    if (rounds < visible + 1) return panels.deferred - deferred == rounds;
    if (panels.deferred - deferred != visible || !map.visible_ready() || !pdf.ready) return false;
    phase = "capture";
    capture = observer->request_capture(cx.runtime, cx.window_runtime_id);
    return true;
  }
  if (maps_sent != visible || pages_sent != 1 || panels.deferred - deferred != visible) return false;
  if (phase == "capture") {
    if (capture.status() == CaptureStatus::pending) return true;
    // The server may still be acknowledging the worker's pause. Only
    // the probe wakes to check; the hidden player must have no timer.
    if (check_movie && movie.phase == media::Phase::playing) {
      (void)cx.schedule_timer(20, [](const auto& root) { root.request_render(); });
      return true;
    }
    if (!composed(capture, panels)) return false;
    capture = {};
    switched = Clock::now();
    if (check_movie) {
      if (movie.phase != media::Phase::paused) return false;
      played = movie.metrics.played;
      pts = movie.frame->pts;
      images = panels.movie.uploads();
    }
    phase = "idle";
    (void)cx.schedule_timer(80, [](const auto& root) { root.request_render(); });
    return true;
  }
  if (elapsed(switched) < 70) return true;
  if (check_movie) {
    if (movie.phase != media::Phase::paused || played != movie.metrics.played || pts != movie.frame->pts ||
        images != panels.movie.uploads()) return false;
    std::cout << "media=hidden ticking=0 played=" << played << " pts_us=" << pts.count() << '\n';
  }
  std::cout << "shared_slots=1 tiles=" << maps_sent << " pages=" << pages_sent
            << " deferred=" << panels.deferred - deferred << " rounds=" << rounds
            << " idle_uploads=0 map_wakes=" << stats.wakeups << " pdf_wakes=" << pdf.images.wakeups
            << " map_peak=" << stats.peak_resident << " pdf_peak=" << pdf.images.peak_resident << std::endl;
  return press(cx, '5', "resumed");
}

} // namespace studio_probe

#include "cgpui/media/mjpeg.hpp"
#include "cgpui/media/session.hpp"
#include "fixture.hpp"

#include <iostream>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using namespace mjpeg_fixture;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool exercise(const Temporary& tmp) {
  CHECK(tmp.write(movie(jpeg(true), false)));
  const Temporary broken{tmp.dir, tmp.dir / "bad.avi"};
  CHECK(broken.write(movie("not a picture", false)));
  std::weak_ptr<const VideoFrame> tail;
  {
    MediaSession session(open_avi_mjpeg, {}); // Silent stream; no device or clock double.
    Playback s;
    const auto wait = [&](Phase phase) {
      const auto until = std::chrono::steady_clock::now() + 5s;
      do {
        s = session.status();
        if (s.phase == phase) return true;
        if (s.error) break;
        std::this_thread::sleep_for(1ms);
      } while (std::chrono::steady_clock::now() < until);
      return false;
    };
    session.open(tmp.path);
    CHECK(wait(Phase::paused) && s.frame && s.frame->pts == 0ms && s.format.channels == 0);
    const auto source = s.source, generation = s.generation;
    const auto first = s.frame->rgba;
    CHECK(session.seek(90ms) && session.seek(54ms));
    CHECK(wait(Phase::paused) && s.source == source && s.generation == generation + 2);
    CHECK(s.position == 54ms && s.frame && s.frame->pts == 54ms && s.frame->duration == 26ms);
    CHECK(s.frame->rgba == first);
    CHECK(session.play() && wait(Phase::ended));
    CHECK(s.frame && s.frame->pts == 80ms && s.frame->rgba != first && s.position == 120ms);
    CHECK(!s.metrics.played && !s.metrics.submitted && !s.metrics.peak_buffers);
    CHECK(s.metrics.peak_video_bytes <= 3 * 8 * 16 * 4);
    session.open(broken.path, true);
    CHECK(wait(Phase::failed) && s.error == Error::corrupt && !s.frame && !s.wants_play && !s.output_lost);
    session.open(tmp.path, true);
    CHECK(wait(Phase::ended) && s.frame && s.frame->pts == 80ms && s.source != source);
    tail = s.frame;
    session.close();
    CHECK(wait(Phase::closed) && !s.frame);
  }
  CHECK(tail.expired());
  return true;
}
} // namespace

int main() {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto dir = fs::temp_directory_path() / ("cgpui-mjpeg-session-" + std::to_string(stamp));
  if (!fs::create_directory(dir) || !exercise({dir, dir / "silent.avi"})) return 1;
  std::cout << "MJPG silent worker, seek, failure, replay and close OK\n";
  return 0;
}

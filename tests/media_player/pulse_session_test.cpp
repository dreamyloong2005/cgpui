#include <iostream>

#if defined(__linux__) && !defined(__ANDROID__)
#include "cgpui/media/avi.hpp"
#include "cgpui/media/mjpeg.hpp"
#include "cgpui/media/pulse.hpp"
#include "cgpui/media/sndfile.hpp"
#include "sync_session.hpp"

#include <cstdlib>
#include <string_view>
#endif

int main() {
#if defined(__linux__) && !defined(__ANDROID__)
  using namespace cgpui::media;
  using lab::media::probe::SessionRun;
  using lab::media::probe::Track;
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
  const auto* dir = std::getenv("CGPUI_MEDIA_FIXTURE");
  const auto* motion = std::getenv("CGPUI_MJPEG_FIXTURE");
  if (enabled && std::string_view(enabled) == "1" && ((dir && *dir) || (motion && *motion))) {
    const SessionRun run{open_pulse, SessionRun::Backend::pulse};
    if (dir && *dir) {
      const std::filesystem::path root(dir);
      if (!run.exercise(root / "sync.wav", open_sndfile, Track::sound)) return 1;
      const auto flac = root / "sync.flac";
      if (!std::filesystem::exists(flac)) std::cout << "SKIP: optional sync.flac not present\n";
      else if (!run.exercise(flac, open_sndfile, Track::sound)) return 1;
      if (!run.exercise(root / "sync.avi", open_avi, Track::dib)) return 1;
    }
    if (motion && *motion && !run.exercise(std::filesystem::path(motion) / "sync-mjpeg.avi",
                                          open_avi_mjpeg, Track::mjpeg)) return 1;
    return 0;
  }
  std::cout << "SKIP: set CGPUI_TEST_AUDIO=1 and CGPUI_MEDIA_FIXTURE or CGPUI_MJPEG_FIXTURE for muted playback\n";
#else
  std::cout << "SKIP: PulseAudio playback requires Linux\n";
#endif
  return 0;
}

#include <iostream>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if defined(__APPLE__) && TARGET_OS_OSX
#include "cgpui/media/audiofile.hpp"
#include "cgpui/media/avi.hpp"
#include "cgpui/media/coreaudio.hpp"
#include "cgpui/media/mjpeg.hpp"
#include "sync_session.hpp"

#include <cstdlib>
#include <string_view>
#endif

int main() {
#if defined(__APPLE__) && TARGET_OS_OSX
  using namespace cgpui::media;
  using lab::media::probe::SessionRun;
  using lab::media::probe::Track;
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
  const auto* dir = std::getenv("CGPUI_MEDIA_FIXTURE");
  const auto* motion = std::getenv("CGPUI_MJPEG_FIXTURE");
  if (enabled && std::string_view(enabled) == "1" && ((dir && *dir) || (motion && *motion))) {
    const SessionRun run{open_coreaudio, SessionRun::Backend::coreaudio};
    if (dir && *dir) {
      const std::filesystem::path root(dir);
      if (!run.exercise(root / "sync.wav", open_audiofile, Track::sound)) return 1;
      if (!run.exercise(root / "sync.avi", open_avi, Track::dib)) return 1;
    }
    if (motion && *motion && !run.exercise(std::filesystem::path(motion) / "sync-mjpeg.avi",
                                          open_avi_mjpeg, Track::mjpeg)) return 1;
    return 0;
  }
  std::cout << "SKIP: set CGPUI_TEST_AUDIO=1 and CGPUI_MEDIA_FIXTURE or CGPUI_MJPEG_FIXTURE for muted playback\n";
#else
  std::cout << "SKIP: CoreAudio playback requires macOS\n";
#endif
  return 0;
}

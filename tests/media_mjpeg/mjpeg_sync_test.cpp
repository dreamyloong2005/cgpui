#include "cgpui/media/mjpeg.hpp"
#include "sync_picture.hpp"

#include <cstdlib>
#include <iostream>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool pair(Decoder& decoder, int n, bool seek) {
  const Time at = n * 40ms + (seek ? 2230us : 0us);
  if (seek) CHECK(decoder.seek(at));
  auto video = decoder.next();
  CHECK(video);
  const auto* frame = std::get_if<VideoFrame>(&*video);
  CHECK(frame && frame->pts == at && frame->duration == (n + 1) * 40ms - at);
  CHECK(mjpeg_sync::picture(*frame, n));
  const auto audio = decoder.next();
  CHECK(audio);
  const auto* block = std::get_if<AudioBlock>(&*audio);
  // 2230 us falls between samples 107 and 108. The first complete sample
  // is 2250 us into the frame, exactly at the left-channel reference peak.
  CHECK(block && block->pts == n * 40ms + (seek ? 2250us : 0us));
  CHECK(block->pcm.size() == (seek ? 3624u : 3840u));
  CHECK(block->pcm[seek ? 0 : 216] == (n % 25 ? 0 : 2048));
  return true;
}

bool exercise(const std::filesystem::path& path) {
  CHECK(mjpeg_sync::fixture(path));
  auto reader = open_avi_mjpeg(path);
  CHECK(reader);
  auto& decoder = **reader;
  const auto f = decoder.format();
  CHECK(f.width == 128 && f.height == 80 && f.duration == 6s && f.sample_rate == 48000 && f.channels == 2);
  for (int n = 0; n < 150; ++n) CHECK(pair(decoder, n, false));
  const auto end = decoder.next();
  CHECK(end && std::holds_alternative<End>(*end) && decoder.video_finished() && decoder.audio_finished());
  for (int i = 0; i < 100; ++i) CHECK(pair(decoder, (149 + i * 47) % 150, true));
  CHECK(decoder.seek(6s) && decoder.video_finished() && decoder.audio_finished());
  return true;
}
} // namespace

int main() {
#ifdef _WIN32
  const auto* dir = _wgetenv(L"CGPUI_MJPEG_FIXTURE");
#else
  const auto* dir = std::getenv("CGPUI_MJPEG_FIXTURE");
#endif
  if (!dir || !*dir) {
    std::cout << "SKIP: set CGPUI_MJPEG_FIXTURE to the --mjpeg output directory\n";
    return 0;
  }
  if (!exercise(std::filesystem::path(dir) / "sync-mjpeg.avi")) return 1;
  std::cout << "MJPG 128x80 frames=150 pcm=288000 seek=100 EOS OK\n";
  return 0;
}

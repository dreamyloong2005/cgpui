#include "cgpui/media/avi.hpp"

#include <array>
#include <cstdlib>
#include <iostream>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using RGB = std::array<int, 3>;
constexpr RGB palette[]{{51, 211, 186}, {255, 183, 77}, {112, 163, 255},
                        {255, 115, 141}, {179, 143, 255}, {165, 214, 103}};

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool pixel(const VideoFrame& frame, int width, int x, int y, RGB rgb) {
  const auto* p = frame.rgba.data() + (width * y + x) * 4;
  return RGB{p[0], p[1], p[2]} == rgb && p[3] == 255;
}

bool sync_clip(Decoder& decoder) {
  const auto f = decoder.format();
  CHECK(f.duration == 6s && f.width == 320 && f.height == 180);
  int video = 0, audio = 0;
  for (int i = 0; i <= 300; ++i) {
    const auto value = decoder.next();
    CHECK(value);
    if (const auto* frame = std::get_if<VideoFrame>(&*value)) {
      CHECK(video < 150 && frame->pts == video * 40ms && frame->duration == 40ms);
      CHECK(frame->rgba.size() == 320 * 180 * 4);
      CHECK(pixel(*frame, 320, 28, 34, palette[video / 25]));
      CHECK(pixel(*frame, 320, 28, 145, {13, 21, 34}));
      CHECK(pixel(*frame, 320, 280, 116, video % 25 ? RGB{41, 57, 78} : RGB{255, 255, 255}));
      ++video;
    } else if (const auto* block = std::get_if<AudioBlock>(&*value)) {
      CHECK(block->pts == audio * 40ms && block->pcm.size() == 3840);
      CHECK(block->pcm[108 * 2] == (audio % 25 ? 0 : 2048));
      CHECK(block->pcm[114 * 2 + 1] == (audio % 25 ? 0 : -1024));
      ++audio;
    } else break;
  }
  CHECK(video == 150 && audio == 150 && decoder.audio_finished());
  for (int second : {5, 1, 3, 0}) {
    const auto target = second * 1s + 2230us; // PCM sample 107.04: retain from 108.
    CHECK(decoder.seek(target) && !decoder.audio_finished());
    const auto v = decoder.next(), a = decoder.next();
    CHECK(v && a);
    const auto* frame = std::get_if<VideoFrame>(&*v);
    const auto* block = std::get_if<AudioBlock>(&*a);
    CHECK(frame && frame->pts == target && frame->duration == 40ms - 2230us);
    CHECK(pixel(*frame, 320, 28, 34, palette[second]));
    CHECK(block && block->pts == second * 1s + 2250us && block->pcm.size() == (1920 - 108) * 2);
    CHECK(block->pcm.front() == 2048);
  }
  return true;
}

bool timecode(Decoder& decoder) {
  const auto f = decoder.format();
  CHECK(f.width == 128 && f.height == 72 && f.duration % 1s == 0us);
  CHECK(f.duration >= 1s && f.duration <= 1800s);
  for (const auto at : {f.duration - 1us, f.duration / 3, 0us, f.duration / 2}) {
    CHECK(decoder.seek(at));
    const auto sample = decoder.next();
    CHECK(sample);
    const auto* frame = std::get_if<VideoFrame>(&*sample);
    CHECK(frame && frame->pts == at && frame->duration == 40ms - at % 40ms);
    CHECK(frame->rgba.size() == 128 * 72 * 4);
    const auto n = at / 40ms;
    for (int i = 0; i < 16; ++i) {
      const int level = n & (1 << i) ? 255 : 0;
      CHECK(pixel(*frame, 128, 8 + i * 4, 55, {level, level, level}));
    }
  }
  return true;
}

bool exercise(const std::filesystem::path& file, bool long_video) {
  std::stop_source cancel;
  cancel.request_stop();
  const auto token = cancel.get_token();
  const auto stopped = std::unexpected(Error::cancelled);
  CHECK(open_avi(file, token) == stopped);
  auto opened = open_avi(file);
  CHECK(opened && *opened);
  auto& decoder = **opened;
  const auto f = decoder.format();
  CHECK(f.sample_rate == 48000 && f.channels == 2 && !decoder.audio_finished());
  CHECK(decoder.seek(1s, token) == stopped && decoder.next(token) == stopped);
  CHECK(decoder.seek(-1us) == std::unexpected(Error::seek));
  CHECK(decoder.seek(f.duration + 1us) == std::unexpected(Error::seek));
  CHECK(long_video ? timecode(decoder) : sync_clip(decoder));
  CHECK(decoder.seek(f.duration) && decoder.audio_finished());
  const auto end = decoder.next();
  CHECK(end && std::holds_alternative<End>(*end));
  std::cout << "AVI " << f.width << 'x' << f.height << " duration_us=" << f.duration.count()
            << " DIB/PCM, seek, cancellation and EOS OK\n";
  return true;
}
} // namespace

int main() {
#ifdef _WIN32
  const auto* path = _wgetenv(L"CGPUI_MEDIA_FIXTURE");
#else
  const auto* path = std::getenv("CGPUI_MEDIA_FIXTURE");
#endif
  if (!path || !*path) {
    std::cout << "SKIP: set CGPUI_MEDIA_FIXTURE to a directory containing sync.avi or long.avi\n";
    return 0;
  }
  const std::filesystem::path directory(path);
  const auto sync = directory / "sync.avi", long_file = directory / "long.avi";
  if (!std::filesystem::exists(sync)) return exercise(long_file, true) ? 0 : 1;
  if (!exercise(sync, false)) return 1;
  return !std::filesystem::exists(long_file) || exercise(long_file, true) ? 0 : 1;
}

#include "cgpui/media/mjpeg.hpp"
#include "fixture.hpp"

#include <iostream>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using namespace mjpeg_fixture;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool picture(const Result<Sample>& sample, Time pts, Time duration, bool color) {
  CHECK(sample && std::holds_alternative<VideoFrame>(*sample));
  const auto& frame = std::get<VideoFrame>(*sample);
  CHECK(frame.pts == pts && frame.duration == duration && frame.rgba.size() == 8 * 16 * 4);
  for (std::size_t i = 0; i < frame.rgba.size(); i += 4) {
    const auto* pixel = frame.rgba.data() + i;
    CHECK(pixel[3] == 255);
    if (!color) {
      CHECK(pixel[0] == 128 && pixel[1] == 128 && pixel[2] == 128);
    } else if (i < 8 * 8 * 4) {
      CHECK(pixel[0] == 141 && pixel[1] == 84 && pixel[2] == 39);
    } else {
      CHECK(pixel[0] == 115 && pixel[1] == 172 && pixel[2] == 217);
    }
  }
  return true;
}

bool playback(const Temporary& tmp) {
  CHECK(tmp.write(movie()));
  CHECK(open_avi(tmp.path) == std::unexpected(Error::unsupported));
  std::stop_source cancel;
  cancel.request_stop();
  CHECK(open_avi_mjpeg(tmp.path, cancel.get_token()) == std::unexpected(Error::cancelled));
  auto opened = open_avi_mjpeg(tmp.path);
  CHECK(opened);
  auto& reader = **opened;
  const auto f = reader.format();
  CHECK(f.duration == 120ms && f.width == 8 && f.height == 16 && f.channels == 1 && f.sample_rate == 8000);
  CHECK(reader.next(cancel.get_token()) == std::unexpected(Error::cancelled));
  CHECK(picture(reader.next(), 0us, 40ms, true));
  const auto pcm = reader.next();
  CHECK(pcm && std::get<AudioBlock>(*pcm).pts == 0us);
  CHECK(std::get<AudioBlock>(*pcm).pcm == std::vector<std::int16_t>{1, 2, 3, 4});
  CHECK(reader.audio_finished() && !reader.video_finished());
  CHECK(reader.seek(83ms, cancel.get_token()) == std::unexpected(Error::cancelled));
  CHECK(picture(reader.next(), 40ms, 40ms, true));
  CHECK(picture(reader.next(), 80ms, 40ms, false));
  const auto end = reader.next();
  CHECK(reader.video_finished() && end && std::holds_alternative<End>(*end));
  CHECK(reader.seek(53ms) && reader.audio_finished());
  CHECK(picture(reader.next(), 53ms, 27ms, true));
  CHECK(reader.seek(126us) && reader.next_audio_pts() == 250us);
  CHECK(picture(reader.next(), 126us, 40ms - 126us, true));
  const auto trimmed = reader.next();
  CHECK(trimmed && std::get<AudioBlock>(*trimmed).pcm == std::vector<std::int16_t>{3, 4});
  return true;
}

bool malformed(const Temporary& tmp, const Bytes& bytes) {
  CHECK(tmp.write(movie(bytes)));
  auto opened = open_avi_mjpeg(tmp.path);
  CHECK(opened);
  auto& reader = **opened;
  CHECK(reader.next() == std::unexpected(Error::corrupt));
  CHECK(reader.next() == std::unexpected(Error::corrupt));
  CHECK(reader.seek(80ms) && picture(reader.next(), 80ms, 40ms, false));
  return true;
}

bool exercise(const Temporary& tmp) {
  CHECK(playback(tmp));
  auto wrong = jpeg(true);
  wrong.at(wrong.find("\xff\xc0") + 8) = 7; // Smaller than the AVI width, not just over the limit.
  CHECK(malformed(tmp, wrong));
  CHECK(malformed(tmp, jpeg(true) + jpeg(false)));
  auto truncated = jpeg(true);
  truncated.pop_back();
  CHECK(malformed(tmp, truncated));
  CHECK(tmp.write(movie({})) && !open_avi_mjpeg(tmp.path));
  auto invalid = movie();
  const auto format = invalid.find("strf") + 8;
  put(invalid, format + 8, 0xfffffff0u);
  CHECK(tmp.write(invalid) && !open_avi_mjpeg(tmp.path));
  put(invalid, format + 8, 16);
  put(invalid, format + 14, 32, 2);
  CHECK(tmp.write(invalid) && !open_avi_mjpeg(tmp.path));
  CHECK(tmp.write(dib()));
  auto opened = open_avi_mjpeg(tmp.path);
  CHECK(opened);
  const auto sample = (*opened)->next();
  CHECK(sample && std::get<VideoFrame>(*sample).rgba == std::vector<std::uint8_t>{'a', 'b', 'c', 255});
  return true;
}
} // namespace

int main() {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto dir = fs::temp_directory_path() / ("cgpui-mjpeg-" + std::to_string(stamp));
  if (!fs::create_directory(dir)) return 1;
  if (!exercise({dir, dir / "sample.avi"})) return 1;
  std::cout << "MJPG color, DIB, PCM, repeat and seek OK\n";
  return 0;
}

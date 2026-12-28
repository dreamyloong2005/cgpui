#include "cgpui/media/mjpeg.hpp"
#include "cgpui/renderer/gif_decode.hpp"
#include "cgpui/renderer/image_decode.hpp"
#include "../assets/image_samples.hpp"
#include "../media_mjpeg/fixture.hpp"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <span>
#include <variant>
#include <vector>

namespace {
using namespace std::chrono_literals;
using namespace cgpui;
using namespace mjpeg_fixture;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

// Keep one decoder alive across unrelated successes and failures. The same
// JPEG must yield identical bytes through the still and container entry points.
bool exercise(const Temporary& tmp) {
  const auto picture = jpeg(true);
  CHECK(tmp.write(movie(picture, false)));
  auto opened = media::open_avi_mjpeg(tmp.path);
  CHECK(opened);
  auto& decoder = **opened;
  const auto first = decoder.next();
  CHECK(first && std::holds_alternative<media::VideoFrame>(*first));
  const auto& frame = std::get<media::VideoFrame>(*first);
  CHECK(frame.pts == 0us && frame.rgba.size() == 8 * 16 * 4);

  auto png = image_samples::png_bytes();
  const auto still = decode_image(png);
  CHECK(still.ready() && still.source_format == EncodedImageFormat::png);
  png.at(png.size() - 8) = 'X';
  CHECK(decode_image(png).status == ImageDecodeStatus::decode_failed);

  const auto animation = image_samples::animated_gif(3);
  CHECK(decode_image(animation).status == ImageDecodeStatus::unsupported_format);
  const auto gif = decode_gif(animation);
  CHECK(gif.ready() && gif.gif.loop.repeat_count == 3 && gif.gif.frames.size() == 2);
  const auto bytes = std::span(reinterpret_cast<const std::uint8_t*>(picture.data()), picture.size());
  const auto photo = decode_image(bytes);
  CHECK(photo.ready() && photo.source_format == EncodedImageFormat::jpeg);
  CHECK(photo.bitmap.width == 8 && photo.bitmap.height == 16 && photo.bitmap.pixels == frame.rgba);

  CHECK(decoder.seek(80ms));
  const auto gray = decoder.next();
  CHECK(gray && std::holds_alternative<media::VideoFrame>(*gray));
  const auto& later = std::get<media::VideoFrame>(*gray);
  CHECK(later.pts == 80ms && later.rgba.size() == frame.rgba.size());
  CHECK(later.rgba[0] == 128 && later.rgba[1] == 128 && later.rgba[2] == 128 && later.rgba[3] == 255);
  CHECK(decoder.seek(0us));
  const auto replay = decoder.next();
  CHECK(replay && std::holds_alternative<media::VideoFrame>(*replay));
  CHECK(std::get<media::VideoFrame>(*replay).rgba == photo.bitmap.pixels);
  CHECK(gif.gif.frames[1].duration_ms == 100 && gif.gif.frames[1].bitmap.pixels.size() == 4);
  CHECK(still.bitmap.pixels == std::vector<std::uint8_t>{255, 0, 0, 255, 0, 255, 0, 255});
  return true;
}
} // namespace

int main() {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto dir = fs::temp_directory_path() / ("cgpui-media-images-" + std::to_string(stamp));
  if (!fs::create_directory(dir) || !exercise({dir, dir / "frames.avi"})) return 1;
  std::cout << "Mixed PNG, GIF, JPEG and MJPG replay OK (local file only)\n";
  return 0;
}

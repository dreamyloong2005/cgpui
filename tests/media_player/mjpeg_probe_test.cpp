#include "probe_mjpeg.hpp"
#include "sync_timecode.hpp"

#include <array>
#include <iostream>
#include <optional>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using lab::media::probe::check_picture;
using lab::media::probe::mjpeg_pixels;
using lab::media::probe::Track;
using Pixel = std::array<std::uint8_t, 4>;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

// Independent probe inputs, not a capture or a playback measurement.
bool verify(int n) {
  Playback p;
  p.format.width = 128;
  p.format.height = 80;
  auto frame = std::make_shared<VideoFrame>();
  frame->pts = n * 40ms;
  frame->duration = 40ms;
  frame->rgba.resize(128 * 80 * 4);
  p.frame = frame;
  auto sample = [&](unsigned x, unsigned y) -> std::optional<Pixel> {
    if (x >= 128 || y >= 80) return {};
    const auto* c = frame->rgba.data() + (y * 128 + x) * 4;
    return Pixel{c[0], c[1], c[2], c[3]};
  };
  auto put = [&](unsigned x, unsigned y, Pixel pixel) {
    auto* c = frame->rgba.data() + (y * 128 + x) * 4;
    for (auto value : pixel) *c++ = value;
  };
  const Pixel accent{252, 224, 81, 255}, idle{27, 85, 87, 255};
  put(20, 4, n == 0 ? accent : idle);
  put(36, 4, n == 25 ? accent : idle);
  put(4, 4, {48, 48, 48, 255});
  put(4, 76, {16, 16, 16, 255});
  put(108, 36, {240, 240, 240, 255});
  for (unsigned i = 0; i < 8; ++i) {
    const std::uint8_t value = (n >> i) & 1 ? 224 : 40;
    put(12 + i * 8, 36, {value, value, value, 255});
  }
  CHECK(check_picture(Track::mjpeg, p));
  CHECK(!check_picture(Track::dib, p) && !check_picture(Track::sound, p));
  CHECK(mjpeg_pixels(n, sample) && !mjpeg_pixels(25 - n, sample) && !mjpeg_pixels(150, sample));
  CHECK(!mjpeg_pixels(n, [&](unsigned x, unsigned y) { return x == 108 ? std::nullopt : sample(x, y); }));
  // Precomputed transfer curves; applying a different curve to even one
  // patch must fail, not broaden the tolerance of every patch.
  const auto converted = [&](bool encode, bool mixed) {
    return mjpeg_pixels(n, [&](unsigned x, unsigned y) -> std::optional<Pixel> {
      constexpr std::array<Pixel, 10> table{{
          {16, 71, 1}, {40, 110, 5}, {48, 120, 8}, {224, 241, 190}, {240, 248, 222},
          {252, 254, 248}, {81, 153, 21}, {27, 92, 3}, {85, 156, 23}, {87, 158, 24}}};
      auto pixel = sample(x, y);
      if (!pixel || (mixed && y == 76)) return pixel;
      for (unsigned i = 0; i < 3; ++i) {
        for (auto row : table) {
          if ((*pixel)[i] != row[0]) continue;
          (*pixel)[i] = row[encode ? 1 : 2];
          break;
        }
      }
      return pixel;
    });
  };
  CHECK(converted(true, false) && converted(false, false));
  CHECK(!converted(true, true) && !converted(false, true));
  frame->pts += 123us;
  frame->duration -= 123us;
  CHECK(!check_picture(Track::mjpeg, p) && check_picture(Track::mjpeg, p, 123us));
  frame->pts += 40ms;
  CHECK(!check_picture(Track::mjpeg, p, 123us));
  frame->pts -= 40ms;
  put(68, 36, {224, 224, 224, 255}); // Set bit 7: no longer frame 0 or 25.
  CHECK(!mjpeg_pixels(n, sample) && !check_picture(Track::mjpeg, p, 123us));
  put(68, 36, {40, 40, 40, 255});
  put(108, 36, {240, 240, 240, 0});
  CHECK(!mjpeg_pixels(n, sample) && !check_picture(Track::mjpeg, p, 123us));
  frame->rgba.clear();
  CHECK(!check_picture(Track::mjpeg, p, 123us));
  return true;
}
} // namespace

int main() {
  if (!verify(0) || !verify(25)) return 1;
  std::cout << "MJPG probe predicates OK input=synthetic physical_sync=untested\n";
  return 0;
}

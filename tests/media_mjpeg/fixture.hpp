#pragma once

#include "../media/avi_fixture.hpp"

namespace mjpeg_fixture {
using namespace avi_fixture;

// A self-contained 8x16 baseline JPEG. Each MCU has one block per Y/Cb/Cr
// component. DC quantization by 8 makes each block constant (128 + DC).
inline Bytes jpeg(bool color) {
  using namespace std::string_literals;
  auto data = "\xff\xd8\xff\xdb\x00\x43\x00"s + Bytes(64, 8);
  data += "\xff\xc0\x00\x11\x08\x00\x10\x00\x08\x03"
          "\x01\x11\x00\x02\x11\x00\x03\x11\x00"s;
  // DC table 0: 0 -> category 6, 10 -> 7, 110 -> 0. AC table 0: 0 -> EOB.
  data += "\xff\xc4\x00\x28\x00\x01\x01\x01"s + Bytes(13, 0) + "\x06\x07\x00"s;
  data += "\x10\x01"s + Bytes(15, 0) + "\x00"s;
  data += "\xff\xda\x00\x0c\x03\x01\x00\x02\x00\x03\x00\x00\x3f\x00"s;
  // Color: DC differences (-32,-32,+32), then (+64,+64,-64), two pad bits.
  // Gray: six unchanged predictors. Both odd-length frames require RIFF padding.
  data += color ? "\x3e\x3e\x40\xa0\x28\x09\xfb"s : "\xcc\xcc\xcc"s;
  return data + "\xff\xd9";
}

inline Bytes movie(const Bytes& first = jpeg(true), bool audio = true) {
  Bytes main(56, 0), format(40, 0);
  put(main, 0, 40000);
  put(main, 16, 3);
  put(main, 24, audio ? 2 : 1);
  put(main, 32, 8);
  put(main, 36, 16);
  put(format, 0, 40);
  put(format, 4, 8);
  put(format, 8, 16);
  put(format, 12, 1, 2);
  put(format, 14, 24, 2);
  format.replace(16, 4, "MJPG");
  put(format, 20, 384); // biSizeImage is not the compressed packet length.
  auto video = track("vids", 1, 25, 3, format);
  video.replace(video.find("vids") + 4, 4, "MJPG");
  auto header = "hdrl" + chunk("avih", main) + video;
  auto record = "rec " + chunk("00dc", first);
  if (audio) {
    header += track("auds", 1, 8000, 4, mono_pcm(8000));
    record += chunk("01wb", Bytes("\x01\0\x02\0\x03\0\x04\0", 8));
  }
  record += chunk("00dc", {}) + chunk("00dc", jpeg(false));
  return chunk("RIFF", "AVI " + chunk("LIST", header) + chunk("LIST", "movi" + chunk("LIST", record)));
}

inline Bytes dib() {
  Bytes main(56, 0), format(40, 0);
  put(main, 16, 1);
  put(main, 24, 1);
  put(main, 32, 1);
  put(main, 36, 1);
  put(format, 0, 40);
  put(format, 4, 1);
  put(format, 8, 1);
  put(format, 12, 1, 2);
  put(format, 14, 24, 2);
  const auto header = "hdrl" + chunk("avih", main) + track("vids", 1, 25, 1, format);
  return chunk("RIFF", "AVI " + chunk("LIST", header) + chunk("LIST", "movi" + chunk("00db", "cbax")));
}
} // namespace mjpeg_fixture

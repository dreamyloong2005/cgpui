#pragma once

#include "../media_mjpeg/fixture.hpp"

namespace range_mjpeg_clip {
using avi_fixture::Bytes;
using avi_fixture::chunk;
using avi_fixture::put;

// Insert a complete 64 KiB JPEG comment. The first frame's entropy stream
// and EOI now fall in the second window, together with the next frame.
inline Bytes large_picture() {
  auto frame = mjpeg_fixture::jpeg(true);
  frame.insert(2, Bytes("\xff\xfe\xff\xfe", 4) + Bytes(65532, 'x'));
  return frame;
}

inline Bytes indexed(const Bytes& first = large_picture()) {
  Bytes main(56, 0), format(40, 0);
  put(main, 0, 40000);
  put(main, 12, 0x10);
  put(main, 16, 2);
  put(main, 24, 1);
  put(main, 32, 8);
  put(main, 36, 16);
  put(format, 0, 40);
  put(format, 4, 8);
  put(format, 8, 16);
  put(format, 12, 1, 2);
  put(format, 14, 24, 2);
  format.replace(16, 4, "MJPG");
  auto video = avi_fixture::track("vids", 1, 25, 2, format);
  video.replace(video.find("vids") + 4, 4, "MJPG");
  const auto header = chunk("LIST", "hdrl" + chunk("avih", main) + video);

  Bytes movie = "movi", index;
  const auto append = [&](const Bytes& picture) {
    Bytes entry = "00dc";
    entry.resize(16);
    put(entry, 4, 0x10);
    put(entry, 8, static_cast<unsigned>(movie.size()));
    put(entry, 12, static_cast<unsigned>(picture.size()));
    index += entry;
    movie += chunk("00dc", picture);
  };
  append(first);
  append(mjpeg_fixture::jpeg(false));
  return chunk("RIFF", "AVI " + header + chunk("LIST", movie) + chunk("idx1", index));
}
} // namespace range_mjpeg_clip

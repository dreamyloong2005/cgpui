#pragma once

#include "../media/avi_fixture.hpp"

namespace range_clip {
using avi_fixture::Bytes;
using avi_fixture::chunk;
using avi_fixture::put;

constexpr unsigned width = 192, height = 128, frames = 4, fps = 25;
constexpr unsigned samples = 8000 / fps, picture = width * height * 3;
constexpr unsigned pair_bytes = 8 + picture + 8 + 2 * samples;
static_assert(picture > 65536 && frames * pair_bytes > 128 * 1024);

inline Bytes headers() {
  Bytes main(56, 0), dib(40, 0);
  put(main, 0, 1'000'000 / fps);
  put(main, 4, pair_bytes * fps);
  put(main, 12, 0x110); // AVIF_HASINDEX | AVIF_ISINTERLEAVED
  put(main, 16, frames);
  put(main, 24, 2);
  put(main, 28, picture);
  put(main, 32, width);
  put(main, 36, height);
  put(dib, 0, 40);
  put(dib, 4, width);
  put(dib, 8, height);
  put(dib, 12, 1, 2);
  put(dib, 14, 24, 2);
  put(dib, 20, picture);
  auto video = avi_fixture::track("vids", 1, fps, frames, dib);
  const auto v = video.find("vids");
  video.replace(v + 4, 4, "DIB ");
  put(video, v + 36, picture);
  put(video, v + 40, 0xffffffff);
  put(video, v + 52, width, 2);
  put(video, v + 54, height, 2);
  auto audio = avi_fixture::track("auds", 2, 16000, frames * samples, avi_fixture::mono_pcm(8000));
  const auto a = audio.find("auds");
  put(audio, a + 36, 2 * samples);
  put(audio, a + 40, 0xffffffff);
  return chunk("LIST", "hdrl" + chunk("avih", main) + video + audio);
}

inline Bytes clip() {
  Bytes movie = "movi", index;
  auto add = [&](Bytes id, const Bytes& data) {
    Bytes entry = id;
    entry.resize(16);
    put(entry, 4, 0x10);
    put(entry, 8, static_cast<unsigned>(movie.size())); // Relative to 'movi', first header at +4.
    put(entry, 12, static_cast<unsigned>(data.size()));
    index += entry;
    movie += chunk(id, data);
  };
  for (unsigned i = 0; i < frames; ++i) {
    Bytes pixels(picture, 0), pcm(2 * samples, 0);
    put(pixels, picture - width * 3, 0x112230 + i, 3); // Top-left BGR in bottom-up DIB.
    put(pixels, 0, 0x405060 + i, 3);
    for (unsigned j = 0; j < samples; ++j) put(pcm, 2 * j, i * 1000 + j, 2);
    add("00db", pixels);
    add("01wb", pcm);
  }
  return chunk("RIFF", "AVI " + headers() + chunk("LIST", movie) + chunk("idx1", index));
}
} // namespace range_clip

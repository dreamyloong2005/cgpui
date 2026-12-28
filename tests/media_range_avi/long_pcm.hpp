#pragma once

#include "cgpui/media/range_avi.hpp"
#include "../media/avi_fixture.hpp"

#include <cstring>

namespace range_pcm {
using avi_fixture::Bytes;
using avi_fixture::chunk;
using avi_fixture::put;
using namespace cgpui::media;

// A single 40 ms picture, then ten seconds of mono PCM in ONE chunk
// followed by a separate 40 ms packet. No later video evicts the PCM.
constexpr unsigned samples = 320, slices = 250, frames = samples * slices;

inline Bytes clip() {
  Bytes main(56, 0), bitmap(40, 0);
  put(main, 0, 40000);
  put(main, 12, 0x10);
  put(main, 16, 1);
  put(main, 24, 2);
  put(main, 28, frames * 2);
  put(main, 32, 1);
  put(main, 36, 1);
  put(bitmap, 0, 40);
  put(bitmap, 4, 1);
  put(bitmap, 8, 1);
  put(bitmap, 12, 1, 2);
  put(bitmap, 14, 24, 2);
  const auto video = avi_fixture::track("vids", 1, 25, 1, bitmap);
  const auto audio = avi_fixture::track("auds", 1, 8000, frames + samples, avi_fixture::mono_pcm(8000));
  const auto header = chunk("LIST", "hdrl" + chunk("avih", main) + video + audio);

  Bytes movie = "movi", index;
  auto add = [&](Bytes id, const Bytes& data) {
    Bytes entry = id;
    entry.resize(16);
    put(entry, 4, 0x10);
    put(entry, 8, static_cast<unsigned>(movie.size()));
    put(entry, 12, static_cast<unsigned>(data.size()));
    index += entry;
    movie += chunk(id, data);
  };
  Bytes pcm(frames * 2, 0);
  for (unsigned i = 0; i < frames; ++i) put(pcm, i * 2, i % 32768, 2);
  add("00db", Bytes(4, 0));
  add("01wb", pcm);
  add("01wb", Bytes(samples * 2, 0));
  return chunk("RIFF", "AVI " + header + chunk("LIST", movie) + chunk("idx1", index));
}

struct Source {
  Bytes data = clip();
  const std::size_t movie = data.find("movi") + 4, table = data.rfind("idx1");
  std::stop_source revoke;
  std::uint64_t last = 0, transferred = 0;
  unsigned reads = 0;
  bool stale = false;

  RangeGrant grant() {
    ReadRange read = [this](std::uint64_t first, std::span<std::uint8_t> dst, std::string_view etag,
                            std::stop_token stop) -> Result<RangeReply> {
      if (stop.stop_requested() || dst.empty() || dst.size() > 65536 ||
          first >= data.size() || dst.size() > data.size() - first) return std::unexpected(Error::io);
      const auto end = first + dst.size();
      if (first < table && end > movie) {
        if (first < movie || end > table) return std::unexpected(Error::io);
        ++reads;
        transferred += dst.size();
        last = first;
      }
      std::memcpy(dst.data(), data.data() + first, dst.size());
      return RangeReply{206, first, end - 1, data.size(), dst.size(), stale ? "\"v2\"" : std::string(etag), true};
    };
    return {true, data.size(), "\"v1\"", read, revoke.get_token()};
  }
};
} // namespace range_pcm

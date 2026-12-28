#include "cgpui/media/range_avi.hpp"
#include "../media/avi_fixture.hpp"
#include "long_pcm.hpp"

#include <cstring>
#include <iostream>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using avi_fixture::Bytes;
using avi_fixture::chunk;
using avi_fixture::put;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

constexpr unsigned count = 4097; // Entry 4095 straddles two index windows.
constexpr unsigned prefix = 65536;
constexpr unsigned table = prefix + 12 * count;

Bytes silent(unsigned extra) {
  Bytes main(56, 0), bitmap(40, 0);
  put(main, 0, 40000);
  put(main, 12, 0x10);
  put(main, 16, count);
  put(main, 24, 1);
  put(main, 32, 1);
  put(main, 36, 1);
  put(bitmap, 0, 40);
  put(bitmap, 4, 1);
  put(bitmap, 8, 1);
  put(bitmap, 12, 1, 2);
  put(bitmap, 14, 24, 2);
  Bytes header = "hdrl" + chunk("avih", main) + avi_fixture::track("vids", 1, 25, count, bitmap);
  header += chunk("JUNK", Bytes(prefix - 32 - header.size() - 8 + extra, 0));
  Bytes movie = "movi", index;
  for (unsigned i = 0; i < count; ++i) {
    Bytes entry = "00db";
    entry.resize(16, 0);
    put(entry, 4, 0x10);
    put(entry, 8, 4 + i * 12);
    put(entry, 12, 4);
    index += entry;
    Bytes pixel(4, 0);
    put(pixel, 0, i + 1);
    movie += chunk("00db", pixel);
  }
  return chunk("RIFF", "AVI " + chunk("LIST", header) + chunk("LIST", movie) + chunk("idx1", index));
}

bool exercise() {
  auto data = silent(0);
  CHECK(data.find("movi") == prefix - 4 && data.find("idx1") == table);
  unsigned calls = 0;
  bool opening = true, valid = true;
  ReadRange read = [&](std::uint64_t first, std::span<std::uint8_t> dst, std::string_view etag,
                       std::stop_token stop) -> Result<RangeReply> {
    ++calls;
    if (stop.stop_requested() || dst.empty() || dst.size() > 65536 || first >= data.size() ||
        dst.size() > data.size() - first || (opening && first < table && first + dst.size() > prefix)) {
      valid = false;
      return std::unexpected(Error::io);
    }
    std::memcpy(dst.data(), data.data() + first, dst.size());
    return RangeReply{206, first, first + dst.size() - 1, data.size(), dst.size(), std::string(etag), true};
  };
  auto open = [&]() { return open_range_avi({true, data.size(), "\"silent\"", read, {}}); };
  {
    auto result = open();
    CHECK(result && valid && calls == 4);
    auto& decoder = **result;
    CHECK(decoder.audio_finished() && !decoder.next_audio_pts() && decoder.format().duration == count * 40ms);
    CHECK(decoder.seek(4095 * 40ms) && calls == 4);
    opening = false;
    for (unsigned n : {4095u, 4096u}) {
      auto sample = decoder.next();
      CHECK(sample && std::holds_alternative<VideoFrame>(*sample));
      const auto& frame = std::get<VideoFrame>(*sample);
      CHECK(frame.pts == n * 40ms && frame.duration == 40ms && frame.rgba.size() == 4);
      CHECK(frame.rgba[0] == 0 && frame.rgba[1] == 16 && frame.rgba[2] == n - 4095 && frame.rgba[3] == 255);
    }
    CHECK(calls == 5 && decoder.video_finished());
  }
  opening = true;
  put(data, table + 65536, 4); // Corrupt the offset in the second half of the split entry.
  CHECK(open() == std::unexpected(Error::corrupt) && valid);
  data = silent(2);
  calls = 0;
  CHECK(open() == std::unexpected(Error::limit) && calls == 1 && valid);
  return true;
}

bool pcm_slice(Decoder& decoder, unsigned n) {
  CHECK(decoder.next_audio_pts() == n * 40ms);
  const auto result = decoder.next();
  CHECK(result && std::holds_alternative<AudioBlock>(*result));
  const auto& block = std::get<AudioBlock>(*result);
  CHECK(block.pts == n * 40ms && block.pcm.size() == range_pcm::samples);
  for (unsigned i = 0; i < range_pcm::samples; ++i) {
    const auto expected = n == range_pcm::slices ? 0 : (n * range_pcm::samples + i) % 32768;
    CHECK(block.pcm[i] == static_cast<std::int16_t>(expected));
  }
  return true;
}

bool long_pcm() {
  range_pcm::Source source;
  auto opened = open_range_avi(source.grant());
  CHECK(opened && !source.reads);
  auto& decoder = **opened;
  const auto picture = decoder.next();
  CHECK(picture && std::holds_alternative<VideoFrame>(*picture));
  for (unsigned n = 0; n <= range_pcm::slices; ++n) CHECK(pcm_slice(decoder, n));
  CHECK(decoder.audio_finished() && decoder.video_finished());
  CHECK(source.reads == 3 && source.transferred == source.table - source.movie);

  // A late refill fails mid-slice. Retry must check the packet header
  // again, and neither failed request should advance the cursor.
  CHECK(decoder.seek(4040ms) && pcm_slice(decoder, 101));
  source.stale = true;
  CHECK(decoder.next() == std::unexpected(Error::corrupt) && source.last == source.movie + 12 + 65536);
  CHECK(decoder.next() == std::unexpected(Error::corrupt) && source.last == source.movie + 12);
  source.stale = false;
  CHECK(pcm_slice(decoder, 102));
  // Even inside this same packet and its cached data window, seeking must
  // check the original header again before publishing another slice.
  CHECK(decoder.seek(6s));
  source.stale = true;
  CHECK(decoder.next() == std::unexpected(Error::corrupt) && source.last == source.movie + 12);
  source.stale = false;
  CHECK(pcm_slice(decoder, 150));
  source.revoke.request_stop();
  const auto before = source.reads;
  CHECK(decoder.next() == std::unexpected(Error::cancelled) && source.reads == before);

  // The final packet must not inherit the first packet's verification.
  range_pcm::Source broken;
  broken.data[broken.table - 8 - 2 * range_pcm::samples] = '9';
  auto bad = open_range_avi(broken.grant());
  CHECK(bad && (*bad)->seek(9960ms) && pcm_slice(**bad, 249));
  CHECK((*bad)->next() == std::unexpected(Error::corrupt) && (*bad)->next_audio_pts() == 10s);
  return true;
}
} // namespace

int main() {
  if (!exercise() || !long_pcm()) return 1;
  std::cout << "Range AVI: silent frames=4097 split idx1, prefix limit, PCM slices=251 windows=3 OK (memory transport)\n";
}

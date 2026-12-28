#include "cgpui/media/range_wave.hpp"

#include <algorithm>
#include <array>
#include <iostream>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "Range PCM line " << __LINE__ << '\n'; return false; } } while (false)

constexpr unsigned rate = 44100, frames = rate * 6 + 17;
constexpr std::uint64_t length = 44 + frames * 4;
constexpr std::string_view tag = "\"fixture-1\"";

std::int16_t value(unsigned i) {
  return static_cast<std::int16_t>(i * 3079U + 32768U);
}

struct Host {
  std::array<std::uint8_t, 44> header{
      'R','I','F','F', 0,0,0,0, 'W','A','V','E', 'f','m','t',' ', 16,0,0,0,
      1,0,2,0, 0,0,0,0, 0,0,0,0, 4,0,16,0, 'd','a','t','a', 0,0,0,0};
  unsigned calls = 0;
  std::uint64_t bytes = 0, offset = 0;

  Host() {
    put(4, length - 8);
    put(24, rate);
    put(28, rate * 4);
    put(40, length - 44);
  }

  void put(unsigned at, unsigned n) {
    for (unsigned i = 0; i < 4; ++i) header[at + i] = static_cast<std::uint8_t>(n >> (8 * i));
  }

  RangeGrant grant() {
    return {true, length, std::string(tag),
      [this](std::uint64_t first, std::span<std::uint8_t> out,
             std::string_view match, std::stop_token stop) -> Result<RangeReply> {
        if (match != tag || stop.stop_requested() || out.empty() || out.size() > 65536 ||
            first >= length || out.size() > length - first) return std::unexpected(Error::io);
        offset = first;
        ++calls;
        bytes += out.size();
        if (!first && out.size() == header.size()) std::ranges::copy(header, out.begin());
        else {
          if (first < 44 || first % 4 || out.size() % 4) return std::unexpected(Error::io);
          for (unsigned i = 0; i < out.size(); i += 2) {
            const auto v = static_cast<std::uint16_t>(value(static_cast<unsigned>((first - 44 + i) / 2)));
            out[i] = static_cast<std::uint8_t>(v);
            out[i + 1] = static_cast<std::uint8_t>(v >> 8);
          }
        }
        return RangeReply{206, first, first + out.size() - 1, length, out.size(), std::string(tag), true};
      }, {}};
  }
};

bool malformed() {
  for (unsigned at : {0, 4, 8, 12, 16, 20, 22, 24, 28, 32, 34, 36, 40}) {
    Host host;
    host.header[at] ^= 1;
    CHECK(!open_range_wave(host.grant()) && host.calls == 1 && host.bytes == 44);
  }
  for (unsigned n : {0, 7999, 192001}) {
    Host host;
    host.put(24, n);
    host.put(28, n * 4);
    CHECK(!open_range_wave(host.grant()));
  }
  return true;
}

Time pts(unsigned frame) { return Time(frame * 1'000'000ULL / rate); }

bool read_block(Decoder& decoder, unsigned& cursor) {
  CHECK(!decoder.audio_finished() && decoder.next_audio_pts() == pts(cursor));
  auto sample = decoder.next();
  CHECK(sample);
  const auto* block = std::get_if<AudioBlock>(&*sample);
  CHECK(block && block->pts == pts(cursor) && !block->pcm.empty() &&
        !(block->pcm.size() % 2) && block->pcm.size() <= rate / 25 * 2);
  for (unsigned i = 0; i < block->pcm.size(); ++i) CHECK(block->pcm[i] == value(cursor * 2 + i));
  cursor += static_cast<unsigned>(block->pcm.size() / 2);
  return cursor <= frames;
}

bool run() {
  Host host;
  auto opened = open_range_wave(host.grant());
  CHECK(opened && host.bytes == 44);
  auto& decoder = **opened;
  const auto format = decoder.format();
  CHECK(format.channels == 2 && format.sample_rate == rate && format.duration == pts(frames));
  CHECK(decoder.video_finished() && !format.width && !format.height);
  unsigned cursor = 0;
  while (cursor < frames) CHECK(read_block(decoder, cursor));
  CHECK(host.calls == 1 + (length - 44 + 65535) / 65536 && host.bytes == length);
  CHECK(decoder.audio_finished() && !decoder.next_audio_pts());
  auto end = decoder.next();
  CHECK(end && std::holds_alternative<End>(*end));
  for (unsigned i = 0; i < 100; ++i) {
    const Time target{(i * 750071U + 11U) % 5'900'000U};
    const auto before = host.calls;
    CHECK(decoder.seek(target) && host.calls == before);
    cursor = static_cast<unsigned>((target.count() * rate + 999999) / 1'000'000);
    const auto start = cursor;
    CHECK(read_block(decoder, cursor));
    CHECK(host.calls == before + 1 && host.offset == 44 + start * 4);
    CHECK(!decoder.seek(-1us) && !decoder.seek(format.duration + 1us));
    CHECK(decoder.next_audio_pts() == pts(cursor));
  }
  CHECK(decoder.seek(format.duration) && decoder.audio_finished());
  CHECK(decoder.seek(1us));
  cursor = 1;
  CHECK(read_block(decoder, cursor));
  const auto before = host.calls;
  CHECK(decoder.seek(100ms));
  cursor = rate / 10;
  CHECK(read_block(decoder, cursor) && host.calls == before);
  return true;
}
} // namespace

int main() {
  if (!malformed() || !run()) return 1;
  std::cout << "Range WAVE: PCM16 44100 stereo frames=264617 seek=100 cache=65536 OK (memory transport)\n";
}

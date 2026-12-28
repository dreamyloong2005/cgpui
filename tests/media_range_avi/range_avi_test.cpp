#include "cgpui/media/range_avi.hpp"
#include "clip.hpp"

#include <algorithm>
#include <cstring>
#include <iostream>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using namespace range_clip;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

constexpr auto tag = "\"clip-v1\"";
enum class Fault { none, status, stale, io, stop, revoke };

struct Host {
  Bytes bytes = clip();
  const std::size_t movie = bytes.find("movi") + 4, index = bytes.rfind("idx1");
  std::uint64_t earliest = index, fail_at = 0;
  std::stop_source stopped, revoked;
  Fault fault = Fault::none;
  bool valid = true;
  unsigned calls = 0;

  RangeGrant grant() {
    ReadRange read = [this](std::uint64_t first, std::span<std::uint8_t> dst, std::string_view match,
                            std::stop_token stop) -> Result<RangeReply> {
      ++calls;
      if (match != tag || stop.stop_requested() || dst.empty() || dst.size() > 65536 ||
          first > bytes.size() || dst.size() > bytes.size() - first) {
        valid = false;
        return std::unexpected(Error::io);
      }
      const auto last = first + dst.size() - 1;
      if (first < index && last >= movie) earliest = std::min(first, earliest);
      std::memcpy(dst.data(), bytes.data() + first, dst.size());
      RangeReply reply{206, first, last, bytes.size(), dst.size(), tag, true};
      if (first <= fail_at && fail_at <= last) {
        switch (fault) {
          case Fault::none: break;
          case Fault::status: reply.status = 200; break;
          case Fault::stale: reply.etag = "\"clip-v2\""; break;
          case Fault::io: return std::unexpected(Error::io);
          case Fault::stop: stopped.request_stop(); valid = valid && stop.stop_requested(); break;
          case Fault::revoke: revoked.request_stop(); valid = valid && stop.stop_requested(); break;
        }
      }
      return reply;
    };
    return {true, bytes.size(), tag, read, revoked.get_token()};
  }
};

bool playback() {
  Host host;
  auto denied = host.grant();
  denied.authorized = false;
  CHECK(open_range_avi(denied) == std::unexpected(Error::unavailable));
  host.stopped.request_stop();
  CHECK(open_range_avi(host.grant(), host.stopped.get_token()) == std::unexpected(Error::cancelled) && !host.calls);
  auto opened = open_range_avi(host.grant());
  CHECK(opened && host.calls && host.valid && host.earliest == host.index);
  auto& decoder = **opened;
  const auto f = decoder.format();
  CHECK(f.duration == 160ms && f.width == width && f.height == height && f.channels == 1 && f.sample_rate == 8000);
  const auto calls = host.calls;
  CHECK(decoder.seek(120ms) && decoder.next_audio_pts() == 120ms && host.calls == calls);
  auto sample = decoder.next();
  CHECK(sample && decoder.video_finished() && !decoder.audio_finished());
  const auto* frame = std::get_if<VideoFrame>(&*sample);
  CHECK(frame && frame->pts == 120ms && frame->duration == 40ms && frame->rgba.size() == width * height * 4);
  const auto& p = frame->rgba;
  CHECK(p[0] == 0x11 && p[1] == 0x22 && p[2] == 0x33 && p[3] == 255 && p[p.size() - width * 4 + 2] == 0x63);
  const auto before_audio = host.calls;
  CHECK(decoder.next(host.stopped.get_token()) == std::unexpected(Error::cancelled) && host.calls == before_audio);
  sample = decoder.next();
  CHECK(sample && decoder.audio_finished() && !decoder.next_audio_pts());
  const auto* block = std::get_if<AudioBlock>(&*sample);
  CHECK(block && block->pts == 120ms && block->pcm.size() == samples && block->pcm[0] == 3000 && block->pcm.back() == 3319);
  CHECK(host.earliest == host.index - pair_bytes && host.valid);
  sample = decoder.next();
  CHECK(sample && std::holds_alternative<End>(*sample));
  const auto done = host.calls;
  CHECK(decoder.seek(40001us) && host.calls == done && decoder.next_audio_pts() == 40125us);
  sample = decoder.next();
  CHECK(sample && std::holds_alternative<VideoFrame>(*sample) && std::get<VideoFrame>(*sample).duration == 39999us);
  sample = decoder.next();
  CHECK(sample && std::holds_alternative<AudioBlock>(*sample));
  const auto& tail = std::get<AudioBlock>(*sample);
  CHECK(tail.pts == 40125us && tail.pcm.size() == samples - 1 && tail.pcm[0] == 1001 && host.valid);
  return true;
}

bool failures(Fault fault, Error error) {
  Host host;
  host.fault = fault;
  CHECK(open_range_avi(host.grant(), host.stopped.get_token()) == std::unexpected(error) && host.valid);
  Host late;
  auto opened = open_range_avi(late.grant());
  CHECK(opened);
  auto& decoder = **opened;
  late.fail_at = late.movie + 8 + picture - 1; // Second strip, well after the first valid response.
  late.fault = fault;
  CHECK(decoder.next(late.stopped.get_token()) == std::unexpected(error));
  CHECK(late.valid && !decoder.video_finished() && decoder.next_audio_pts() == 0us);
  late.fault = Fault::none;
  const auto calls = late.calls;
  if (fault == Fault::revoke) {
    CHECK(decoder.next() == std::unexpected(Error::cancelled));
    CHECK(decoder.seek(120ms) == std::unexpected(Error::cancelled) && late.calls == calls);
  } else {
    auto retry = decoder.next();
    CHECK(retry && std::holds_alternative<VideoFrame>(*retry) && late.calls > calls);
    const auto& frame = std::get<VideoFrame>(*retry);
    CHECK(frame.pts == 0us && frame.rgba.size() == width * height * 4 && frame.rgba[2] == 0x30 && late.valid);
  }
  return true;
}

bool malformed() {
  Host host;
  const auto entry = host.index + 8;
  auto rejects = [&](auto change) {
    host.bytes = clip();
    change(host.bytes);
    return !open_range_avi(host.grant()) && host.valid && host.earliest == host.index;
  };
  CHECK(rejects([&](Bytes& b) { b.replace(entry, 4, "99db"); }));
  CHECK(rejects([&](Bytes& b) { put(b, entry + 4, 1); }));
  CHECK(rejects([&](Bytes& b) { put(b, entry + 8, 0); }));
  CHECK(rejects([&](Bytes& b) { put(b, entry + 16 + 8, 4); }));
  CHECK(rejects([&](Bytes& b) { put(b, entry + 12, 0xffffffff); }));
  CHECK(rejects([&](Bytes& b) {
    b.resize(b.size() - 16);
    put(b, 4, static_cast<unsigned>(b.size() - 8));
    put(b, host.index + 4, static_cast<unsigned>(b.size() - entry));
  }));
  CHECK(rejects([](Bytes& b) { b.pop_back(); }));
  for (auto offset : {host.movie, host.movie + 4}) {
    host.bytes = clip();
    put(host.bytes, offset, 0);
    auto opened = open_range_avi(host.grant());
    CHECK(!opened || (*opened)->next() == std::unexpected(Error::corrupt));
  }
  host.bytes = clip();
  put(host.bytes, host.movie + 8 + picture + 4, 2 * samples - 2);
  auto opened = open_range_avi(host.grant());
  CHECK(opened && (*opened)->next());
  CHECK((*opened)->next() == std::unexpected(Error::corrupt) && (*opened)->next_audio_pts() == 0us);
  return host.valid;
}
} // namespace

int main() {
  if (!playback() || !malformed() || !failures(Fault::status, Error::corrupt) ||
      !failures(Fault::stale, Error::corrupt) || !failures(Fault::io, Error::io) ||
      !failures(Fault::stop, Error::cancelled) || !failures(Fault::revoke, Error::cancelled)) return 1;
  std::cout << "Range AVI: indexed seek, bounded reads, retry cursor and revocation OK (memory transport)\n";
  return 0;
}

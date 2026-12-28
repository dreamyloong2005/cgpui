#include "cgpui/media/range_wave.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui::media;
using namespace std::string_literals;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

// PCM16 mono, 8 kHz, 128 KiB of silence. No network or filesystem access.
constexpr std::uint8_t header[] = {
    'R','I','F','F', 36,0,2,0, 'W','A','V','E', 'f','m','t',' ', 16,0,0,0,
    1,0, 1,0, 0x40,0x1f,0,0, 0x80,0x3e,0,0, 2,0,16,0, 'd','a','t','a', 0,0,2,0};
static_assert(sizeof(header) == 44);
constexpr auto total = sizeof(header) + 131072;
constexpr auto tag = "\"revision-1\"";
enum class Fault { none, status, first, last, total_size, short_write, excess, stale, encoded, exception, io, stop, revoke };

struct Host {
  std::stop_source stopped, revoked;
  Fault fault = Fault::none;
  unsigned requests = 0;
  bool valid = true;

  RangeGrant grant() {
    ReadRange read = [this](std::uint64_t first, std::span<std::uint8_t> data, std::string_view etag,
                            std::stop_token stop) -> Result<RangeReply> {
      ++requests;
      if (etag != tag || stop.stop_requested() || data.empty() || data.size() > 65536 ||
          (requests == 1 ? first != 0 || data.size() != 44 : first != 44)) {
        valid = false;
        return std::unexpected(Error::io);
      }
      if (!first) std::ranges::copy(header, data.begin());
      else std::ranges::fill(data, 0);
      RangeReply reply{206, first, first + data.size() - 1, total, data.size(), tag, true};
      switch (fault) {
        case Fault::none: break;
        case Fault::status: reply.status = 200; break;
        case Fault::first: ++reply.first; break;
        case Fault::last: ++reply.last; break;
        case Fault::total_size: ++reply.total; break;
        case Fault::short_write: --reply.written; break;
        case Fault::excess: ++reply.written; break;
        case Fault::stale: reply.etag = "\"revision-2\""; break;
        case Fault::encoded: reply.identity_encoding = false; break;
        case Fault::exception: throw std::runtime_error("transport failed");
        case Fault::io: return std::unexpected(Error::io);
        case Fault::stop: stopped.request_stop(); valid = stop.stop_requested(); break;
        case Fault::revoke: revoked.request_stop(); valid = stop.stop_requested(); break;
      }
      return reply;
    };
    return {true, total, tag, read, revoked.get_token()};
  }
};

bool grants() {
  Host host;
  auto grant = host.grant();
  grant.authorized = false;
  CHECK(open_range_wave(grant) == std::unexpected(Error::unavailable));
  grant = host.grant();
  grant.read = {};
  CHECK(!open_range_wave(grant));
  grant = host.grant();
  grant.bytes = 1ULL << 40;
  CHECK(!open_range_wave(grant));
  grant = host.grant();
  for (const auto& invalid : {""s, "\"\""s, "unquoted"s, "W/\"weak\""s, "\"a\"b\""s, "\"a\\b\""s,
                              "\"a b\""s, "\"a\nb\""s, "\"a\0b\""s, "\"\x7f\""s, "\"\x80\""s,
                              '"' + std::string(127, 'x') + '"'}) {
    grant.etag = invalid;
    CHECK(!open_range_wave(grant));
  }
  host.stopped.request_stop();
  CHECK(open_range_wave(host.grant(), host.stopped.get_token()) == std::unexpected(Error::cancelled));
  host.revoked.request_stop();
  CHECK(open_range_wave(host.grant()) == std::unexpected(Error::cancelled));
  CHECK(!host.requests);
  return true;
}

bool reject(Fault fault, Error expected) {
  Host opening;
  opening.fault = fault;
  CHECK(open_range_wave(opening.grant(), opening.stopped.get_token()) == std::unexpected(expected));
  CHECK(opening.valid && opening.requests == 1);

  Host host;
  auto opened = open_range_wave(host.grant());
  CHECK(opened && host.valid && host.requests == 1);
  auto& decoder = **opened;
  host.fault = fault;
  CHECK(decoder.next(host.stopped.get_token()) == std::unexpected(expected));
  CHECK(host.valid && host.requests == 2 && !decoder.audio_finished() && decoder.next_audio_pts() == Time{});
  host.fault = Fault::none;
  if (fault == Fault::revoke) {
    CHECK(decoder.next() == std::unexpected(Error::cancelled) && host.requests == 2);
  } else {
    // Failure must not commit the cursor or cache, even after all bytes were written.
    const auto retried = decoder.next();
    CHECK(retried && host.valid && host.requests == 3);
    const auto* audio = std::get_if<AudioBlock>(&*retried);
    CHECK(audio && audio->pts == Time{} && !audio->pcm.empty());
  }
  return true;
}

bool cached() {
  Host host;
  auto opened = open_range_wave(host.grant());
  CHECK(opened && host.valid && host.requests == 1);
  auto& decoder = **opened;
  host.stopped.request_stop();
  CHECK(decoder.next(host.stopped.get_token()) == std::unexpected(Error::cancelled) && host.requests == 1);
  CHECK(decoder.next() && decoder.next() && host.valid && host.requests == 2);
  const auto cursor = decoder.next_audio_pts();
  CHECK(decoder.next(host.stopped.get_token()) == std::unexpected(Error::cancelled));
  CHECK(cursor && decoder.next_audio_pts() == cursor && decoder.next() && host.requests == 2);
  host.revoked.request_stop();
  CHECK(decoder.next() == std::unexpected(Error::cancelled));
  CHECK(decoder.next() == std::unexpected(Error::cancelled) && host.requests == 2);
  return true;
}
} // namespace

int main() {
  if (!grants() || !cached()) return 1;
  for (auto fault : {Fault::status, Fault::first, Fault::last, Fault::total_size, Fault::short_write,
                     Fault::excess, Fault::stale, Fault::encoded})
    if (!reject(fault, Error::corrupt)) return 1;
  if (!reject(Fault::exception, Error::io) || !reject(Fault::io, Error::io) ||
      !reject(Fault::stop, Error::cancelled) || !reject(Fault::revoke, Error::cancelled)) return 1;
  std::cout << "Range WAVE: grants, responses, retry cursor and revocation OK (memory transport)\n";
  return 0;
}

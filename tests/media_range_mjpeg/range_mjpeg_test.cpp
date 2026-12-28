#include "cgpui/media/range_avi.hpp"
#include "cgpui/media/range_mjpeg.hpp"
#include "../media_range_avi/clip.hpp"
#include "clip.hpp"

#include <cstring>
#include <iostream>
#include <utility>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using namespace range_mjpeg_clip;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

enum class Fault { none, stale, stop, revoke };

struct Host {
  explicit Host(Bytes data = indexed()) : bytes(std::move(data)) {}
  Bytes bytes;
  const std::size_t movie = bytes.find("movi") + 4, table = bytes.rfind("idx1");
  std::stop_source stopped, revoked;
  Fault fault = Fault::none;
  unsigned calls = 0, media_reads = 0;
  bool valid = true;

  RangeGrant grant() {
    ReadRange read = [this](std::uint64_t first, std::span<std::uint8_t> out, std::string_view etag,
                            std::stop_token stop) -> Result<RangeReply> {
      ++calls;
      if (stop.stop_requested() || etag != "\"v1\"" || out.empty() || out.size() > 65536 ||
          first >= bytes.size() || out.size() > bytes.size() - first) {
        valid = false;
        return std::unexpected(Error::io);
      }
      const auto end = first + out.size();
      std::memcpy(out.data(), bytes.data() + first, out.size());
      RangeReply reply{206, first, end - 1, bytes.size(), out.size(), "\"v1\"", true};
      if (first < table && end > movie) {
        ++media_reads;
        valid = valid && first >= movie && end <= table;
        if (first == movie + 65536) {
          if (fault == Fault::stale) reply.etag = "\"v2\"";
          if (fault == Fault::stop) stopped.request_stop();
          if (fault == Fault::revoke) revoked.request_stop();
          if (fault == Fault::stop || fault == Fault::revoke) valid = valid && stop.stop_requested();
        }
      }
      return reply;
    };
    return {true, bytes.size(), "\"v1\"", read, revoked.get_token()};
  }
};

bool picture(const Result<Sample>& sample, Time pts) {
  CHECK(sample && std::holds_alternative<VideoFrame>(*sample));
  const auto& frame = std::get<VideoFrame>(*sample);
  CHECK(frame.pts == pts && frame.duration == 40ms && frame.rgba.size() == 8 * 16 * 4);
  const auto& p = frame.rgba;
  if (pts == 0us) {
    CHECK(p[0] == 141 && p[1] == 84 && p[2] == 39 && p[3] == 255);
    CHECK(p[508] == 115 && p[509] == 172 && p[510] == 217 && p[511] == 255);
  } else {
    CHECK(p[0] == 128 && p[1] == 128 && p[2] == 128 && p[3] == 255);
  }
  return true;
}

bool policies() {
  Host source;
  auto denied = source.grant();
  denied.authorized = false;
  CHECK(open_range_mjpeg(denied) == std::unexpected(Error::unavailable));
  source.stopped.request_stop();
  CHECK(open_range_mjpeg(source.grant(), source.stopped.get_token()) == std::unexpected(Error::cancelled));
  CHECK(!source.calls && open_range_avi(source.grant()) == std::unexpected(Error::unsupported));
  CHECK(source.valid && !source.media_reads);
  Host dib{range_clip::clip()};
  CHECK(open_range_avi(dib.grant()));
  CHECK(open_range_mjpeg(dib.grant()) == std::unexpected(Error::unsupported));
  CHECK(dib.valid && !dib.media_reads);
  auto opened = open_range_mjpeg(source.grant());
  CHECK(opened && source.valid && !source.media_reads);
  auto& decoder = **opened;
  CHECK(decoder.audio_finished() && !decoder.next_audio_pts() && decoder.format().duration == 80ms);
  CHECK(picture(decoder.next(), 0us) && source.media_reads == 2);
  const auto calls = source.calls;
  source.revoked.request_stop(); // Even the already buffered second picture is now forbidden.
  CHECK(decoder.next() == std::unexpected(Error::cancelled) && !decoder.video_finished());
  CHECK(decoder.seek(0us) == std::unexpected(Error::cancelled) && source.calls == calls && source.valid);
  return true;
}

bool late_failure(Fault fault, Error expected) {
  Host source;
  auto opened = open_range_mjpeg(source.grant());
  CHECK(opened && !source.media_reads);
  auto& decoder = **opened;
  source.fault = fault;
  CHECK(decoder.next(source.stopped.get_token()) == std::unexpected(expected));
  CHECK(source.valid && source.media_reads == 2 && !decoder.video_finished());
  const auto calls = source.calls;
  source.fault = Fault::none;
  if (fault == Fault::revoke) {
    CHECK(decoder.next() == std::unexpected(Error::cancelled) && source.calls == calls);
    CHECK(open_range_mjpeg(source.grant()) == std::unexpected(Error::cancelled) && source.calls == calls);
  } else {
    CHECK(picture(decoder.next(), 0us) && source.media_reads == 4);
    CHECK(picture(decoder.next(), 40ms) && decoder.video_finished() && source.media_reads == 4);
    const auto end = decoder.next();
    CHECK(end && std::holds_alternative<End>(*end) && source.valid);
  }
  return true;
}

bool corrupt_packet(Host& source) {
  auto opened = open_range_mjpeg(source.grant());
  CHECK(opened && !source.media_reads);
  auto& decoder = **opened;
  CHECK(decoder.next() == std::unexpected(Error::corrupt));
  CHECK(decoder.next() == std::unexpected(Error::corrupt) && !decoder.video_finished());
  const auto calls = source.calls;
  CHECK(decoder.seek(40ms) && source.calls == calls && picture(decoder.next(), 40ms));
  return source.valid && decoder.video_finished();
}

bool corruptions() {
  Host index;
  index.bytes.replace(index.table + 8, 4, "00db");
  CHECK(open_range_mjpeg(index.grant()) == std::unexpected(Error::corrupt) && !index.media_reads && index.valid);
  Host header;
  header.bytes.replace(header.movie, 4, "00db");
  CHECK(corrupt_packet(header));
  Host size;
  put(size.bytes, size.movie + 4, 12);
  CHECK(corrupt_packet(size));
  auto truncated = large_picture();
  truncated.pop_back();
  Host no_eoi{indexed(truncated)};
  CHECK(corrupt_packet(no_eoi));
  Host two_fields{indexed(mjpeg_fixture::jpeg(true) + mjpeg_fixture::jpeg(false))};
  CHECK(corrupt_packet(two_fields));
  return true;
}
} // namespace

int main() {
  if (!policies() || !late_failure(Fault::stale, Error::corrupt) || !late_failure(Fault::stop, Error::cancelled) ||
      !late_failure(Fault::revoke, Error::cancelled) || !corruptions()) return 1;
  std::cout << "Range MJPEG: indexed packets, bounded reads, retry and revocation OK (memory transport)\n";
  return 0;
}

#include "cgpui/media/http_avi.hpp"
#include "../support/media_loopback_origin.hpp"

#include <chrono>
#include <cstddef>
#include <iostream>
#include <stop_token>
#include <string>
#include <variant>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "HTTP AVI line " << __LINE__ << '\n'; return false; } } while (false)

bool offline() {
  // Keep the URL empty even if authorization or cancellation regresses.
  HttpRangeGrant grant{};
  CHECK(grant.access == HttpRangeAccess::denied);
  CHECK(open_http_avi(grant) == std::unexpected(Error::unavailable));
  std::stop_source stopped;
  stopped.request_stop();
  grant.access = HttpRangeAccess::loopback_test;
  CHECK(open_http_avi(grant, stopped.get_token()) == std::unexpected(Error::cancelled));
  grant.revoked = stopped.get_token();
  CHECK(open_http_avi(grant) == std::unexpected(Error::cancelled));
  return true;
}

HttpRangeGrant grant(const std::string& base, const char* path, std::stop_token revoked = {}) {
  return {HttpRangeAccess::loopback_test, base + path, 446252, "\"fixture-1\"", revoked};
}

bool frame_pair(Decoder& decoder, int n) {
  const auto pts = n * 40ms;
  CHECK(!decoder.video_finished() && !decoder.audio_finished() && decoder.next_audio_pts() == pts);
  const auto video = decoder.next();
  CHECK(video);
  const auto* frame = std::get_if<VideoFrame>(&*video);
  CHECK(frame && frame->pts == pts && frame->duration == 40ms);
  const auto& p = frame->rgba;
  CHECK(p.size() == 128 * 96 * 4);
  for (std::size_t i = 0; i < p.size(); i += 4)
    CHECK(p[i] == 100 && p[i + 1] == 50 && p[i + 2] == n + 1 && p[i + 3] == 255);

  CHECK(decoder.next_audio_pts() == pts && !decoder.audio_finished());
  const auto audio = decoder.next();
  CHECK(audio);
  const auto* block = std::get_if<AudioBlock>(&*audio);
  CHECK(block && block->pts == pts && block->pcm.size() == 3840);
  if (n == 0) {
    CHECK(block->pcm[108 * 2] == 2048 && block->pcm[114 * 2 + 1] == -1024);
  } else {
    for (const auto sample : block->pcm) CHECK(sample == 0);
  }
  return true;
}

bool loopback(const std::string& base) {
  CHECK(media_test::loopback_origin(base));
  std::stop_source revoked;
  auto opened = open_http_avi(grant(base, "/ok.avi", revoked.get_token()));
  CHECK(opened && *opened);
  auto& decoder = **opened;
  const auto f = decoder.format();
  CHECK(f.width == 128 && f.height == 96 && f.duration == 400ms && f.video_start == 0us);
  CHECK(f.sample_rate == 48000 && f.channels == 2);

  // The server allows three metadata reads, then only the requested frame windows.
  CHECK(decoder.seek(360ms) && frame_pair(decoder, 9));
  CHECK(decoder.video_finished() && decoder.audio_finished() && !decoder.next_audio_pts());
  const auto end = decoder.next();
  CHECK(end && std::holds_alternative<End>(*end));

  CHECK(decoder.seek(80ms));
  CHECK(decoder.next() == std::unexpected(Error::corrupt)); // Stale ETag, not a new revision grant.
  CHECK(frame_pair(decoder, 2)); // Retry at the same cursor, without another seek.
  CHECK(decoder.seek(0us) && frame_pair(decoder, 0));

  // This pair still fits in the most recent window. Revocation covers cached data too.
  CHECK(decoder.seek(0us) && decoder.next_audio_pts() == 0us);
  revoked.request_stop();
  CHECK(decoder.next() == std::unexpected(Error::cancelled));
  CHECK(decoder.seek(0us) == std::unexpected(Error::cancelled));
  CHECK(open_http_avi(grant(base, "/wrong.avi")) == std::unexpected(Error::corrupt));
  return true;
}
} // namespace

int main(int argc, char** argv) {
  if (argc == 1) {
    if (!offline()) return 1;
    std::cout << "Range AVI HTTP: denial and cancellation OK (offline only)\n";
    return 0;
  }
  if (argc != 2 || !loopback(argv[1])) return 1;
  std::cout << "Range AVI HTTP: indexed seek, retry and EOS OK (loopback only)\n";
}

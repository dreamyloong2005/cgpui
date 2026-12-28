#include "cgpui/media/http_mjpeg.hpp"
#include "../media_mjpeg/sync_picture.hpp"
#include "../support/media_loopback_origin.hpp"
#include "session.hpp"

#include <chrono>
#include <iostream>
#include <stop_token>
#include <string>
#include <variant>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;

bool offline() {
  HttpRangeGrant grant{};
  CHECK(grant.access == HttpRangeAccess::denied);
  CHECK(open_http_mjpeg(grant) == std::unexpected(Error::unavailable));
  std::stop_source stopped;
  stopped.request_stop();
  grant.access = HttpRangeAccess::loopback_test;
  CHECK(open_http_mjpeg(grant, stopped.get_token()) == std::unexpected(Error::cancelled));
  grant.revoked = stopped.get_token();
  CHECK(open_http_mjpeg(grant) == std::unexpected(Error::cancelled));
  return true;
}

HttpRangeGrant grant(const std::string& base, std::stop_token revoked) {
  return {HttpRangeAccess::loopback_test, base + "/sync-mjpeg.avi", 1'214'058, "\"fixture-1\"", revoked};
}

bool pair(Decoder& decoder, int n, bool partial) {
  const auto at = n * 40ms + (partial ? 2230us : 0us);
  const auto audio_at = n * 40ms + (partial ? 2250us : 0us);
  CHECK(!decoder.video_finished() && !decoder.audio_finished() && decoder.next_audio_pts() == audio_at);
  const auto video = decoder.next();
  CHECK(video);
  const auto* frame = std::get_if<VideoFrame>(&*video);
  CHECK(frame && frame->pts == at && frame->duration == (n + 1) * 40ms - at);
  CHECK(mjpeg_sync::picture(*frame, n));
  const auto audio = decoder.next();
  CHECK(audio);
  const auto* block = std::get_if<AudioBlock>(&*audio);
  CHECK(block && block->pts == audio_at && block->pcm.size() == (partial ? 3624u : 3840u));
  if (partial) {
    // Sample frames 108 and 114 carry the left and right reference peaks.
    CHECK(block->pcm[0] == 2048 && block->pcm[13] == -1024);
  } else {
    for (const auto value : block->pcm) CHECK(value == 0);
  }
  return true;
}

bool loopback(const std::string& base) {
  CHECK(media_test::loopback_origin(base));
  std::stop_source revoke;
  const auto first = grant(base, revoke.get_token());
  auto opened = open_http_mjpeg(first);
  CHECK(opened && *opened);
  auto& decoder = **opened;
  const auto f = decoder.format();
  CHECK(f.width == 128 && f.height == 80 && f.duration == 6s && f.sample_rate == 48000 && f.channels == 2);
  CHECK(decoder.seek(5960ms) && pair(decoder, 149, false));
  const auto end = decoder.next();
  CHECK(end && std::holds_alternative<End>(*end) && decoder.video_finished() && decoder.audio_finished());

  constexpr auto target = 1s + 2230us;
  CHECK(decoder.seek(target));
  CHECK(decoder.next() == std::unexpected(Error::corrupt)); // Stale ETag.
  CHECK(pair(decoder, 25, true)); // Same cursor; no second seek.
  CHECK(revoke.request_stop());
  CHECK(decoder.next() == std::unexpected(Error::cancelled)); // Frame 26 is in cache.
  CHECK(decoder.seek(target) == std::unexpected(Error::cancelled));
  CHECK(open_http_mjpeg(first) == std::unexpected(Error::cancelled));

  // Explicitly reapprove the same version. Neither the old index nor the
  // cached window may substitute for the new grant's reads.
  std::stop_source renewed;
  auto fresh = open_http_mjpeg(grant(base, renewed.get_token()));
  CHECK(fresh && *fresh && (*fresh)->seek(target));
  CHECK(pair(**fresh, 25, true) && pair(**fresh, 26, false));
  CHECK(decoder.next() == std::unexpected(Error::cancelled));
  auto wrong = grant(base, {});
  wrong.url = base + "/wrong.avi";
  CHECK(open_http_mjpeg(wrong) == std::unexpected(Error::corrupt));
  CHECK(mjpeg_session::exercise([&](std::stop_token token) { return grant(base, token); }));
  return true;
}
} // namespace

int main(int argc, char** argv) {
  if (argc == 1) {
    if (!offline()) return 1;
    std::cout << "Range MJPEG HTTP: denial and cancellation OK (offline only)\n";
    return 0;
  }
  if (argc != 2 || !loopback(argv[1])) return 1;
  std::cout << "Range MJPEG HTTP: seek, retry, suspend and reauthorization with fake output OK (loopback only)\n";
}

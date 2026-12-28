#include "cgpui/media/http_wave.hpp"
#include "../support/media_loopback_origin.hpp"

#include <chrono>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <stop_token>
#include <string>
#include <variant>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "HTTP WAVE line " << __LINE__ << '\n'; return false; } } while (false)

bool offline() {
  // No URL is supplied, even if cancellation or authorization regresses.
  HttpWaveGrant grant{};
  const auto denied = open_http_wave(grant);
  CHECK(!denied && denied.error() == Error::unavailable);
  std::stop_source stopped;
  stopped.request_stop();
  grant.access = WaveAccess::loopback_test;
  const auto cancelled = open_http_wave(grant, stopped.get_token());
  CHECK(!cancelled && cancelled.error() == Error::cancelled);
  grant.revoked = stopped.get_token();
  const auto revoked = open_http_wave(grant);
  CHECK(!revoked && revoked.error() == Error::cancelled);
  return true;
}

HttpWaveGrant grant(const std::string& base, const char* path, std::stop_token revoked = {}) {
  return {WaveAccess::loopback_test, base + path, 160044, "\"fixture-1\"", revoked};
}

bool block(Decoder& decoder, unsigned& frame) {
  const auto pts = frame * 125us;
  CHECK(!decoder.audio_finished() && decoder.next_audio_pts() == pts);
  const auto result = decoder.next();
  CHECK(result);
  const auto* audio = std::get_if<AudioBlock>(&*result);
  CHECK(audio && audio->pts == pts && !audio->pcm.empty() && audio->pcm.size() <= 320);
  for (const auto value : audio->pcm) {
    CHECK(frame < 80000 && value == static_cast<std::int16_t>(frame % 32768));
    ++frame;
  }
  return true;
}

bool playback(const std::string& base) {
  std::stop_source revoked, stopped;
  stopped.request_stop();
  auto opened = open_http_wave(grant(base, "/ok.wav", revoked.get_token()));
  CHECK(opened && *opened);
  auto& decoder = **opened;
  const auto format = decoder.format();
  CHECK(format.sample_rate == 8000 && format.channels == 1 && format.duration == 10s);
  CHECK(!format.width && !format.height && decoder.video_finished());

  unsigned frame = 0;
  CHECK(block(decoder, frame));
  const auto before = decoder.next_audio_pts();
  const auto cancelled = decoder.next(stopped.get_token());
  CHECK(!cancelled && cancelled.error() == Error::cancelled);
  const auto denied = decoder.seek(8s, stopped.get_token());
  CHECK(!denied && denied.error() == Error::cancelled && decoder.next_audio_pts() == before);

  // Seek inside the first cached 64 KiB. The server rejects any extra GET.
  CHECK(decoder.seek(1s));
  frame = 8000;
  CHECK(block(decoder, frame));
  CHECK(decoder.seek(8s));
  frame = 64000;
  while (frame < 80000) CHECK(block(decoder, frame));
  CHECK(frame == 80000 && decoder.audio_finished() && !decoder.next_audio_pts());
  const auto end = decoder.next();
  CHECK(end && std::holds_alternative<End>(*end));

  CHECK(decoder.seek(9s) && decoder.next_audio_pts() == 9s);
  revoked.request_stop();
  const auto cached = decoder.next();
  CHECK(!cached && cached.error() == Error::cancelled);
  return true;
}

bool loopback(const std::string& base) {
  CHECK(media_test::loopback_origin(base));
  CHECK(playback(base));
  for (const auto* path : {"/redirect.wav", "/whole.wav", "/changed.wav",
                           "/encoded.wav", "/wrong.wav", "/short.wav"}) {
    const auto rejected = open_http_wave(grant(base, path));
    CHECK(!rejected && (rejected.error() == Error::io || rejected.error() == Error::corrupt));
  }
  return true;
}
} // namespace

int main(int argc, char** argv) {
  if (argc == 1) {
    if (!offline()) return 1;
    std::cout << "Range WAVE HTTP: denial and cancellation OK (offline only)\n";
    return 0;
  }
  if (argc != 2 || !loopback(argv[1])) return 1;
  std::cout << "Range WAVE HTTP: seek, EOS, response rejection OK (loopback only)\n";
}

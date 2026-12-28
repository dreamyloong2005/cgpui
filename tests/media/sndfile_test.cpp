#include "cgpui/media/sndfile.hpp"
#include <iostream>

#ifdef __linux__
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <string>
#include <thread>
#include <unistd.h>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)
constexpr int rate = 48'000, frames = rate * 6;

// Independent of both the fixture generator's lookup table and file type.
int tone(int sample, int channel) {
  const auto i = sample % rate;
  if (i >= 1920) return 0;
  const auto gain = std::min({i, 1919 - i, 96});
  const auto angle = std::numbers::pi * i * (channel + 1) / 24;
  return static_cast<int>(std::lround(2048 * std::sin(angle))) * gain / (96 * (channel + 1));
}

bool decode(Decoder& decoder, int start) {
  int next = start;
  while (next < frames) {
    CHECK(!decoder.audio_finished());
    const auto sample = decoder.next();
    if (!sample) std::cerr << "frame=" << next << " error=" << int(sample.error()) << '\n';
    CHECK(sample);
    const auto* block = std::get_if<AudioBlock>(&*sample);
    CHECK(block && block->pts == Time(next * 1'000'000LL / rate));
    CHECK(!block->pcm.empty() && block->pcm.size() % 2 == 0 && block->pcm.size() <= 2 * rate / 25);
    CHECK(block->pcm.size() / 2 <= static_cast<std::size_t>(frames - next));
    for (std::size_t i = 0; i < block->pcm.size(); i += 2, ++next) {
      CHECK(block->pcm[i] == tone(next, 0));
      CHECK(block->pcm[i + 1] == tone(next, 1));
    }
  }
  CHECK(decoder.audio_finished());
  for (int i = 0; i < 2; ++i) {
    const auto end = decoder.next();
    CHECK(end && std::holds_alternative<End>(*end));
  }
  std::cout << "start_frame=" << start << " checked_pcm_frames=" << next - start << '\n';
  return true;
}

bool exercise(const std::filesystem::path& path) {
  std::cout << "sndfile: " << path.filename() << '\n';
  std::stop_source cancel;
  cancel.request_stop();
  const auto token = cancel.get_token();
  const auto stopped = std::unexpected(Error::cancelled);
  CHECK(open_sndfile(path, token) == stopped);
  auto open = open_sndfile(path);
  if (!open) std::cerr << "open_sndfile error=" << int(open.error()) << '\n';
  CHECK(open && *open);
  auto& decoder = **open;
  const auto f = decoder.format();
  CHECK(f.duration == 6s && f.sample_rate == rate && f.channels == 2 && !f.width && !f.height);
  CHECK(decoder.seek(3s, token) == stopped && decoder.next(token) == stopped);
  CHECK(decoder.seek(-1us) == std::unexpected(Error::seek));
  CHECK(decoder.seek(6s + 1us) == std::unexpected(Error::seek));
  CHECK(decoder.seek(Time::max()) == std::unexpected(Error::seek));
  CHECK(decode(decoder, 0));
  CHECK(decoder.seek(3s) && decode(decoder, 3 * rate));
  CHECK(decoder.seek(3s + 1us) && decode(decoder, 3 * rate + 1));
  CHECK(decoder.seek(6s - 21us) && decode(decoder, frames - 1));
  CHECK(decoder.seek(6s - 1us) && decode(decoder, frames));
  CHECK(decoder.seek(1s) && !decoder.audio_finished());
  CHECK(decoder.seek(6s) && decode(decoder, frames));
  CHECK(decoder.seek(0us) && decode(decoder, 0));
  return true;
}

bool float_wave() {
  // Mono, 8 kHz, four IEEE floats: -2, -.5, .5, 1. No external encoder.
  constexpr unsigned char wave[] = {
      'R','I','F','F', 52,0,0,0, 'W','A','V','E', 'f','m','t',' ', 16,0,0,0, 3,0,1,0,
      0x40,0x1f,0,0, 0,0x7d,0,0, 4,0,32,0, 'd','a','t','a', 16,0,0,0,
      0,0,0,0xc0, 0,0,0,0xbf, 0,0,0,0x3f, 0,0,0x80,0x3f};
  char name[] = "/tmp/cgpui-sndfile-XXXXXX";
  const int fd = mkstemp(name);
  CHECK(fd >= 0);
  struct Temp {
    const char* name;
    int fd;
    ~Temp() { ::close(fd); ::unlink(name); }
  } file{name, fd};
  CHECK(open_sndfile(name) == std::unexpected(Error::corrupt));
  CHECK(::write(fd, wave, sizeof(wave)) == sizeof(wave));
  auto open = open_sndfile(name);
  CHECK(open && *open && (*open)->format().duration == 500us);
  const auto sample = (*open)->next();
  CHECK(sample && (*open)->audio_finished());
  const auto* block = std::get_if<AudioBlock>(&*sample);
  CHECK(block && block->pts == 0us && block->pcm == std::vector<std::int16_t>{-32768, -16384, 16384, 32767});
  return true;
}

bool run(const std::filesystem::path& dir) {
  const auto wav = dir / "sync.wav", flac = dir / "sync.flac";
  CHECK(exercise(wav));
  CHECK(open_sndfile({}) == std::unexpected(Error::io));
  CHECK(open_sndfile(dir) == std::unexpected(Error::io));
  CHECK(open_sndfile("/dev/null") == std::unexpected(Error::io));
  CHECK(open_sndfile("https://example.invalid/audio") == std::unexpected(Error::io));
  CHECK(open_sndfile(wav.native() + '\0' + "tail") == std::unexpected(Error::io));
  CHECK(float_wave());
  std::error_code ec;
  if (std::filesystem::exists(flac, ec)) CHECK(exercise(flac));
  else {
    CHECK(!ec);
    std::cout << "SKIP: optional sync.flac not found\n";
  }
  std::cout << "sndfile: PCM, seek, EOS and cancellation OK; no audio device tested\n";
  return true;
}
#undef CHECK
} // namespace
#endif

int main() {
#ifdef __linux__
  const auto* root = std::getenv("CGPUI_MEDIA_FIXTURE");
  if (!root || !*root) {
    std::cout << "SKIP: set CGPUI_MEDIA_FIXTURE to a directory with sync.wav and optional sync.flac\n";
    return 0;
  }
  bool ok = false;
  std::jthread worker([&] { ok = run(root); });
  worker.join();
  return ok ? 0 : 1;
#else
  std::cout << "SKIP: libsndfile decoder requires Linux\n";
  return 0;
#endif
}

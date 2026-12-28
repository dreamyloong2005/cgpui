#include "cgpui/media/audiofile.hpp"
#include <iostream>

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(__APPLE__) && TARGET_OS_OSX
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <numbers>
#include <string>
#include <thread>

namespace {
namespace fs = std::filesystem;
using namespace cgpui::media;
using namespace std::chrono_literals;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

constexpr int rate = 48000, frames = rate * 6;

int expected_pcm(int sample, int channel) {
  const auto i = sample % rate;
  if (i >= 1920) return 0;
  const auto gain = std::min({i, 1919 - i, 96});
  const auto angle = std::numbers::pi * i * (channel + 1) / 24;
  return static_cast<int>(std::lround(2048 * std::sin(angle))) * gain / (96 * (channel + 1));
}

bool remaining(Decoder& decoder, int start) {
  for (int n = start; n < frames;) {
    const Time pts(n * 1'000'000LL / rate);
    CHECK(!decoder.audio_finished() && decoder.next_audio_pts() == pts);
    const auto sample = decoder.next();
    CHECK(sample);
    const auto* block = std::get_if<AudioBlock>(&*sample);
    CHECK(block && block->pts == pts);
    CHECK(block->pcm.size() == static_cast<std::size_t>(std::min(frames - n, rate / 25)) * 2);
    for (std::size_t i = 0; i < block->pcm.size(); i += 2, ++n) {
      CHECK(block->pcm[i] == expected_pcm(n, 0));
      CHECK(block->pcm[i + 1] == expected_pcm(n, 1));
    }
  }
  CHECK(decoder.audio_finished() && !decoder.next_audio_pts());
  for (int i = 0; i < 2; ++i) {
    const auto end = decoder.next();
    CHECK(end && std::holds_alternative<End>(*end));
  }
  return true;
}

bool stereo(const fs::path& file) {
  std::stop_source cancel;
  cancel.request_stop();
  const auto token = cancel.get_token();
  CHECK(open_audiofile(file, token) == std::unexpected(Error::cancelled));
  auto open = open_audiofile(file);
  if (!open) std::cerr << "open_audiofile error=" << int(open.error()) << '\n';
  CHECK(open && *open);
  auto& decoder = **open;
  const auto f = decoder.format();
  CHECK(f.duration == 6s && f.sample_rate == rate && f.channels == 2);
  CHECK(!f.width && !f.height && decoder.video_finished());
  CHECK(decoder.seek(2s, token) == std::unexpected(Error::cancelled));
  CHECK(decoder.next(token) == std::unexpected(Error::cancelled));
  CHECK(decoder.seek(-1us) == std::unexpected(Error::seek));
  CHECK(decoder.seek(Time::max()) == std::unexpected(Error::seek));
  CHECK(remaining(decoder, 0));
  CHECK(decoder.seek(3s + 1us) && remaining(decoder, 3 * rate + 1));
  CHECK(decoder.seek(6s - 21us) && remaining(decoder, frames - 1));
  CHECK(decoder.seek(6s - 1us) && remaining(decoder, frames));
  CHECK(decoder.seek(1s) && decoder.next_audio_pts() == 1s);
  CHECK(decoder.seek(6s) && remaining(decoder, frames));
  CHECK(decoder.seek(0us) && remaining(decoder, 0));
  return true;
}

bool mono(const fs::path& file, const auto& bytes) {
  struct Temporary {
    fs::path path;
    ~Temporary() { std::error_code ec; fs::remove(path, ec); }
  } tmp{file};
  std::ofstream out(file, std::ios::binary);
  CHECK(out && open_audiofile(file) == std::unexpected(Error::corrupt));
  out.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
  out.close();
  CHECK(out);
  auto open = open_audiofile(file);
  CHECK(open && *open);
  auto& reader = **open;
  const auto f = reader.format();
  CHECK(f.sample_rate == 8000 && f.channels == 1 && f.duration == 500us);
  const auto all = reader.next();
  CHECK(all && reader.audio_finished());
  CHECK(std::get<AudioBlock>(*all).pcm == std::vector<std::int16_t>{-32768, -1, 1, 32767});
  CHECK(reader.seek(126us) && reader.next_audio_pts() == 250us);
  const auto tail = reader.next();
  CHECK(tail && std::get<AudioBlock>(*tail).pcm == std::vector<std::int16_t>{1, 32767});
  return true;
}

bool local() {
  // Big-endian 8 kHz mono PCM16. AIFF uses an 80-bit rate, CAF uses binary64.
  constexpr unsigned char aiff[] = {
      'F','O','R','M', 0,0,0,54, 'A','I','F','F', 'C','O','M','M', 0,0,0,18,
      0,1, 0,0,0,4, 0,16, 0x40,0x0b,0xfa,0,0,0,0,0,0,0,
      'S','S','N','D', 0,0,0,16, 0,0,0,0, 0,0,0,0, 0x80,0, 0xff,0xff, 0,1, 0x7f,0xff};
  constexpr unsigned char caf[] = {
      'c','a','f','f', 0,1,0,0, 'd','e','s','c', 0,0,0,0,0,0,0,32,
      0x40,0xbf,0x40,0,0,0,0,0, 'l','p','c','m', 0,0,0,0, 0,0,0,2, 0,0,0,1, 0,0,0,1, 0,0,0,16,
      'd','a','t','a', 0,0,0,0,0,0,0,12, 0,0,0,0, 0x80,0, 0xff,0xff, 0,1, 0x7f,0xff};
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto dir = fs::temp_directory_path() / ("cgpui-audiofile-" + std::to_string(stamp));
  CHECK(fs::create_directory(dir));
  const bool ok = mono(dir / "a #1.aiff", aiff) && mono(dir / "b.caf", caf);
  CHECK(fs::remove(dir) && ok);
  CHECK(open_audiofile({}) == std::unexpected(Error::io));
  CHECK(open_audiofile(dir.parent_path()) == std::unexpected(Error::io));
  CHECK(open_audiofile("/dev/null") == std::unexpected(Error::io));
  CHECK(open_audiofile("https://example.invalid/test.wav") == std::unexpected(Error::io));
  CHECK(open_audiofile(std::string("/tmp/a\0b", 8)) == std::unexpected(Error::io));
  return true;
}
} // namespace
#endif

int main() {
#if defined(__APPLE__) && TARGET_OS_OSX
  const auto* dir = std::getenv("CGPUI_MEDIA_FIXTURE");
  bool ok = false;
  std::thread worker([&] { ok = local() && (!dir || !*dir || stereo(fs::path(dir) / "sync.wav")); });
  worker.join();
  if (!ok) return 1;
  if (!dir || !*dir) {
    std::cout << "SKIP: set CGPUI_MEDIA_FIXTURE for sync.wav; only AIFF/CAF and path checks ran\n";
    return 0;
  }
  std::cout << "audiofile: WAV frames=288000, AIFF/CAF, seek, EOS and cancellation OK; no device tested\n";
#else
  std::cout << "SKIP: AudioToolbox decoder requires macOS\n";
#endif
  return 0;
}

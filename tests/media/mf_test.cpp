#include "cgpui/media/mf.hpp"
#include "cgpui/media/waveform.hpp"
#include <iostream>

#ifdef _WIN32
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using RGB = std::array<int, 3>;
constexpr RGB palette[]{{51, 211, 186}, {255, 183, 77}, {112, 163, 255},
                        {255, 115, 141}, {179, 143, 255}, {165, 214, 103}};
constexpr RGB muted{41, 57, 78}, white{255, 255, 255};
constexpr int rate = 48'000, samples = 6 * rate;

#define CHECK(...) do { if (!(__VA_ARGS__)) return fail(__LINE__, #__VA_ARGS__); } while (false)

// Independent reference for both containers. The fixture rounds the sine
// before applying its 2ms linear envelope and the right-channel attenuation.
int tone(int sample, int channel) {
  const auto i = sample % rate;
  if (i >= 1920) return 0;
  const auto gain = std::min({i, 1919 - i, 96});
  const auto angle = std::numbers::pi * i * (channel + 1) / 24;
  return static_cast<int>(std::lround(2048 * std::sin(angle))) * gain / (96 * (channel + 1));
}

bool pixels(const VideoFrame& frame, int n) {
  if (frame.rgba.size() != 320 * 180 * 4) return false;
  const auto test = [&](int x, int y, RGB color) {
    const auto* p = frame.rgba.data() + (y * 320 + x) * 4;
    if (RGB{p[0], p[1], p[2]} == color && p[3] == 255) return true;
    std::cerr << "frame " << n << " pixel " << x << ',' << y << " RGBA="
              << +p[0] << ',' << +p[1] << ',' << +p[2] << ',' << +p[3] << '\n';
    return false;
  };
  const auto accent = palette[n / 25];
  const auto edge = 16 + 288 * (n + 1) / 150;
  return test(28, 34, accent) && test(28, 145, {13, 21, 34}) &&
         test(280, 116, n % 25 ? muted : white) && test(edge - 1, 157, accent) &&
         (n == 149 || test(edge, 157, muted));
}

// Audio packet sizes and interleaving order are implementation details.
// Track each stream separately, checking exact seek targets after preroll.
bool decode(Decoder& decoder, bool avi, int second) {
  Waveform envelope(2, samples, 150);
  int audio = second * rate, video = second * 25, gap = 0;
  const auto fail = [&](int line, const char* check) {
    std::cerr << (avi ? "AVI" : "WAV") << " seek_s=" << second << " audio=" << audio
              << " video=" << video << " line=" << line << " failed: " << check << '\n';
    return false;
  };
  for (int i = 0; i <= samples + 150; ++i) {
    const auto sample = decoder.next();
    if (!sample) std::cerr << "next error=" << static_cast<int>(sample.error()) << '\n';
    CHECK(sample);
    if (const auto* block = std::get_if<AudioBlock>(&*sample)) {
      CHECK(block->pts >= 0us && block->pts < 6s);
      const auto at = static_cast<int>((block->pts.count() * rate + 500'000) / 1'000'000);
      // Windows AVI can omit 96 initial PCM frames. Never shift audio
      // back or fabricate them; check the remaining samples at their PTS.
      if (avi && !second && !audio && block->pts == 2ms) gap = audio = 96;
      if (audio != at) std::cerr << "audio pts_us=" << block->pts.count() << " index=" << at << '\n';
      CHECK(audio == at && !block->pcm.empty() && block->pcm.size() % 2 == 0);
      if (!second && !avi) CHECK(envelope.append(block->pcm));
      CHECK(block->pcm.size() <= static_cast<std::size_t>(samples - audio) * 2);
      for (std::size_t j = 0; j < block->pcm.size(); j += 2, ++audio) {
        for (int c = 0; c < 2; ++c) {
          const auto expected = tone(audio, c);
          if (block->pcm[j + c] != expected) {
            std::cerr << "channel=" << c << " expected=" << expected << " actual=" << block->pcm[j + c] << '\n';
            return fail(__LINE__, "PCM");
          }
        }
      }
    } else if (const auto* frame = std::get_if<VideoFrame>(&*sample)) {
      CHECK(avi && frame->pts >= 0us && frame->pts < 6s);
      const auto at = static_cast<int>(frame->pts / 40ms);
      if (frame->pts != video * 40ms || frame->duration != 40ms)
        std::cerr << "video pts_us=" << frame->pts.count() << " duration_us=" << frame->duration.count() << '\n';
      CHECK(video == at && frame->pts == video * 40ms && frame->duration == 40ms);
      CHECK(pixels(*frame, video));
      ++video;
    } else {
      CHECK(std::holds_alternative<End>(*sample) && audio == samples && (!avi || video == 150));
      std::cout << "seek_s=" << second << " missing_leading_pcm_frames=" << gap
                << " decoded_frames=" << audio - second * rate - gap << '\n';
      if (!second && !avi) {
        CHECK(envelope.complete());
        for (std::size_t i = 0; i < 150; ++i) {
          CHECK(envelope.peaks(0)[i] == (i % 25 ? Peak{} : Peak{-2048, 2048}));
          CHECK(envelope.peaks(1)[i] == (i % 25 ? Peak{} : Peak{-1024, 1024}));
        }
      }
      return true;
    }
  }
  return fail(__LINE__, "missing EOS");
}

bool exercise(const std::filesystem::path& directory, bool avi) {
  const auto name = avi ? "sync.avi" : "sync.wav";
  const auto path = directory / name;
  std::stop_source cancel;
  cancel.request_stop();
  const auto token = cancel.get_token();
  const auto stopped = std::unexpected(Error::cancelled);
  const auto fail = [&](int line, const char* check) {
    std::cerr << name << " line=" << line << " failed: " << check << '\n';
    return false;
  };
  CHECK(open_mf(path, token) == stopped);
  auto opened = open_mf(path);
  if (!opened) std::cerr << "open_mf error=" << static_cast<int>(opened.error()) << '\n';
  CHECK(opened && *opened);
  auto& decoder = **opened;
  const auto format = decoder.format();
  std::cout << name << ": duration_us=" << format.duration.count() << " rate=" << format.sample_rate
            << " channels=" << format.channels << " video=" << format.width << 'x' << format.height << '\n';
  CHECK(format.duration == 6s && format.channels == 2 && format.sample_rate == rate);
  CHECK(format.width == (avi ? 320 : 0) && format.height == (avi ? 180 : 0));
  CHECK(decoder.seek(3s, token) == stopped && decoder.next(token) == stopped);
  CHECK(decode(decoder, avi, 0));
  const auto seek = decoder.seek(3s);
  if (!seek) std::cerr << "seek error=" << static_cast<int>(seek.error()) << '\n';
  CHECK(seek);
  CHECK(decode(decoder, avi, 3));
  CHECK(decoder.seek(0us));
  CHECK(decode(decoder, avi, 0));
  CHECK(decoder.seek(6s));
  const auto end = decoder.next();
  CHECK(end && std::holds_alternative<End>(*end) && decoder.seek(-1us) == std::unexpected(Error::seek));
  std::cout << name << ": MF decode ok, video=" << (avi ? 150 : 0)
            << ", EOS/seek/cancellation ok; no playback or device output tested\n";
  return true;
}
#undef CHECK
} // namespace
#endif

int main() {
#ifdef _WIN32
  const auto* value = _wgetenv(L"CGPUI_MEDIA_FIXTURE");
  if (!value || !*value) {
    std::cout << "SKIP: set CGPUI_MEDIA_FIXTURE to a directory containing sync.wav and sync.avi\n";
    return 0;
  }
  const std::filesystem::path directory(value);
  bool ok = false;
  std::jthread worker([&] { ok = exercise(directory, false) && exercise(directory, true); });
  worker.join();
  return ok ? 0 : 1;
#else
  std::cout << "SKIP: Media Foundation decode requires Windows\n";
  return 0;
#endif
}

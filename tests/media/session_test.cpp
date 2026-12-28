#include "cgpui/media/session.hpp"

#include <algorithm>
#include <atomic>
#include <iostream>
#include <limits>
#include <thread>
#include <utility>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Samples = std::vector<Sample>;
using PCM = std::vector<std::int16_t>;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

struct Source final : Decoder {
  Format f;
  Samples samples;
  std::size_t i = 0, last_audio = 0;
  Source(Format spec, Samples data) : f(spec), samples(std::move(data)) {
    for (std::size_t n = 0; n < samples.size(); ++n)
      if (std::holds_alternative<AudioBlock>(samples[n])) last_audio = n + 1;
  }
  Format format() const override { return f; }
  bool audio_finished() const override { return i >= last_audio; }
  Result<void> seek(Time target, std::stop_token) override { i = target == f.duration ? samples.size() : 0; return {}; }
  Result<Sample> next(std::stop_token) override { return i < samples.size() ? samples[i++] : Sample{End{}}; }
};

struct Probe {
  std::atomic<bool> consume{}, lost{}, running{};
  std::atomic<float> gain{-1};
  PCM pcm;
};

struct Device final : AudioOutput {
  Probe& p;
  OutputStatus clock{};
  explicit Device(Probe& state) : p(state) {}
  Result<void> reset() override { p.pcm.clear(); clock = {}; p.running = false; return {}; }
  Result<void> running(bool run) override { p.running = run; return {}; }
  Result<void> gain(float v) override { p.gain = v; return {}; }
  Result<void> submit(PCM data) override {
    if (data.empty() || data.size() % 2 || data.size() > 3840 || clock.queued >= output_slots)
      return std::unexpected(Error::limit);
    p.pcm.insert(p.pcm.end(), data.begin(), data.end());
    clock.submitted += data.size() / 2;
    ++clock.queued;
    return {};
  }
  Result<OutputStatus> status() override {
    if (p.lost) return std::unexpected(Error::unavailable);
    if (p.consume && p.running) { clock.played = clock.submitted; clock.queued = 0; }
    return clock;
  }
};

struct Fixture {
  Format format{20ms, 48000, 2};
  Samples samples{AudioBlock{2ms, PCM(768, -42)}, AudioBlock{8ms, PCM(1152, 73)}};
  Probe probe;
  MediaSession session{
    [this](const auto&, auto) { return std::make_unique<Source>(format, samples); },
    [this](Format) { return std::make_unique<Device>(probe); }};
  Playback s;
  bool wait(Phase phase) {
    const auto timeout = std::chrono::steady_clock::now() + 5s;
    do {
      s = session.status();
      if (s.phase == phase) return true;
      if (s.error) return false;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < timeout);
    return false;
  }
};

bool pcm() {
  Fixture f;
  auto& session = f.session;
  CHECK(!session.play() && !session.pause() && !session.seek(0s));
  session.set_volume(-1);
  session.set_volume(std::numeric_limits<float>::quiet_NaN());
  session.open("sample");
  CHECK(f.wait(Phase::paused) && !f.probe.running && f.probe.gain == 0);
  CHECK(f.s.metrics.silence_frames == 96 && f.s.metrics.trimmed_frames == 96);
  PCM expected(192, 0);
  expected.resize(960, -42);
  expected.resize(1920, 73);
  CHECK(f.probe.pcm == expected && f.s.metrics.submitted == 960);
  CHECK(!session.seek(-1us) && !session.seek(20001us) && session.play() && !session.play());
  CHECK(f.wait(Phase::playing));
  std::this_thread::sleep_for(45ms);
  CHECK(session.status().position == 0us && session.pause() && f.wait(Phase::paused));
  CHECK(session.seek(10ms) && f.wait(Phase::paused) && f.s.position == 10ms);
  CHECK(f.probe.pcm == PCM(960, 73) && !f.s.metrics.played);
  f.probe.consume = true;
  CHECK(session.play() && f.wait(Phase::ended) && f.s.position == 20ms && !f.s.wants_play);
  f.probe.consume = false;
  session.set_volume(10);
  CHECK(session.play() && f.wait(Phase::playing) && f.s.position == 0us && f.probe.gain == 1);
  f.probe.lost = true;
  CHECK(f.wait(Phase::failed) && f.s.error == Error::unavailable && !session.play());
  return true;
}

bool video(bool with_audio) {
  Fixture f;
  f.format = with_audio ? Format{400ms, 48000, 2, 1, 1} : Format{.duration = 400ms, .width = 1, .height = 1};
  f.samples.clear();
  if (with_audio) {
    f.samples.emplace_back(AudioBlock{0s, PCM(21120, 1)}); // >200 ms before the first frame
    f.samples.emplace_back(AudioBlock{220ms, PCM(960, 2)});
  }
  for (int i = 0; i < 20; ++i) f.samples.emplace_back(VideoFrame{i * 20ms, 20ms, {0, 0, 0, 255}});
  f.session.open("video");
  CHECK(f.wait(Phase::paused) && f.s.frame && f.s.frame->pts == 0ms);
  if (with_audio) CHECK(f.s.metrics.submitted == 9600);
  f.probe.consume = true;
  CHECK(f.session.play() && f.wait(Phase::ended));
  CHECK(f.s.frame && f.s.frame->pts == 380ms && f.s.metrics.decoded_video == 20);
  CHECK(f.s.metrics.peak_video_bytes <= 24 && f.s.metrics.peak_buffers <= output_slots);
  CHECK(f.s.metrics.played == (with_audio ? 11040 : 0));
  return true;
}

bool failures() {
  Fixture f;
  const auto fails = [&](Format format, Samples samples, Error error) {
    f.format = format;
    f.samples = std::move(samples);
    f.session.open("bad");
    return f.wait(Phase::failed) && f.s.error == error && !f.s.frame && !f.s.wants_play;
  };
  constexpr Format sound{4s, 48000, 2};
  CHECK(fails({}, {}, Error::unsupported));
  CHECK(fails(sound, {}, Error::corrupt));
  CHECK(fails(sound, {AudioBlock{3s, {1, 2}}}, Error::limit));
  CHECK(fails(sound, {AudioBlock{0s, {1}}}, Error::corrupt));
  CHECK(fails(sound, {AudioBlock{0s, PCM(output_block_bytes / 2 + 2)}}, Error::limit));
  CHECK(fails({1s, 0, 0, 1, 1}, {VideoFrame{0s, 1s, {1}}}, Error::corrupt));
  MediaSession missing([](const auto&, auto) { return std::make_unique<Source>(Format{1s, 8000, 1}, Samples{}); }, {});
  missing.open("sound");
  for (int i = 0; i < 5000 && !missing.status().error; ++i) std::this_thread::sleep_for(1ms);
  CHECK(missing.status().error == Error::unavailable);
  return true;
}
} // namespace

int main() {
  return pcm() && video(true) && video(false) && failures() ? 0 : 1;
}

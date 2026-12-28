// Opt in to the real default endpoint. No playback window or operating-system sleep.
#include <iostream>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
#include "probe_launch.hpp"

#include <chrono>
#include <thread>
#include <utility>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using lab::media::probe::Launch;

struct Counters {
  std::atomic<unsigned> decoders{}, outputs{}, released{};
};

// Count release only after the actual backend has been destroyed.
struct Endpoint final : AudioOutput {
  std::unique_ptr<AudioOutput> device;
  Counters& counters;
  bool muted = false;
  Endpoint(std::unique_ptr<AudioOutput> out, Counters& c) : device(std::move(out)), counters(c) {}
  ~Endpoint() override { device.reset(); ++counters.released; }
  Result<void> reset() override { muted = false; return device->reset(); }
  Result<void> submit(std::vector<std::int16_t> pcm) override {
    if (!muted) return std::unexpected(Error::decode);
    return device->submit(std::move(pcm));
  }
  Result<void> running(bool start) override {
    if (start && !muted) return std::unexpected(Error::decode);
    return device->running(start);
  }
  Result<void> gain(float volume) override {
    if (volume != 0) return std::unexpected(Error::decode);
    auto result = device->gain(volume);
    muted = result.has_value();
    return result;
  }
  bool supports_rate() const override { return device->supports_rate(); }
  Result<void> rate(float speed) override { return device->rate(speed); }
  Result<OutputStatus> status() override { return device->status(); }
};

bool exercise(Launch& launch, Counters& c) {
  MediaSession session([&](const auto& file, auto stop) {
      ++c.decoders;
      return launch.decode(file, stop);
    }, [&](Format f) -> Result<std::unique_ptr<AudioOutput>> {
      if (c.outputs != c.released) return std::unexpected(Error::decode);
      auto result = launch.output(f);
      if (!result || !*result) return result;
      ++c.outputs;
      return std::make_unique<Endpoint>(std::move(*result), c);
    });
  session.set_muted(true);
  session.set_volume(0);
  session.open(launch.file);
  Playback p = session.status();
  const auto source = p.source;
  const auto wait = [&](Phase phase) {
    const auto end = std::chrono::steady_clock::now() + 8s;
    do {
      p = session.status();
      if (p.error || p.source != source || !p.muted || p.volume != 0 || p.metrics.played > p.metrics.submitted)
        return false;
      if (p.phase == phase && (phase != Phase::playing || p.metrics.played >= 12'000)) return true;
      std::this_thread::sleep_for(2ms);
    } while (std::chrono::steady_clock::now() < end);
    return false;
  };
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)
  CHECK(source && wait(Phase::paused) && p.format.duration == 6s && p.format.sample_rate == 48'000);
  CHECK(p.format.channels == 2 && p.format.width == 320 && p.format.height == 180);
  CHECK(session.seek(1234ms) && wait(Phase::paused) && p.position == 1234ms);
  for (bool playing : {false, true}) {
    if (playing) CHECK(session.play() && wait(Phase::playing));
    const auto generation = p.generation;
    const auto before = p.position;
    std::weak_ptr<const VideoFrame> frame = p.frame;
    CHECK(p.frame && session.suspend() && wait(Phase::suspended));
    CHECK(p.generation == generation + 1 && !p.frame && frame.expired() && p.wants_play == playing);
    CHECK(!p.needs_poll() && !p.metrics.played && !p.metrics.submitted && c.outputs == c.released);
    const auto frozen = p.position;
    CHECK(playing ? frozen >= before : frozen == before);
    std::this_thread::sleep_for(150ms);
    p = session.status();
    CHECK(p.phase == Phase::suspended && p.position == frozen && p.generation == generation + 1);
    CHECK(session.resume() && wait(playing ? Phase::playing : Phase::paused));
    CHECK(c.decoders == 1 && c.outputs == (playing ? 3u : 2u) && c.released + 1 == c.outputs);
    CHECK(p.generation == generation + 2 && p.frame && p.wants_play == playing && p.metrics.submitted);
    CHECK(p.frame->rgba.size() == 320 * 180 * 4 && p.frame->pts <= p.position);
    CHECK(p.position == frozen + Time(p.metrics.played * 1'000'000 / 48'000));
    if (playing) CHECK(p.frame->pts > frozen);
    else CHECK(!p.metrics.played && p.frame->pts == frozen && p.frame->duration == 6ms);
  }
  return true;
#undef CHECK
}
} // namespace

int main(int argc, char** argv) {
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
  if (!enabled || std::string_view(enabled) != "1") {
    std::cout << "SKIP: set CGPUI_TEST_AUDIO=1 and CGPUI_MEDIA_FIXTURE for muted suspend/resume\n";
    return 0;
  }
  Launch launch;
  Counters counters;
  if (argc != 1 || !launch.load(argc, argv)) return 2;
  if (!exercise(launch, counters) || counters.released != 3) return 1;
  std::cout << "media.suspend muted=1 paused=1 playing=1 decoders=1 outputs=3 released=3 "
               "os_sleep=untested hotplug=untested physical_sync=untested\n";
}
#else
int main() { std::cout << "SKIP: output suspend requires Windows, Linux or macOS\n"; }
#endif

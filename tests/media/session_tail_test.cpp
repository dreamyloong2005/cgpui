#include "avi_fixture.hpp"
#include "cgpui/media/session.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <iostream>
#include <thread>
#include <utility>
#include <vector>

namespace {
using namespace avi_fixture;
using namespace cgpui::media;
using namespace std::chrono_literals;
constexpr unsigned rate = 48'000, step = rate / 25;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

// A 1 ms sound. Like the native readers, seek skips incomplete PCM frames.
struct Sound final : Decoder {
  unsigned cursor = 0;
  Format format() const override { return {1ms, rate, 1}; }
  bool audio_finished() const override { return cursor == 48; }
  Result<void> seek(Time at, std::stop_token) override {
    cursor = static_cast<unsigned>((at.count() * rate + 999'999) / 1'000'000);
    return {};
  }
  Result<Sample> next(std::stop_token) override {
    if (audio_finished()) return Sample{End{}};
    const auto first = std::exchange(cursor, 48u);
    return Sample{AudioBlock{Time(first * 1'000'000 / rate), std::vector<std::int16_t>(48 - first, 7)}};
  }
};

struct Sink {
  std::atomic<std::uint64_t> limit{};
  std::atomic<unsigned> opens{};
  std::vector<std::int16_t> pcm; // Inspect only after the worker publishes ended.
};

struct Device final : AudioOutput {
  Sink& sink;
  bool playing = false;
  std::deque<std::uint64_t> ends;
  std::uint64_t played = 0;
  explicit Device(Sink& s) : sink(s) { ++sink.opens; sink.limit = 0; sink.pcm.clear(); }
  Result<void> gain(float) override { return {}; }
  Result<void> running(bool run) override { playing = run; return {}; }
  Result<void> reset() override {
    ends.clear();
    sink.pcm.clear();
    sink.limit = played = 0;
    playing = false;
    return {};
  }
  Result<void> submit(std::vector<std::int16_t> data) override {
    if (data.empty() || ends.size() >= output_slots) return std::unexpected(Error::limit);
    sink.pcm.insert(sink.pcm.end(), data.begin(), data.end());
    ends.push_back(sink.pcm.size());
    return {};
  }
  Result<OutputStatus> status() override {
    if (playing) played = std::min<std::uint64_t>({sink.limit.load(), sink.pcm.size(), played + step});
    while (!ends.empty() && ends.front() <= played) ends.pop_front();
    return OutputStatus{played, sink.pcm.size(), ends.size()};
  }
};

struct Fixture {
  Sink sink;
  Playback p;
  MediaSession session;
  explicit Fixture(OpenDecoder decode = open_avi)
      : session(std::move(decode), [this](Format) { return std::make_unique<Device>(sink); }) {}
  bool wait(Phase phase, Time at) {
    const auto end = std::chrono::steady_clock::now() + 5s;
    do {
      p = session.status();
      if (p.error) break;
      if (p.phase == phase && p.position == at) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < end);
    std::cerr << "phase=" << int(p.phase) << " position_us=" << p.position.count()
              << " error=" << (p.error ? int(*p.error) : -1) << '\n';
    return false;
  }
};

bool partial_sample() {
  Fixture f([](const auto&, auto) { return std::make_unique<Sound>(); });
  f.session.open("sound");
  CHECK(f.wait(Phase::paused, 0us) && f.p.metrics.submitted == 48);
  for (const auto at : {999us, 980us}) {
    CHECK(f.session.seek(at) && f.wait(Phase::ended, 1ms));
    CHECK(!f.p.wants_play && !f.p.metrics.submitted && !f.p.metrics.played);
  }
  CHECK(f.session.seek(979us) && f.wait(Phase::paused, 979us) && f.p.metrics.submitted == 1);
  return true;
}

// One-pixel DIBs encode the frame number. All real audio samples are nonzero.
Bytes movie(unsigned pictures, unsigned samples, unsigned delay, unsigned start = 0) {
  Bytes main(56, 0), dib(40, 0), pcm(samples * 2, 0), data;
  put(main, 0, 40'000); put(main, 16, pictures); put(main, 24, 2);
  put(main, 32, 1); put(main, 36, 1);
  put(dib, 0, 40); put(dib, 4, 1); put(dib, 8, 1);
  put(dib, 12, 1, 2); put(dib, 14, 24, 2);
  auto head = "hdrl" + chunk("avih", main) + track("vids", 1, 25, pictures, dib, start)
            + track("auds", 1, rate, samples, mono_pcm(rate), delay);
  for (unsigned i = 0; i < pictures; ++i) data += chunk("00db", Bytes(4, static_cast<char>(i)));
  for (unsigned i = 0; i < samples; ++i) put(pcm, i * 2, 1 + i % 30'000, 2);
  return chunk("RIFF", "AVI " + chunk("LIST", head) + chunk("LIST", "movi" + data + chunk("01wb", pcm)));
}

bool delayed_video(const Temporary& file) {
  // Include a delay beyond the paused PCM lookahead budget. A preview
  // must not consume audio or guess the first presentation timestamp.
  for (const auto start : {1u, 50u}) {
    CHECK(file.write(movie(2, 3 * rate, 0, start)));
    Fixture f;
    f.session.open(file.path);
    CHECK(f.wait(Phase::paused, 0us) && !f.p.frame && !f.p.metrics.played);
    const auto first = f.p.format.video_start;
    CHECK(first == start * 40ms && f.session.seek(first));
    CHECK(f.wait(Phase::paused, first) && f.p.frame && f.p.frame->pts == first);
    CHECK(!f.p.metrics.played && !f.p.wants_play && f.p.frame->rgba.at(0) == 0);
    CHECK(f.session.seek(0us) && f.wait(Phase::paused, 0us) && !f.p.frame);
  }
  return true;
}

bool audio_tail(const Temporary& file) {
  CHECK(file.write(movie(1, 60 * step, 0)));
  Fixture f;
  f.session.open(file.path);
  CHECK(f.wait(Phase::paused, 0us) && f.p.frame && f.p.format.duration == 2400ms);
  CHECK(!f.session.presentation_changed(f.p));
  const auto paused = f.p;
  // The video ends at 40 ms. Reopening or seeking in the audio tail
  // should show exactly the same empty picture as continuous playback.
  f.sink.limit = step - 1;
  CHECK(f.session.play() && f.wait(Phase::playing, 39979us) && f.p.frame);
  CHECK(f.session.presentation_changed(paused, 1s));
  auto prior = f.p;
  prior.position = 0us;
  CHECK(f.session.presentation_changed(prior) && !f.session.presentation_changed(prior, 50ms));
  f.sink.limit = step;
  CHECK(f.wait(Phase::playing, 40ms) && !f.p.frame);
  CHECK(f.session.presentation_changed(prior, 50ms));
  prior = f.p;
  f.sink.limit = 5 * step;
  CHECK(f.wait(Phase::playing, 200ms) && !f.p.frame);
  CHECK(f.session.presentation_changed(prior, 160ms) && !f.session.presentation_changed(prior, 161ms));
  CHECK(f.session.reopen_output() && f.wait(Phase::playing, 200ms) && !f.p.frame);
  CHECK(f.session.pause() && f.wait(Phase::paused, 200ms));
  const auto source = f.p.source, generation = f.p.generation;
  CHECK(f.session.seek(200ms) && f.wait(Phase::paused, 200ms) && !f.p.frame);
  f.sink.limit = step;
  CHECK(f.session.play() && f.wait(Phase::playing, 240ms));
  CHECK(f.session.reopen_output() && f.wait(Phase::playing, 240ms));
  CHECK(f.p.source == source && f.p.generation == generation + 2 && f.sink.opens == 3);
  CHECK(f.p.wants_play && !f.p.frame && !f.p.metrics.played && f.p.metrics.submitted);
  f.sink.limit = 54 * step;
  CHECK(f.wait(Phase::ended, 2400ms) && !f.p.frame && !f.p.metrics.silence_frames);
  CHECK(f.p.metrics.played == 54 * step && f.sink.pcm.size() == 54 * step);
  for (unsigned i = 0; i < 54 * step; ++i) CHECK(f.sink.pcm[i] == 1 + int((i + 6 * step) % 30'000));
  return true;
}

bool delayed_audio(const Temporary& file) {
  CHECK(file.write(movie(50, rate, rate)));
  Fixture f;
  f.session.open(file.path);
  CHECK(f.wait(Phase::paused, 0us) && !f.p.metrics.dropped_video && f.session.play());
  for (unsigned i = 0; i < 50; ++i) {
    f.sink.limit = i * step;
    CHECK(f.wait(Phase::playing, i * 40ms) && f.p.metrics.played == i * step);
    CHECK(f.p.frame && f.p.frame->pts == i * 40ms && f.p.frame->rgba.at(0) == i);
  }
  f.sink.limit = 2 * rate;
  CHECK(f.wait(Phase::ended, 2s) && f.p.metrics.played == 2 * rate && !f.p.wants_play);
  CHECK(f.p.frame && f.p.frame->pts == 1960ms && f.p.frame->duration == 40ms);
  CHECK(!f.p.metrics.dropped_video && f.p.metrics.decoded_video == 50 && f.p.metrics.peak_video_bytes <= 24);
  CHECK(f.p.metrics.silence_frames == rate && !f.p.metrics.trimmed_frames && f.sink.pcm.size() == 2 * rate);
  for (unsigned i = 0; i < rate; ++i) CHECK(!f.sink.pcm[i] && f.sink.pcm[i + rate] == 1 + int(i % 30'000));
  return true;
}
} // namespace

int main() {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto dir = fs::temp_directory_path() / ("cgpui-tail-" + std::to_string(stamp));
  if (!fs::create_directory(dir)) return 1;
  const Temporary file{dir, dir / "tail.avi"};
  const bool partial = partial_sample(), tail = audio_tail(file), delayed = delayed_audio(file);
  return partial && tail && delayed && delayed_video(file) ? 0 : 1;
}

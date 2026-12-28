#include "cgpui/media/session.hpp"

#include <chrono>
#include <iostream>
#include <semaphore>
#include <thread>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;

struct Gate {
  std::binary_semaphore entered{0}, resume{0};

  bool wait() {
    entered.release();
    return resume.try_acquire_for(5s);
  }
};

class Source final : public Decoder {
 public:
  explicit Source(Gate* gate) : first_read(gate) {}
  Format format() const override { return {40ms, 8000, 1}; }
  Result<void> seek(Time, std::stop_token) override { return std::unexpected(Error::seek); }
  Result<Sample> next(std::stop_token) override {
    if (sent) return Sample{End{}};
    if (first_read && !first_read->wait()) return std::unexpected(Error::decode);
    sent = true;
    return Sample{AudioBlock{0s, std::vector<std::int16_t>(320, 500)}};
  }

 private:
  Gate* first_read;
  bool sent = false;
};

// Keep PCM queued so playback can only stop in response to the owner's
// commands. Record the gain at Start, not just the eventual snapshot.
class Output final : public AudioOutput {
 public:
  explicit Output(std::vector<float>& log) : starts(log) {}
  Result<void> reset() override { buffers = {}; return {}; }
  Result<void> submit(std::vector<std::int16_t> pcm) override {
    buffers.submitted += pcm.size();
    ++buffers.queued;
    return {};
  }
  Result<void> running(bool enabled) override {
    if (enabled) starts.push_back(volume);
    return {};
  }
  Result<void> gain(float value) override { volume = value; return {}; }
  Result<OutputStatus> status() override { return buffers; }

 private:
  std::vector<float>& starts;
  OutputStatus buffers;
  float volume = 1;
};

bool await_phase(MediaSession& session, Phase expected) {
  const auto end = std::chrono::steady_clock::now() + 5s;
  do {
    const auto state = session.status();
    if (state.phase == Phase::failed) return false;
    if (state.phase == expected && state.metrics.submitted == 320) return true;
    std::this_thread::sleep_for(1ms);
  } while (std::chrono::steady_clock::now() < end);
  return false;
}

bool supersede_autoplay(bool block_open, bool pause) {
  Gate gate;
  std::vector<float> starts;
  {
    MediaSession session(
        [&](const std::filesystem::path&, std::stop_token) -> Result<std::unique_ptr<Decoder>> {
          if (block_open && !gate.wait()) return std::unexpected(Error::decode);
          return std::make_unique<Source>(block_open ? nullptr : &gate);
        },
        [&](Format) -> Result<std::unique_ptr<AudioOutput>> { return std::make_unique<Output>(starts); });
    session.open("sound", true);
    CHECK(gate.entered.try_acquire_for(5s));
    if (pause) CHECK(session.pause());
    else session.set_muted(true);
    gate.resume.release();
    if (!pause) {
      CHECK(await_phase(session, Phase::playing));
      CHECK(session.pause());
    }
    CHECK(await_phase(session, Phase::paused));
    session.set_volume(0.25F);
    session.set_muted(false);
    CHECK(session.play());
    CHECK(await_phase(session, Phase::playing));
  }
  // The worker has joined; even a transient stale Start before the first
  // published phase is observable here, without racing the output.
  if (pause) CHECK(starts == std::vector<float>{0.25F});
  else CHECK(starts == std::vector<float>{0.0F, 0.25F});
  return true;
}
} // namespace

int main() {
  for (bool block_open : {false, true})
    for (bool pause : {false, true})
      if (!supersede_autoplay(block_open, pause)) return 1;
  return 0;
}

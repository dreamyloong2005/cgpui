#pragma once

#include "cgpui/media/session.hpp"

#include <atomic>
#include <chrono>
#include <iostream>
#include <semaphore>
#include <string_view>
#include <thread>
#include <utility>

namespace session_output_fixture {
using namespace cgpui::media;
using namespace std::chrono_literals;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

struct Clip final : Decoder {
  explicit Clip(std::filesystem::path path) : name(std::move(path)) {}
  std::filesystem::path name;
  Time at{};
  int step = 0;
  Format format() const override { return name == "silent" ? Format{1s, 0, 0, 1, 1} : Format{1s, 8000, 1, 1, 1}; }
  Result<void> seek(Time target, std::stop_token) override {
    if (name == "seek") return std::unexpected(Error::unavailable);
    at = target;
    step = 0;
    return {};
  }
  Result<Sample> next(std::stop_token) override {
    if (name == "decode") return std::unexpected(Error::unavailable);
    if (at == 1s) return Sample{End{}};
    if (step++ == 0) return Sample{VideoFrame{at, 1s - at, {1, 2, 3, 255}}};
    if (step == 2 && name != "silent") return Sample{AudioBlock{at, std::vector<std::int16_t>(960, 42)}};
    return Sample{End{}};
  }
};

struct Probe {
  std::atomic<unsigned> decoders{}, attempts{}, devices{}, released{}, starts{}, consumed{};
  std::atomic<bool> offline{}, fail_once{}, gate{}, overlap{};
  std::binary_semaphore entered{0}, resume{0};
  std::atomic<float> gain{-1}, speed{};
};

struct Device final : AudioOutput {
  Probe& p;
  const unsigned channels;
  OutputStatus buffers;
  bool playing = false;
  Device(Probe& probe, unsigned count) : p(probe), channels(count) {
    ++p.devices;
    p.gain = -1;
    p.speed = 0;
  }
  ~Device() override { ++p.released; }
  bool supports_rate() const override { return true; }
  Result<void> rate(float value) override { p.speed = value; return {}; }
  Result<void> gain(float value) override { p.gain = value; return {}; }
  Result<void> reset() override { buffers = {}; playing = false; return {}; }
  Result<void> running(bool run) override { playing = run; if (run) ++p.starts; return {}; }
  Result<void> submit(std::vector<std::int16_t> pcm) override {
    if (!channels || pcm.empty() || pcm.size() % channels) return std::unexpected(Error::decode);
    buffers.submitted += pcm.size() / channels;
    ++buffers.queued;
    return {};
  }
  Result<OutputStatus> status() override {
    if (p.offline) return std::unexpected(Error::unavailable);
    if (playing) buffers.played += p.consumed.exchange(0);
    return buffers;
  }
};

inline OpenOutput factory(Probe& p) {
  return [&p](Format format) -> Result<std::unique_ptr<AudioOutput>> {
    ++p.attempts;
    if (p.devices != p.released) p.overlap = true;
    if (p.gate.exchange(false)) {
      p.entered.release();
      if (!p.resume.try_acquire_for(5s)) return std::unexpected(Error::decode);
    }
    if (p.offline || p.fail_once.exchange(false)) return std::unexpected(Error::unavailable);
    return std::make_unique<Device>(p, format.channels);
  };
}

struct Fixture {
  Probe p;
  MediaSession s{
      [this](const auto& path, auto) -> Result<std::unique_ptr<Decoder>> {
        ++p.decoders;
        if (path == "missing") return std::unexpected(Error::unavailable);
        return std::make_unique<Clip>(path);
      },
      factory(p)};
  Playback state;
  bool wait(Phase phase, Time at = {}) {
    const auto end = std::chrono::steady_clock::now() + 5s;
    do {
      state = s.status();
      if (state.phase == phase && state.position == at && !state.rate_pending &&
          !state.gain_pending && !state.play_pending) return true;
      if (state.error && phase != Phase::failed) return false;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < end);
    return false;
  }
};

} // namespace session_output_fixture

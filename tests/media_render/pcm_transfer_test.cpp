#include "pcm_internal.hpp"

#include <array>
#include <chrono>
#include <iostream>
#include <thread>
#include <utility>

namespace {
using namespace cgpui::media;
using Clock = std::chrono::steady_clock;
constexpr unsigned packets = 32768;

// Nonzero samples distinguish empty callbacks from data. Distinct signed
// channels expose stale/overwritten slots even if counters remain valid.
std::int16_t sample(std::uint64_t frame) {
  return static_cast<std::int16_t>(1 + frame % 32767);
}

bool exercise() {
  coreaudio::Pcm pcm;
  if (!pcm.configure({.sample_rate = 48000, .channels = 2}, 48000)) return false;
  const auto until = Clock::now() + std::chrono::seconds(20);
  std::uint64_t received = 0;
  bool correct = true;
  std::jthread callback([&](std::stop_token stop) {
    std::array<float, 73> l{}, r{};
    while (!stop.stop_requested() && Clock::now() < until) {
      pcm.render(l.data(), r.data(), l.size());
      bool padding = false;
      for (std::size_t i = 0; i < l.size(); ++i) {
        if (!l[i] && !r[i]) { padding = true; continue; }
        if (padding || l[i] != sample(received) / 32768.0F || r[i] != -l[i]) correct = false;
        ++received;
      }
      if (padding) std::this_thread::yield();
    }
  });
  std::uint64_t sent = 0, previous = 0;
  unsigned packet = 0;
  while (Clock::now() < until) {
    const auto status = pcm.status();
    if (status.played < previous || status.played > sent || status.submitted != sent ||
        status.queued > output_slots || (status.queued == 0) != (status.played == sent)) return false;
    previous = status.played;
    if (packet == packets && !status.queued) {
      callback.request_stop();
      callback.join();
      if (received != sent || !correct) return false;
      std::cout << "PCM transfer: packets=" << packet << " frames=" << sent << " OK (no device)\n";
      return true;
    }
    if (packet == packets || status.queued == output_slots) { std::this_thread::yield(); continue; }
    const auto n = 1 + packet % 61;
    std::vector<std::int16_t> data(2 * n);
    for (unsigned i = 0; i < n; ++i) {
      data[i * 2] = sample(sent + i);
      data[i * 2 + 1] = static_cast<std::int16_t>(-data[i * 2]);
    }
    if (!pcm.submit(std::move(data))) return false;
    ++packet;
    sent += n;
  }
  return false;
}
} // namespace

int main() {
  return exercise() ? 0 : 1;
}

#include "pcm_internal.hpp"

#include <array>
#include <iostream>
#include <limits>
#include <utility>

namespace {
using namespace cgpui::media;
using coreaudio::Pcm;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "PCM line " << __LINE__ << '\n'; return false; } } while (false)

bool bounds() {
  Pcm pcm;
  constexpr Format source{.sample_rate = 48000, .channels = 2};
  CHECK(!pcm.submit({1}) && !pcm.configure({}, 48000) && !pcm.configure(source, 0));
  CHECK(!pcm.configure({.sample_rate = 192001, .channels = 2}, 48000));
  CHECK(!pcm.configure({.sample_rate = 8000, .channels = 3}, 48000));
  CHECK(pcm.configure(source, 48000));
  const auto nan = std::numeric_limits<float>::quiet_NaN();
  CHECK(!pcm.gain(-1) && !pcm.gain(1.1F) && !pcm.gain(nan));
  CHECK(!pcm.rate(0.49F) && !pcm.rate(2.01F) && !pcm.rate(nan));
  CHECK(!pcm.submit({}) && !pcm.submit({1, 2, 3}));
  constexpr auto max = output_block_bytes / 2;
  CHECK(pcm.submit(std::vector<std::int16_t>(max + 2)) == std::unexpected(Error::limit));
  std::vector<std::int16_t> small{-32768, 32767};
  small.reserve(max + 1);
  CHECK(pcm.submit(std::move(small)));
  for (unsigned i = 1; i < output_slots; ++i) CHECK(pcm.submit({1, 2}));
  CHECK(pcm.submit({3, 4}) == std::unexpected(Error::limit));
  float l, r;
  pcm.render(&l, &r, 1);
  CHECK(l == -1 && r == 32767 / 32768.0F && pcm.status().played == 1);
  CHECK(pcm.submit(std::vector<std::int16_t>(max)) && pcm.status().queued == output_slots);
  pcm.reset();
  const auto empty = pcm.status();
  CHECK(!empty.played && !empty.submitted && !empty.queued && !empty.output_starvations);
  pcm.render(&l, &r, 1);
  CHECK(!l && !r && !pcm.status().played);
  return true;
}

bool conversion() {
  Pcm pcm;
  CHECK(pcm.configure({.sample_rate = 24000, .channels = 1}, 48000));
  CHECK(pcm.submit({0, 8192}) && pcm.submit({16384}));
  std::array<float, 5> left{}, right{};
  pcm.render(left.data(), right.data(), 3);
  CHECK(left == right && left[0] == 0 && left[1] == 0.125F && left[2] == 0.25F);
  CHECK(pcm.status().played == 1 && pcm.status().queued == 2);
  CHECK(pcm.gain(0.5F));
  pcm.render(left.data(), right.data(), 5);
  CHECK(left == right && left == std::array<float, 5>{0.1875F, 0.25F, 0.25F, 0, 0});
  CHECK(pcm.status().played == 3 && !pcm.status().queued);
  CHECK(pcm.configure({.sample_rate = 48000, .channels = 2}, 48000));
  CHECK(pcm.rate(0.5F) && pcm.gain(1) && pcm.submit({16384, 0, 0, 0, 0, -16384}));
  pcm.render(left.data(), nullptr, 1);
  CHECK(left[0] == 0.25F && !pcm.status().played);
  CHECK(pcm.rate(2));
  pcm.render(left.data(), nullptr, 1);
  CHECK(left[0] == 0.125F && pcm.status().played == 2);
  CHECK(pcm.gain(0));
  pcm.render(left.data(), nullptr, 1);
  CHECK(!left[0] && pcm.status().played == 3 && !pcm.status().queued);
  return true;
}

bool source_clock() {
  Pcm pcm;
  CHECK(pcm.configure({.sample_rate = 44100, .channels = 1}, 48000));
  CHECK(pcm.gain(1) && pcm.rate(1.25F) && pcm.submit(std::vector<std::int16_t>(44100, 123)));
  std::array<float, 127> mono{};
  for (unsigned frames = 0; frames < 38400;) {
    const auto n = frames + mono.size() <= 38400 ? mono.size() : 38400 - frames;
    pcm.render(mono.data(), nullptr, n);
    frames += static_cast<unsigned>(n);
    CHECK(mono[n - 1] == 123 / 32768.0F && pcm.status().played == frames * 44100ULL / 38400);
  }
  CHECK(!pcm.status().queued);
  CHECK(pcm.configure({.sample_rate = 192000, .channels = 1}, 8000) && pcm.rate(2));
  for (unsigned i = 0; i < output_slots; ++i) CHECK(pcm.submit({4096}));
  pcm.render(mono.data(), nullptr, 2);
  CHECK(mono[0] == 0.125F && mono[1] == 0 && pcm.status().played == output_slots);
  CHECK(pcm.submit({8192}));
  pcm.render(mono.data(), nullptr, 1);
  CHECK(mono[0] == 0.25F && pcm.status().played == output_slots + 1);
  return true;
}
} // namespace

int main() {
  if (!bounds() || !conversion() || !source_clock()) return 1;
  std::cout << "PCM render: bounds, planes, gain, source clock, resampling and reset OK (no device)\n";
}

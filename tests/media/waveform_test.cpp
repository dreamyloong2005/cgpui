#include "cgpui/media/waveform.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
#include <stdexcept>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui::media;
  const auto invalid = [](unsigned channels, std::uint64_t frames, std::size_t columns) {
    try { Waveform form(channels, frames, columns); }
    catch (const std::invalid_argument&) { return true; }
    return false;
  };
  CHECK(invalid(0, 10, 10) && invalid(3, 10, 10) && invalid(2, 0, 10));
  CHECK(invalid(1, 3, 0) && invalid(1, 2, 65537));
  CHECK(invalid(2, std::numeric_limits<std::uint64_t>::max(), 2));
  constexpr std::int16_t samples[]{7, -7, 2, -3, 10, 8, -32768, 32767, -13, -12};
  const auto data = std::span(samples);
  Waveform stereo(2, 5, 2);
  CHECK(stereo.peaks(0).empty() && stereo.peaks(2).empty() && !stereo.complete());
  CHECK(stereo.append(data.first(4)) && stereo.consumed() == 2);
  CHECK(!stereo.append(data.first(1)) && !stereo.append(data) && stereo.consumed() == 2);
  CHECK(stereo.peaks(0)[0] == Peak{2, 7} && stereo.peaks(1)[0] == Peak{-7, -3});
  CHECK(stereo.append(data.subspan(4)) && stereo.complete());
  CHECK(stereo.append({}) && !stereo.append(data.first(2)));
  CHECK(std::ranges::equal(stereo.peaks(0), std::array{Peak{2, 10}, Peak{-32768, -13}}));
  CHECK(std::ranges::equal(stereo.peaks(1), std::array{Peak{-7, 8}, Peak{-12, 32767}}));
  Waveform mono(1, data.size(), 640);
  CHECK(mono.append(data) && mono.peaks(0).size() == data.size() && mono.peaks(1).empty());
  for (std::size_t i = 0; i < data.size(); ++i)
    CHECK(mono.peaks(0)[i] == Peak{data[i], data[i]});
  return 0;
}

#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <string_view>

namespace markdown_cost {
using Clock = std::chrono::steady_clock;
constexpr std::size_t warmup = 5, rounds = 30;
using Samples = std::array<std::chrono::nanoseconds::rep, rounds>;

inline void report(std::string_view label, Samples samples) {
  std::cout << ' ' << label << "_ns=";
  for (std::size_t i = 0; i < rounds; ++i) std::cout << (i ? "," : "") << samples[i];
  std::ranges::sort(samples);
  std::cout << ' ' << label << "_p50_ns=" << samples[(50 * rounds - 1) / 100]
            << ' ' << label << "_p95_ns=" << samples[(95 * rounds - 1) / 100];
}
} // namespace markdown_cost

#pragma once

#include "cgpui/charts/chart.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <string_view>

namespace charts_cost {

using Clock = std::chrono::steady_clock;
constexpr std::size_t warmup = 5, rounds = 30;
using Times = std::array<double, rounds>;

inline double micros(Clock::duration elapsed) {
  return std::chrono::duration<double, std::micro>(elapsed).count();
}

struct Report {
  Times update{}, layout{}, paint{}, redraw{};
  cgpui::charts::Metrics start{};

  void record(std::size_t index, Clock::duration change, Clock::time_point begin,
              Clock::time_point laid_out, Clock::time_point done) {
    update[index] = micros(change);
    layout[index] = micros(laid_out - begin);
    paint[index] = micros(done - laid_out);
    // Percentiles of paired samples, not sums of independent percentiles.
    redraw[index] = micros(done - begin);
  }

  static void percentiles(std::string_view name, Times times) {
    std::ranges::sort(times);
    // Nearest rank: entries 15 and 29 of 30, one based.
    std::cout << ' ' << name << "_p50_us=" << times[(rounds * 50 + 99) / 100 - 1]
              << ' ' << name << "_p95_us=" << times[(rounds * 95 + 99) / 100 - 1];
  }

  void print(std::string_view group, std::size_t batch, std::size_t points,
             cgpui::charts::Metrics end) const {
    std::cout << "charts.cost group=" << group << " clock=cpu_wall renderer=none present=0"
              << " plot=" << end.width << 'x' << end.height
              << " warmup=" << warmup << " rounds=" << rounds << " append_per_step=" << batch
              << " source_before=" << points - rounds * batch << " source_after=" << points
              << " visible_before=" << start.visible << " visible_after=" << end.visible
              << " vertices_after=" << end.vertices << " inspected_cached=" << end.inspected
              << " queries_delta=" << end.queries - start.queries
              << " builds_delta=" << end.builds - start.builds
              << " upload_requests_delta=" << end.uploads - start.uploads
              << " requested_bytes_delta=" << end.bytes - start.bytes << std::fixed << std::setprecision(3);
    percentiles("update", update);
    percentiles("layout", layout);
    percentiles("paint", paint);
    percentiles("redraw", redraw);
    std::cout << " checks=ok" << std::endl;
  }
};

} // namespace charts_cost

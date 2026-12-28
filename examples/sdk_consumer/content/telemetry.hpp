#pragma once

#include "cgpui/charts/series.hpp"

#include <array>
#include <limits>

namespace demo {

constexpr std::size_t spike = 530'011;
constexpr std::size_t gap_begin = 300'000, gap_end = 320'000;

inline bool stream(cgpui::charts::Series& series) {
  std::array<cgpui::charts::Sample, 1000> batch;
  for (std::size_t start = 0; start < 1'000'000; start += batch.size()) {
    for (std::size_t j = 0; j < batch.size(); ++j) {
      const auto i = start + j;
      const bool missing = gap_begin <= i && i < gap_end;
      const auto value = missing ? std::numeric_limits<double>::quiet_NaN() : (i == spike ? 100.0 : 1.0);
      batch[j] = {static_cast<double>(i), value};
    }
    if (!series.append(batch)) return false;
  }
  return series.size() == 1'000'000;
}

} // namespace demo

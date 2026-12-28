#include "../../examples/inspector/panel_cpu.hpp"
#include "../../examples/inspector/timeline_presented.hpp"

#include <cstdint>
#include <iostream>
#include <limits>

int main() {
  using namespace inspector;
  Presented row{.frame = 14, .revision = 3};
  const auto missing = cpu_lines(row);
  if (missing.first != "Frame 14   pace N/A   prep N/A   acquire N/A" ||
      missing.second != "Rev 3   record N/A   submit N/A   present N/A") return 1;
  row.stages = {.pacing_wait_nanoseconds = 999,
                .resource_preparation_nanoseconds = 125'999,
                .command_recording_nanoseconds = 1'000,
                .queue_submission_nanoseconds = 58'000,
                .presentation_nanoseconds = 12'544'000,
                .total_nanoseconds = 12'729'998};
  const auto [first, second] = cpu_lines(row);
  if (first != "Frame 14   pace <1 us   prep 125 us   acquire N/A" ||
      second != "Rev 3   record 1 us   submit 58 us   present 12544 us") {
    std::cerr << first << '\n' << second << '\n';
    return 2;
  }
  row.stages.saturated = true;
  if (cpu_lines(row) != missing) return 3;
  row.stages = {100'000'000, 9'999'999'999, 10'000'000'000, 9'999'999'999'999, 10'000'000'000'000, 1,
                20'020'099'999'999};
  const auto scaled = cpu_lines(row);
  if (scaled.first != "Frame 14   pace 100 ms   prep 9999 ms   acquire 10 s" ||
      scaled.second != "Rev 3   record 9999 s   submit >9999 s   present <1 us") return 4;
  constexpr auto max = std::numeric_limits<std::uint64_t>::max();
  row.frame = row.revision = max;
  row.stages = {.presentation_nanoseconds = max, .total_nanoseconds = max};
  if (!cpu_lines(row).second.ends_with("present >9999 s")) return 5;
  constexpr auto wide = 99'999'999ULL;
  row.stages = {wide, wide, wide, wide, wide, wide, 6 * wide};
  const auto compact = cpu_lines(row);
  if (compact.first.size() > 66 || compact.second.size() > 70 ||
      !compact.first.starts_with("F18446744073709551615 ") || !compact.second.starts_with("r18446744073709551615 ") ||
      !compact.first.ends_with("acquire 99999 us") || !compact.second.ends_with("present 99999 us")) return 6;
  return 0;
}

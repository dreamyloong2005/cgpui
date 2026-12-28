#include "panel_cpu.hpp"
#include "timeline_presented.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>

namespace inspector {
namespace {
// Truncate only for display. Keep five digits for normal frame budgets, then
// change units to bound the width of each field without overflowing.
std::string duration(std::uint64_t ns, bool measured = false) {
  if (!ns && !measured) return "N/A";
  if (ns < 1'000) return "<1 us";
  if (ns < 100'000'000) return std::to_string(ns / 1'000) + " us";
  if (ns < 10'000'000'000) return std::to_string(ns / 1'000'000) + " ms";
  if (ns < 10'000'000'000'000) return std::to_string(ns / 1'000'000'000) + " s";
  return ">9999 s";
}
} // namespace

std::string cpu(std::optional<double> ms) {
  if (!ms || !std::isfinite(*ms) || *ms <= 0) return "N/A";
  if (*ms < .001) return "<0.001 ms";
  char text[36];
  const int n = std::snprintf(text, sizeof(text), "%.3f ms", *ms);
  return n > 0 && n < int(sizeof(text)) ? text : "N/A";
}

std::pair<std::string, std::string> ui_lines(const Presented& frame) {
  // A zero UI interval is measured but below clock resolution, not missing.
  const auto time = [&](auto field) {
    if (!frame.ui_timings) return std::string("N/A");
    return duration((*frame.ui_timings).*field, true);
  };
  using T = cgpui::UiTimings;
  return {"Frame " + std::to_string(frame.frame) + "   build " + time(&T::build_ns) + "   layout " + time(&T::layout_ns),
          "Rev " + std::to_string(frame.revision) + "   paint " + time(&T::paint_ns) + "   forward " + time(&T::submit_ns)};
}

std::pair<std::string, std::string> cpu_lines(const Presented& frame) {
  const auto& t = frame.stages;
  const auto time = [&](std::uint64_t ns) { return duration(t.saturated ? 0 : ns); };
  // Preserve both 64-bit identifiers even in a narrow timeline column.
  const auto id = std::to_string(frame.frame), revision = std::to_string(frame.revision);
  const bool compact = id.size() > 10 || revision.size() > 10;
  const auto gap = compact ? " " : "   ";
  return {(compact ? "F" : "Frame ") + id + gap + "pace " + time(t.pacing_wait_nanoseconds) +
          gap + "prep " + time(t.resource_preparation_nanoseconds) +
          gap + "acquire " + time(t.image_acquisition_nanoseconds),
          (compact ? "r" : "Rev ") + revision + gap + "record " + time(t.command_recording_nanoseconds) +
          gap + "submit " + time(t.queue_submission_nanoseconds) +
          gap + "present " + time(t.presentation_nanoseconds)};
}
} // namespace inspector

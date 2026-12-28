#pragma once

#include "cgpui/ui/observation/capture.hpp"
#include "cgpui/ui/view.hpp"

#include <chrono>
#include <filesystem>
#include <string_view>
#include <vector>

namespace svg_windows {
using Clock = std::chrono::steady_clock;

struct Row {
  long long elapsed;
  std::uint64_t frame, paint, submit;
  std::size_t uploaded;
  bool alternate;
};

struct Trace {
  std::string_view backend;
  cgpui::RendererBackend requested{};
  Clock::time_point start;
  cgpui::RendererBackendInfo device;
  float scale = 0;
  std::vector<Row> rows;
  std::filesystem::path output;
  bool observe(const cgpui::ViewContext& cx, bool alternate, bool first, std::uint64_t paint_ns);
  bool save(const cgpui::CaptureTicket& ticket, unsigned index) const;
  void print(bool vector) const;
};
} // namespace svg_windows

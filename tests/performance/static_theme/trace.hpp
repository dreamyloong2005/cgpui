#pragma once

#include "cgpui/ui/observation/frame.hpp"

#include <cstdint>
#include <iosfwd>
#include <string_view>
#include <vector>

namespace lab::static_theme {

struct Allocations {
  std::uint64_t calls = 0, bytes = 0;
};

class Trace {
 public:
  static constexpr unsigned warmup = 120, samples = 1200, total = 1 + warmup + samples;
  Trace(cgpui::RendererBackend backend, bool observed);
  bool append(const cgpui::RuntimeDiagnosticsSnapshot& state, const cgpui::RendererBackendInfo& device,
              float scale, const cgpui::FrameSample* observation, bool dark, std::int64_t elapsed,
              Allocations allocations, unsigned attempts);
  bool write(std::ostream& out, std::string_view mode) const;

 private:
  struct Row {
    bool dark;
    std::int64_t elapsed;
    Allocations allocated;
    unsigned attempts;
    std::size_t commands;
    std::uint64_t backend_ns, submit_ns;
    std::size_t uploads, draws;
    cgpui::UiTimings ui;
  };
  cgpui::RendererBackend requested_;
  bool observed_;
  cgpui::RendererBackendInfo device_;
  float scale_ = 0;
  std::vector<Row> rows_;
};

} // namespace lab::static_theme

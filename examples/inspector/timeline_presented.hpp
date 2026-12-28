#pragma once

#include "cgpui/renderer/renderer_frame_timing_diagnostics.hpp"
#include "cgpui/ui/element_ids.hpp"
#include "cgpui/ui/observation/timing.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace inspector {

enum class CpuView { summary, renderer, ui };

struct Presented {
  std::uint64_t frame, revision;
  std::optional<cgpui::ElementId> focus;
  bool pointer_captured;
  std::optional<double> cpu_ms;
  std::optional<std::size_t> submitted, dropped, upload_bytes;
  cgpui::RendererFrameTimings stages{};
  std::optional<cgpui::UiTimings> ui_timings;

  void set_stages(const cgpui::RendererFrameTimings& timings);
};

} // namespace inspector

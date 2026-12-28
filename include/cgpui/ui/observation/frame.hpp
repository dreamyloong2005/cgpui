#pragma once

#include "cgpui/renderer/renderer_backend_info.hpp"
#include "cgpui/ui/observation/flex.hpp"
#include "cgpui/ui/observation/grid.hpp"
#include "cgpui/ui/observation/node.hpp"
#include "cgpui/ui/observation/timing.hpp"
#include "cgpui/ui/paint_sample.hpp"
#include "cgpui/ui/runtime_ids.hpp"
#include "cgpui/ui/runtime_input_state.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace cgpui {

struct FrameKey {
  std::uint64_t session = 0;
  WindowRuntimeId window;
  std::uint64_t generation = 0;
  std::uint64_t present_sequence = 0;
  friend bool operator==(const FrameKey&, const FrameKey&) = default;
};

struct NodeHandle {
  FrameKey frame;
  std::size_t index = 0;
  friend bool operator==(const NodeHandle&, const NodeHandle&) = default;
};

struct FrameSample {
  FrameKey key;
  Size viewport;
  DpiScale scale;
  RendererBackendInfo backend;
  ViewInputState input;
  FrameStatistics statistics;
  std::vector<NodeSample> nodes;
  // Application-supplied revision fixed when this draw began. Zero is the baseline.
  std::uint64_t resource_revision = 0;
  std::vector<PaintSample> paint_samples;
  bool paint_samples_incomplete = false;
  std::optional<UiTimings> ui_timings;
  std::vector<GridSample> grids;
  bool grid_samples_incomplete = false;
  std::vector<FlexSample> flexes;
  bool flex_samples_incomplete = false;

  // Explicit keys only, from root to leaf. Segments are never split on '/'.
  [[nodiscard]] std::vector<std::string> key_path(std::size_t index) const;
};

} // namespace cgpui

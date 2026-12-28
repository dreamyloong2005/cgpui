#pragma once

#include "cgpui/ui/observation/frame.hpp"

#include <optional>

namespace inspector {

// Pointers borrow one immutable sample and never survive a poll.
struct PreviewControls {
  const cgpui::NodeSample* container = nullptr;
  const cgpui::NodeSample* slider = nullptr;
  const cgpui::NodeSample* number = nullptr;
};

std::optional<PreviewControls> progress_controls(const cgpui::FrameSample& frame);

} // namespace inspector

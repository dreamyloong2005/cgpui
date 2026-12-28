#pragma once

#include "cgpui/renderer/renderer_frame.hpp"

#include <functional>
#include <string_view>

namespace native_probe {

enum class Capture { none, reference, reject_budget, reject_target };
struct Submission {
  std::string_view label;
  cgpui::Color clear;
  std::string_view target{}; // A graph can reject one of several upstream producers.
  bool operator()(cgpui::Renderer& renderer, Capture capture,
                  const std::function<bool(cgpui::RenderFrame&)>& draw) const;
};

} // namespace native_probe

#include "preview_controls.hpp"

#include <cmath>

namespace inspector {
using namespace cgpui;

namespace {
bool valid_bounds(const NodeSample& node) {
  if (!node.bounds) return false;
  const auto [p, s] = *node.bounds;
  return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(s.width) &&
         std::isfinite(s.height) && s.width > 0 && s.height > 0;
}
} // namespace

std::optional<PreviewControls> progress_controls(const FrameSample& frame) {
  const auto& nodes = frame.nodes;
  if (nodes.size() < 3 || nodes.size() > 5 || nodes[0].parent || !nodes[0].key.empty() ||
      nodes[0].role != AccessibilityRole::generic || !valid_bounds(nodes[1])) return {};
  PreviewControls result;
  if (nodes[2].key == "demo/controls") {
    if (nodes[2].parent != 0 || nodes[2].role != AccessibilityRole::generic ||
        nodes[2].focusable || !nodes[2].enabled || !valid_bounds(nodes[2])) return {};
    result.container = &nodes[2];
  } else if (nodes.size() != 3 || nodes[2].key != "demo/slider" ||
             nodes[2].role != AccessibilityRole::slider) return {};

  for (std::size_t i = result.container ? 3 : 2; i < nodes.size(); ++i) {
    const auto& leaf = nodes[i];
    if (leaf.parent != (result.container ? 2 : 0) || !leaf.element_id || !leaf.element_id->value ||
        !leaf.enabled || !leaf.focusable || !valid_bounds(leaf) ||
        (leaf.key != "demo/slider" && leaf.key != "demo/value")) return {};
    for (std::size_t j = 0; j < i; ++j) {
      if (nodes[j].key == leaf.key || nodes[j].element_id == leaf.element_id ||
          (nodes[j].focused && leaf.focused)) return {};
    }
    if (leaf.role == AccessibilityRole::slider && !result.slider && leaf.value == nodes[1].value)
      result.slider = &leaf;
    else if (leaf.role == AccessibilityRole::text_input && !result.number)
      result.number = &leaf;
    else return {};
  }
  return result;
}

} // namespace inspector

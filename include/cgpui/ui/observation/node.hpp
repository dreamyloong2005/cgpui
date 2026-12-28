#pragma once

#include "cgpui/ui/element_core.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace cgpui {

enum class NodeSource { element, owned_child, static_node, widget };

struct NodeSample {
  // Indices are local to one FrameSample. Owned children have no routing id.
  std::optional<std::size_t> parent;
  std::optional<ElementId> element_id;
  NodeSource source = NodeSource::element;
  std::string key;
  AccessibilityRole role = AccessibilityRole::generic;
  std::string name;
  std::string text;
  std::string value;
  std::optional<Rect> bounds;
  int z_order = 0;
  bool enabled = true;
  bool focusable = false;
  bool focused = false;
  bool hovered = false;
  bool captured = false;
};

} // namespace cgpui

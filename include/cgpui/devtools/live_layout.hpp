#pragma once

#include <optional>
#include <string>
#include <vector>

namespace cgpui::devtools {

struct WidthRange {
  float minimum = 0;
  float maximum = 0;
};

// Each key names an existing scene node. No property is editable by default.
struct LayoutField {
  std::string key;
  std::optional<WidthRange> width;
  bool visibility = false;
  std::vector<std::string> actions;
};

// An absent property selects the scene default, not the previous override.
struct LayoutOverride {
  std::optional<float> width;
  std::optional<bool> visible;
  std::optional<std::string> action;
  friend bool operator==(const LayoutOverride&, const LayoutOverride&) = default;
};

} // namespace cgpui::devtools

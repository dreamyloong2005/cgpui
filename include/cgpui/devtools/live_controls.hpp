#pragma once

#include <string>
#include <vector>

namespace cgpui::devtools {

// One registered container. Children may only use the scene's declared keys.
struct ControlsField {
  std::string key;
  std::vector<std::string> keys;
  float maximum_gap = 8;
};

struct ControlOverride {
  std::string key;
  bool number = false; // slider or number
  friend bool operator==(const ControlOverride&, const ControlOverride&) = default;
};

// Child order is significant. An explicit empty list removes all controls.
struct ControlsOverride {
  std::string key;
  bool column = false; // row or column
  float gap = 8;
  std::vector<ControlOverride> children;
  friend bool operator==(const ControlsOverride&, const ControlsOverride&) = default;
};

} // namespace cgpui::devtools

#pragma once

#include "cgpui/ui/observation/frame.hpp"

namespace cgpui::testing {

// All supplied fields must match. Never interpret a display name as a key.
struct Locator {
  std::vector<std::string> key_path;
  std::optional<AccessibilityRole> role;
  std::optional<std::string> name;
};

enum class Match { missing, unique, ambiguous };

struct Selection {
  Match match = Match::missing;
  std::vector<NodeHandle> candidates;
  [[nodiscard]] std::optional<NodeHandle> unique() const;
};

[[nodiscard]] Selection locate(const FrameSample& frame, const Locator& locator);

} // namespace cgpui::testing

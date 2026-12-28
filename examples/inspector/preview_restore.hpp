#pragma once

#include <optional>
#include <string_view>

namespace inspector {

struct ProgressSeed {
  int percent;
  bool slider;
};

struct PreviewSeed {
  ProgressSeed a, b;
  int schema = 1;
};

// Strict private startup payload, before either preview window exists.
// Focus is a logical slider key, never an element ID from the old process.
[[nodiscard]] std::optional<PreviewSeed> parse_preview_seed(std::string_view text);
[[nodiscard]] std::optional<PreviewSeed> parse_preview_start(std::string_view first);

} // namespace inspector

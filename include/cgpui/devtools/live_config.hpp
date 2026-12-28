#pragma once

#include "cgpui/devtools/live_controls.hpp"
#include "cgpui/devtools/live_layout.hpp"
#include "cgpui/ui/style_tokens.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cgpui::devtools {

inline constexpr std::size_t live_config_byte_limit = 16 * 1024;

struct SpacingField {
  std::string name;
  float minimum = 0;
  float maximum = 0;
};

// A preview explicitly opts into each editable token and parameter.
struct LiveSchema {
  std::string scene;
  std::vector<std::string> colors;
  std::vector<SpacingField> spacing;
  std::vector<std::string> color_parameters;
  std::vector<LayoutField> layout;
  std::optional<ControlsField> controls;
};

struct LiveRgb {
  std::uint8_t red, green, blue;
  [[nodiscard]] Color color() const;
  friend bool operator==(LiveRgb, LiveRgb) = default;
};

struct LivePatch {
  std::map<std::string, LiveRgb> colors;
  std::map<std::string, float> spacing;
  std::map<std::string, LiveRgb> parameters;
  std::map<std::string, LayoutOverride> layout;
  std::optional<ControlsOverride> controls;
  friend bool operator==(const LivePatch&, const LivePatch&) = default;
};

struct LiveError {
  std::size_t line = 0;
  std::size_t column = 0;
  std::string message;
};

using LiveResult = std::expected<LivePatch, LiveError>;

[[nodiscard]] LiveResult parse_live_config(std::string_view text, const LiveSchema& schema);
[[nodiscard]] Theme live_theme(const Theme& original, const LivePatch& patch);

} // namespace cgpui::devtools

#include "grid_css_writing_mode_internal.hpp"
#include "grid_css_internal.hpp"

namespace cgpui::grid_css {
namespace {

// The pre-cascade axis scan, typed grammar and CSSOM must recognize
// exactly the same set of writing-mode keywords.
struct Keyword {
  std::string_view name;
  GridWritingMode mode;
};

constexpr Keyword modes[] = {
    {"horizontal-tb", GridWritingMode::horizontal_tb},
    {"vertical-lr", GridWritingMode::vertical_lr},
    {"vertical-rl", GridWritingMode::vertical_rl},
    {"sideways-lr", GridWritingMode::sideways_lr},
    {"sideways-rl", GridWritingMode::sideways_rl},
};

} // namespace

std::optional<GridWritingMode> writing_mode_keyword(std::string_view text) {
  for (const auto& entry : modes) if (equal(text, entry.name)) return entry.mode;
  return std::nullopt;
}

std::string_view writing_mode_name(GridWritingMode mode) {
  for (const auto& entry : modes) if (mode == entry.mode) return entry.name;
  return "horizontal-tb";
}

} // namespace cgpui::grid_css

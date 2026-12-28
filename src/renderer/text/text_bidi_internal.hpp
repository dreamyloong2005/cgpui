#pragma once

#include "text_bidi_columns_internal.hpp"

namespace cgpui::detail {

struct BidiParagraph {
  std::string_view text;
  TextShapingDirection direction;
};

[[nodiscard]] bool text_may_need_bidi(BidiParagraph run);
[[nodiscard]] bool text_bidi_whitespace(BidiParagraph run, BidiBytes column);

// Resolve before wrapping. Empty means all columns have level zero.
[[nodiscard]] std::vector<std::uint8_t> bidi_levels(
    BidiParagraph run, BidiColumns columns);

[[nodiscard]] std::vector<std::uint8_t> bidi_display_levels(
    std::span<const std::string_view, 3> parts, std::span<const std::size_t> scalar_ends,
    std::span<const std::size_t> display_ends);

} // namespace cgpui::detail

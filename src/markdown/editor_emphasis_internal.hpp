#pragma once

#include "cgpui/markdown/inline.hpp"

#include <optional>
#include <string>

namespace cgpui::markdown::detail {

// Offsets in the inline fragment, excluding block prefixes and table syntax.
struct InlineChange {
  std::string text;
  std::size_t left, right;
};

struct InlineTarget {
  std::size_t left, right;
  // Null only for literal placeholder removal. No other style may change.
  bool InlineSpan::* style;
  bool enable;
};

// Reject protected edges before deciding to leave an already styled row alone.
[[nodiscard]] const InlineSpan* classify_emphasis(std::string_view source, const std::vector<InlineSpan>& spans,
                                                  InlineTarget& target);
[[nodiscard]] bool same_inline_content(std::string_view source, const std::vector<InlineSpan>& spans,
                                       InlineTarget target, const InlineChange& change);
[[nodiscard]] std::optional<InlineChange> change_emphasis(std::string_view source, std::size_t left,
                                                         std::size_t right, std::string_view marker,
                                                         bool enable_only = false);
[[nodiscard]] std::optional<InlineChange> toggle_placeholder(std::string_view source, std::size_t at,
                                                            std::string_view marker);

} // namespace cgpui::markdown::detail

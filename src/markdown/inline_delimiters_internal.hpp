#pragma once

#include "cgpui/markdown/inline.hpp"

#include <cstddef>
#include <string_view>
#include <vector>

namespace cgpui::markdown::detail {

// One entry per source byte. Matched emphasis bytes point to their mirror:
// ***a** b* pairs 0:8, 1:5, 2:4. Other emphasis bytes retain npos. Backticks
// and link punctuation use separate, forward-only indices in this same map.
[[nodiscard]] std::vector<std::size_t> inline_mates(std::string_view source);
// The caller must have built the map for this exact source.
[[nodiscard]] std::vector<InlineSpan> inline_spans(std::string_view source,
                                                  const std::vector<std::size_t>& mates);
// Width of a single emphasis segment, starting at its first marker byte.
[[nodiscard]] std::size_t inline_width(std::string_view source,
                                       const std::vector<std::size_t>& mates, std::size_t start);
[[nodiscard]] bool inline_escape(std::string_view source, std::size_t start);
[[nodiscard]] std::size_t inline_run(std::string_view source, std::size_t start);

} // namespace cgpui::markdown::detail

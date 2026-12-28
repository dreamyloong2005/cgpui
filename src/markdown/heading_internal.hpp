#pragma once

#include <cstddef>
#include <string_view>

namespace cgpui::markdown::detail {

// Byte ranges in one physical ATX line. A closing run is optional;
// when present, [end, close) includes its preceding separator.
struct Heading {
  std::size_t marker, level, begin, end, close;
};

// Only for a line already classified as a heading by the block parser.
[[nodiscard]] Heading heading_parts(std::string_view line);
[[nodiscard]] bool has_closing_hashes(std::string_view body);

} // namespace cgpui::markdown::detail

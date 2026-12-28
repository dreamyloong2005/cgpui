#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace cgpui::detail {

struct GraphemeCodepoint {
  std::uint32_t value = 0;
  std::size_t next = 0;
};

[[nodiscard]] bool is_utf8_continuation(char value);
[[nodiscard]] std::size_t next_codepoint_boundary(std::string_view text,
                                                   std::size_t offset);
[[nodiscard]] GraphemeCodepoint decode_codepoint(std::string_view text,
                                                  std::size_t offset);
[[nodiscard]] bool is_combining_mark(std::uint32_t value);
[[nodiscard]] bool is_variation_selector(std::uint32_t value);
[[nodiscard]] bool is_regional_indicator(std::uint32_t value);
[[nodiscard]] bool is_zero_width_joiner(std::uint32_t value);

// A sufficient, not necessary, condition for restarting a forward walk on
// valid UTF-8. In particular, an RI can depend on unbounded earlier context.
[[nodiscard]] bool can_restart_grapheme(std::string_view text, std::size_t offset);
// The TextModel subset, starting at a known boundary, without owning the text.
[[nodiscard]] std::size_t next_grapheme_boundary(std::string_view text,
                                                  std::size_t offset);

} // namespace cgpui::detail

#pragma once

#include "cgpui/renderer/text/text_measurement.hpp"

#include <span>

namespace cgpui::detail {

struct BidiBytes {
  std::size_t byte_start, byte_end;
};

// Before shaping we only need one end offset per grapheme. Reuse full
// columns when the caller already has them, even for a paragraph slice.
struct BidiColumns {
  std::span<const TextGraphemeColumn> columns;
  std::span<const std::size_t> ends;
  std::size_t first = 0;
  std::span<const std::size_t> sequence{};
  // Set only for scalar offsets over discontiguous UTF-8 views.
  std::span<const std::string_view> parts{};
  [[nodiscard]] char32_t base(std::string_view text, std::size_t index) const;

  constexpr std::size_t size() const {
    if (!sequence.empty()) return sequence.size();
    return (columns.empty() ? ends.size() : columns.size()) - first;
  }
  constexpr BidiBytes operator[](std::size_t index) const {
    const auto i = first + (sequence.empty() ? index : sequence[index]);
    if (columns.empty()) return {i ? ends[i - 1] : 0, ends[i]};
    return {columns[i].byte_start, columns[i].byte_end};
  }
};

} // namespace cgpui::detail

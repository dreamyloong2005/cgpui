#pragma once

#include "text_shaping_native_internal.hpp"

#include <optional>
#include <span>

namespace cgpui::detail {

// [first, last) is a range of grapheme columns. Return the first column
// still to emit, possibly beyond last when the face formed a ligature.
[[nodiscard]] std::optional<std::size_t> append_rich_piece(
    NativeShapeBuilder& builder, const TextShapingRequest& request, const FontDescriptor& face,
    std::span<const TextGraphemeColumn> columns, std::size_t first, std::size_t last,
    std::optional<TextShapingDirection> direction);

} // namespace cgpui::detail

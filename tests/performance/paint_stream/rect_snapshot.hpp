#pragma once

#include "cgpui/ui/paint.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace lab::paint_stream {
class RectStream;

// Independent, contiguous copy for readers that need PaintList::commands()
// semantics. The inline budget excludes the nested stack allocations.
[[nodiscard]] std::optional<std::vector<cgpui::PaintCommand>> read_rect_commands(
    const RectStream& stream, std::size_t max_inline_bytes);

} // namespace lab::paint_stream

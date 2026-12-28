#pragma once

#include <cstddef>
#include <string_view>

namespace cgpui::detail {

// After the entire splice, the left and right fragments may now be
// one grapheme. Return the first stop at or after the edit seam.
[[nodiscard]] std::size_t text_edit_boundary(std::string_view text, std::size_t seam);

} // namespace cgpui::detail

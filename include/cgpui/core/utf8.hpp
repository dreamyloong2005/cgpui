#pragma once

#include <string_view>

namespace cgpui::utf8 {

// Accept empty input. Reject malformed sequences, overlong encodings,
// surrogates and values outside the Unicode scalar range.
[[nodiscard]] bool valid(std::string_view bytes);
// Also reject C0/C1 controls, DEL and Unicode line/paragraph separators.
[[nodiscard]] bool single_line(std::string_view bytes);

} // namespace cgpui::utf8

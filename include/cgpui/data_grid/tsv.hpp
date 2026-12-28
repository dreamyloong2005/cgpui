#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cgpui {

struct GridTsv {
  std::size_t rows = 0;
  std::size_t columns = 0;
  std::vector<std::string> cells; // Row-major, literal text, no formula evaluation.
};

// Rectangular UTF-8 text without NUL, at most 4 MiB on the wire and 65,536
// cells. max_cells can tighten this limit. Empty input means one empty cell.
// Accept LF or CRLF records; a final terminator does not add a phantom row.
// Quotes must enclose a whole field; double a quote to escape it. Embedded
// tabs and line breaks inside quotes are preserved byte for byte.
[[nodiscard]] std::optional<GridTsv> decode_grid_tsv(
    std::string_view text, std::size_t max_cells = 65'536);

// Emit tabs and CRLF, with no trailing record terminator. Reject invalid
// dimensions and apply the byte limit after quoting and escaping.
[[nodiscard]] std::optional<std::string> encode_grid_tsv(const GridTsv& table);

} // namespace cgpui

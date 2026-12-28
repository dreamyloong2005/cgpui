#include "cgpui/data_grid/tsv.hpp"

#include <algorithm>
#include <cstdint>

namespace cgpui {
namespace {

constexpr std::size_t byte_limit = 4 * 1024 * 1024;
constexpr std::size_t cell_limit = 65'536;

bool valid_text(std::string_view text) {
  for (std::size_t i = 0; i < text.size();) {
    const auto lead = static_cast<unsigned char>(text[i++]);
    if (!lead) return false;
    if (lead < 0x80) continue;
    if (lead < 0xc2 || lead > 0xf4) return false;
    const unsigned count = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
    if (count > text.size() - i) return false;
    std::uint32_t code = lead & (0x3fU >> count);
    for (unsigned j = 0; j < count; ++j) {
      const auto byte = static_cast<unsigned char>(text[i++]);
      if ((byte & 0xc0) != 0x80) return false;
      code = (code << 6) | (byte & 0x3f);
    }
    if ((count == 2 && code < 0x800) || (count == 3 && code < 0x10000) ||
        (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff) return false;
  }
  return true;
}

// Consume the field, leaving its delimiter for the row parser.
bool take_field(std::string_view& input, std::string& value) {
  if (!input.starts_with('"')) {
    const auto n = std::min(input.find_first_of("\"\t\r\n"), input.size());
    value.assign(input.substr(0, n));
    input.remove_prefix(n);
    return true;
  }
  input.remove_prefix(1);
  for (;;) {
    const auto n = input.find('"');
    if (n == input.npos) return false;
    value.append(input.substr(0, n));
    input.remove_prefix(n + 1);
    if (!input.starts_with('"')) return true;
    value.push_back('"');
    input.remove_prefix(1);
  }
}

} // namespace

std::optional<GridTsv> decode_grid_tsv(std::string_view text, std::size_t max_cells) {
  if (text.size() > byte_limit || !valid_text(text)) return {};
  max_cells = std::min(max_cells, cell_limit);
  GridTsv table;
  std::size_t width = 0;
  for (;;) {
    if (table.cells.size() >= max_cells || (table.rows && width >= table.columns)) return {};
    if (!take_field(text, table.cells.emplace_back())) return {};
    ++width;
    if (text.starts_with('\t')) {
      text.remove_prefix(1);
      continue;
    }
    if (!table.rows) table.columns = width;
    if (width != table.columns) return {};
    ++table.rows;
    width = 0;
    if (text.starts_with("\r\n")) text.remove_prefix(2);
    else if (text.starts_with('\n')) text.remove_prefix(1);
    else if (!text.empty()) return {};
    if (text.empty()) return table;
  }
}

std::optional<std::string> encode_grid_tsv(const GridTsv& table) {
  if (!table.rows || !table.columns || table.rows > cell_limit / table.columns ||
      table.rows * table.columns != table.cells.size()) return {};
  std::string text;
  for (std::size_t i = 0; i < table.cells.size(); ++i) {
    const auto& cell = table.cells[i];
    if (i) {
      const std::string_view separator = i % table.columns ? "\t" : "\r\n";
      if (separator.size() > byte_limit - text.size()) return {};
      text.append(separator);
    }
    if (cell.size() > byte_limit - text.size() || !valid_text(cell)) return {};
    // An empty last row in a single-column table would look like a trailing
    // terminator. Quote it explicitly so that it survives the round trip.
    const bool empty_last = table.columns == 1 && table.rows > 1 &&
                            i + 1 == table.rows && cell.empty();
    if (!empty_last && cell.find_first_of("\"\t\r\n") == cell.npos) {
      text.append(cell);
      continue;
    }
    const auto extra = 2 + std::ranges::count(cell, '"');
    if (static_cast<std::size_t>(extra) > byte_limit - text.size() - cell.size()) return {};
    text.push_back('"');
    for (char ch : cell) {
      if (ch == '"') text.push_back('"');
      text.push_back(ch);
    }
    text.push_back('"');
  }
  return text;
}

} // namespace cgpui

#include "ledger.hpp"

#include <array>
#include <charconv>
#include <fstream>
#include <stdexcept>
#include <string_view>

namespace lab::grid {
namespace {
namespace fs = std::filesystem;

constexpr std::size_t max_rows = 1'000'000;
constexpr std::size_t max_cells = 65'536;
constexpr std::string_view magic = "CGPUI-LEDGER 1 ";
constexpr std::size_t digits = 7;
constexpr std::size_t header_size = magic.size() + digits + 1;
// Printable ASCII fields, space padded, with four tabs and a final LF.
constexpr std::array<std::size_t, 5> widths{10, 21, 14, 14, 32};
constexpr std::size_t record_size = 96;
using Fields = std::array<std::string_view, widths.size()>;

std::size_t open_ledger(std::ifstream& input, const fs::path& file) {
  if (!fs::is_regular_file(file)) return 0;
  input.open(file, std::ios::binary | std::ios::ate);
  const std::streamoff size = input.tellg();
  if (size < 0) return 0;
  std::array<char, header_size> bytes{};
  if (!input.seekg(0).read(bytes.data(), bytes.size())) return 0;
  if (!std::string_view(bytes.data(), bytes.size()).starts_with(magic) || bytes.back() != '\n')
    return 0;
  std::size_t rows = 0;
  const auto* first = bytes.data() + magic.size();
  const auto [end, error] = std::from_chars(first, first + digits, rows);
  if (error != std::errc{} || end != first + digits || !rows || rows > max_rows ||
      size != static_cast<std::streamoff>(header_size + rows * record_size)) return 0;
  return rows;
}

bool parse(std::string_view record, cgpui::RowId id, Fields& fields) {
  for (std::size_t i = 0; i < widths.size(); ++i) {
    if (record.size() <= widths[i] ||
        record[widths[i]] != (i + 1 == widths.size() ? '\n' : '\t')) return false;
    auto value = record.substr(0, widths[i]);
    for (char c : value) if (c < ' ' || c > '~') return false;
    while (value.ends_with(' ')) value.remove_suffix(1);
    if (value.empty()) return false;
    fields[i] = value;
    record.remove_prefix(widths[i] + 1);
  }
  return record.empty() && fields.front() == std::to_string(id);
}

} // namespace

bool Ledger::create(const fs::path& file, std::size_t rows) {
  if (!rows || rows > max_rows) return false;
  std::ofstream out(file, std::ios::binary | std::ios::noreplace);
  if (!out) return false;
  const auto count = std::to_string(rows);
  out << magic << std::string(digits - count.size(), '0') << count << '\n';
  constexpr std::array regions{"North", "East", "South", "West"};
  constexpr std::array states{"New", "Active", "Review"};
  std::string record;
  record.reserve(record_size);
  for (std::size_t row = 0; row < rows; ++row) {
    const auto id = std::to_string(row + 1);
    const auto name = "Account " + id;
    const auto note = "Batch " + std::to_string(row / 64 + 1);
    const Fields fields{id, name, regions[row % regions.size()], states[row % states.size()], note};
    record.clear();
    for (std::size_t i = 0; i < fields.size(); ++i) {
      record.append(fields[i]).append(widths[i] - fields[i].size(), ' ');
      record += i + 1 == fields.size() ? '\n' : '\t';
    }
    if (!out.write(record.data(), record.size())) return false;
  }
  out.close();
  return static_cast<bool>(out);
}

Ledger::Ledger(const fs::path& file) : file_(fs::absolute(file)) {
  std::ifstream input;
  rows_ = open_ledger(input, file_);
  if (!rows_) throw std::runtime_error("Invalid or unreadable CGPUI ledger");
}

std::size_t Ledger::count() const { return rows_; }

std::vector<cgpui::GridColumn> Ledger::columns() const {
  return {{1, "Record ID", 130, true, true}, {2, "Account", 200, false, false},
          {3, "Region", 150, false, false}, {4, "Status", 150, false, false},
          {5, "Notes", 260, false, false}};
}

std::vector<std::string> Ledger::read(std::span<const cgpui::RowId> rows,
                                      std::span<const cgpui::ColumnId> cols,
                                      std::stop_token stop) const try {
  if (stop.stop_requested() || rows.empty() || cols.empty() ||
      rows.size() > max_cells / cols.size()) return {};
  for (auto col : cols) if (!col || col > widths.size()) return {};
  std::ifstream input;
  if (open_ledger(input, file_) != rows_) return {};
  std::vector<std::string> result;
  result.reserve(rows.size() * cols.size());
  std::array<char, record_size> bytes{};
  cgpui::RowId next = 1;
  for (auto id : rows) {
    if (stop.stop_requested() || !id || id > rows_) return {};
    if (id != next) input.seekg(static_cast<std::streamoff>(header_size + (id - 1) * record_size));
    if (!input.read(bytes.data(), bytes.size())) return {};
    Fields fields;
    if (!parse({bytes.data(), bytes.size()}, id, fields)) return {};
    for (auto col : cols) result.emplace_back(fields[col - 1]);
    next = id + 1;
  }
  if (stop.stop_requested()) return {};
  return result;
} catch (const std::exception&) {
  return {};
}

} // namespace lab::grid

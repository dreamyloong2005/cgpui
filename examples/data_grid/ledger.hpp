#pragma once

#include "cgpui/data_grid/source.hpp"

#include <cstddef>
#include <filesystem>
#include <span>
#include <stop_token>
#include <string>
#include <vector>

namespace lab::grid {

// Read-only demonstration file. Row IDs are one-based record numbers.
// Each read owns its stream so concurrent page requests need no shared cursor.
class Ledger {
 public:
  static bool create(const std::filesystem::path& file, std::size_t rows);
  explicit Ledger(const std::filesystem::path& file);
  [[nodiscard]] std::size_t count() const;
  [[nodiscard]] std::vector<cgpui::GridColumn> columns() const;
  [[nodiscard]] std::vector<std::string> read(std::span<const cgpui::RowId> rows,
                                            std::span<const cgpui::ColumnId> cols,
                                            std::stop_token stop) const;

 private:
  std::filesystem::path file_;
  std::size_t rows_;
};

} // namespace lab::grid

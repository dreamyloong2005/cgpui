#pragma once

#include "ledger.hpp"
#include "cgpui/data_grid/edits.hpp"
#include "cgpui/data_grid/pages.hpp"

#include <string>

namespace lab::grid {

class LedgerSource final : public cgpui::GridDataSource {
 public:
  explicit LedgerSource(const std::filesystem::path& path);
  // GridQuery::filter for [first, last], intersected with the file's row IDs.
  // A reversed or disjoint interval selects no rows.
  [[nodiscard]] static std::string interval(cgpui::RowId first, cgpui::RowId last);
  std::vector<cgpui::GridColumn> columns() const override;
  std::size_t row_count(const cgpui::GridQuery&) const override;
  cgpui::RowId row_id(const cgpui::GridQuery&, std::size_t index) const override;
  std::optional<std::size_t> row_index(const cgpui::GridQuery&, cgpui::RowId id) const override;
  cgpui::GridBatch read(const cgpui::GridRequest&) override;
  std::optional<cgpui::GridValue> loaded(cgpui::GridKey key) const;

  std::shared_ptr<const Ledger> file;
  std::shared_ptr<cgpui::GridEdits> edits;
  cgpui::GridPages pages;
};

} // namespace lab::grid

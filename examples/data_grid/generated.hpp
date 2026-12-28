#pragma once

#include "cgpui/data_grid/source.hpp"

namespace lab::grid {

class Generated : public cgpui::GridDataSource {
 public:
  explicit Generated(std::size_t rows = 1'000'000);
  std::vector<cgpui::GridColumn> columns() const override;
  std::size_t row_count(const cgpui::GridQuery& query) const override;
  cgpui::RowId row_id(const cgpui::GridQuery& query, std::size_t index) const override;
  std::optional<std::size_t> row_index(const cgpui::GridQuery& query, cgpui::RowId id) const override;
  cgpui::GridBatch read(const cgpui::GridRequest& request) override;
  std::size_t reads = 0;

 private:
  std::size_t count_;
};

} // namespace lab::grid

#pragma once

#include "cgpui/data_grid/source.hpp"

#include <memory>
#include <string_view>

namespace cgpui {

// Immutable, owning work item. Only this object (not the cache or the
// GridRequest spans) crosses the worker boundary.
struct GridPageRequest {
  std::uint64_t ticket;
  GridQuery query;
  std::vector<RowId> rows;
  std::vector<ColumnId> columns;
  std::stop_token stop;
};

// UI-thread adapter for a single grid with reuse_overlap=false. Call read
// with the complete visible block, dispatch take() items on a bounded pool,
// and invalidate_visible() on each accepted completion. The source's index
// mapping must be stable within a query. Pages contain original values only.
class GridPages {
 public:
  explicit GridPages(std::size_t rows_per_page = 32, std::size_t max_pages = 16);
  ~GridPages();

  GridBatch read(const GridRequest& view, const GridDataSource& source);
  [[nodiscard]] std::shared_ptr<const GridPageRequest> take();
  // False for stale or duplicate tickets. Invalid results on a current ticket
  // settle as an error, never as valid data or an automatic retry loop.
  bool complete(std::uint64_t ticket, GridBatch batch);
  void reset();
  [[nodiscard]] bool pending() const;
  [[nodiscard]] bool failed() const;
  [[nodiscard]] std::size_t cached_cells() const;
  // Original value for a loaded visible cell, borrowed until cache mutation.
  [[nodiscard]] std::optional<std::string_view> lookup(GridKey key) const;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui

#pragma once

#include "cgpui/data_grid/pages.hpp"

#include <map>
#include <unordered_map>

namespace cgpui {

struct GridPages::State {
  enum class Phase { queued, running, loaded, error };
  struct Page {
    std::shared_ptr<const GridPageRequest> work;
    std::stop_source cancel;
    std::uint64_t last_used;
    Phase phase = Phase::queued;
    std::vector<std::string> cells;
  };
  struct Location {
    std::size_t page;
    std::size_t offset;
  };
  std::size_t height;
  std::size_t capacity;
  std::uint64_t ticket = 0;
  std::uint64_t frame = 0;
  GridQuery query;
  std::vector<ColumnId> columns;
  std::map<std::size_t, Page> pages;
  std::unordered_map<RowId, Location> visible;
  std::unordered_map<ColumnId, std::size_t> indices;

  bool prepare(const GridRequest& view, const GridDataSource& source);
  void prune();
};

} // namespace cgpui

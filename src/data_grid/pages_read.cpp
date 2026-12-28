#include "pages_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui {

bool GridPages::State::prepare(const GridRequest& view, const GridDataSource& source) {
  ++frame;
  visible.clear();
  const auto count = source.row_count(view.query);
  std::size_t needed = 0;
  for (const auto id : view.rows) {
    const auto row = source.row_index(view.query, id);
    if (!id || !row || *row >= count || view.stop.stop_requested()) return false;
    const auto index = *row / height;
    const Location loc{index, *row % height};
    if (!visible.emplace(id, loc).second) return false;
    auto it = pages.find(index);
    if (it == pages.end()) {
      if (++needed > capacity) return false;
      const auto start = index * height;
      const auto size = std::min(height, count - start);
      std::vector<RowId> keys;
      keys.reserve(size);
      for (std::size_t i = 0; i < size; ++i) {
        const auto key = source.row_id(view.query, start + i);
        if (!key || source.row_index(view.query, key) != start + i ||
            view.stop.stop_requested()) return false;
        keys.push_back(key);
      }
      std::stop_source cancel;
      auto request = std::make_shared<GridPageRequest>(
          ++ticket, query, std::move(keys), columns, cancel.get_token());
      it = pages.emplace(index, Page{std::move(request), std::move(cancel), frame}).first;
    } else if (it->second.last_used != frame) {
      if (++needed > capacity) return false;
      it->second.last_used = frame;
    }
    const auto& keys = it->second.work->rows;
    if (loc.offset >= keys.size() || keys[loc.offset] != id) return false;
  }
  prune();
  return true;
}

GridBatch GridPages::read(const GridRequest& view, const GridDataSource& source) {
  auto& s = *state_;
  GridBatch result{view.query.version, {}};
  if (view.stop.stop_requested() || view.rows.empty() || view.columns.empty() ||
      std::max(s.height, view.rows.size()) > 65'536 / view.columns.size()) {
    reset();
    return result;
  }
  if (view.query != s.query || !std::ranges::equal(view.columns, s.columns)) {
    reset();
    s.query = view.query;
    s.columns.assign(view.columns.begin(), view.columns.end());
    for (auto id : view.columns) {
      if (!id || !s.indices.emplace(id, s.indices.size()).second) {
        reset();
        return result;
      }
    }
  }
  if (!s.prepare(view, source)) {
    reset();
    return result;
  }
  result.cells.reserve(view.rows.size() * view.columns.size());
  for (const auto id : view.rows) {
    const auto loc = s.visible.at(id);
    const auto& page = s.pages.at(loc.page);
    if (page.phase == State::Phase::loaded) {
      const auto begin = page.cells.begin() + loc.offset * s.columns.size();
      result.cells.insert(result.cells.end(), begin, begin + s.columns.size());
    } else {
      result.cells.insert(result.cells.end(), s.columns.size(),
                          page.phase == State::Phase::error ? "Read error" : "...");
    }
  }
  return result;
}

} // namespace cgpui

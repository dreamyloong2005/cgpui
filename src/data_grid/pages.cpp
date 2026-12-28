#include "pages_internal.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace cgpui {

GridPages::GridPages(std::size_t rows_per_page, std::size_t max_pages) {
  if (!rows_per_page || rows_per_page > 65'536 || !max_pages)
    throw std::invalid_argument("Invalid grid page limits");
  state_ = std::make_unique<State>(rows_per_page, max_pages);
}

GridPages::~GridPages() { reset(); }

void GridPages::reset() {
  auto& s = *state_;
  for (auto& [_, page] : s.pages) page.cancel.request_stop();
  s.pages.clear();
  s.visible.clear();
  s.columns.clear();
  s.indices.clear();
}

void GridPages::State::prune() {
  for (auto it = pages.begin(); it != pages.end();) {
    auto& page = it->second;
    if (page.last_used == frame || page.phase == Phase::loaded) {
      ++it;
    } else {
      page.cancel.request_stop();
      it = pages.erase(it);
    }
  }
  while (pages.size() > capacity) {
    pages.erase(std::ranges::min_element(pages, {}, [](const auto& entry) {
      return entry.second.last_used;
    }));
  }
}

std::shared_ptr<const GridPageRequest> GridPages::take() {
  for (auto& [_, page] : state_->pages) {
    if (page.phase != State::Phase::queued) continue;
    page.phase = State::Phase::running;
    return page.work;
  }
  return {};
}

bool GridPages::complete(std::uint64_t ticket, GridBatch batch) {
  for (auto& [_, page] : state_->pages) {
    const auto& work = *page.work;
    if (work.ticket != ticket || page.phase != State::Phase::running) continue;
    if (batch.version != work.query.version ||
        batch.cells.size() != work.rows.size() * work.columns.size()) {
      page.phase = State::Phase::error;
    } else {
      page.cells = std::move(batch.cells);
      page.phase = State::Phase::loaded;
    }
    return true;
  }
  return false;
}

bool GridPages::pending() const {
  return std::ranges::any_of(state_->pages, [](const auto& entry) {
    const auto phase = entry.second.phase;
    return phase == State::Phase::queued || phase == State::Phase::running;
  });
}

bool GridPages::failed() const {
  return std::ranges::any_of(state_->pages, [](const auto& entry) {
    return entry.second.phase == State::Phase::error;
  });
}

std::size_t GridPages::cached_cells() const {
  std::size_t cells = 0;
  for (const auto& [_, page] : state_->pages) cells += page.cells.size();
  return cells;
}

std::optional<std::string_view> GridPages::lookup(GridKey key) const {
  const auto& s = *state_;
  const auto row = s.visible.find(key.row);
  const auto col = s.indices.find(key.column);
  if (row == s.visible.end() || col == s.indices.end()) return {};
  const auto& page = s.pages.at(row->second.page);
  if (page.phase != State::Phase::loaded) return {};
  return page.cells[row->second.offset * s.columns.size() + col->second];
}

} // namespace cgpui

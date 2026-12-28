#include "cgpui/data_grid/edits.hpp"

#include <limits>
#include <list>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
#include <utility>

namespace cgpui {
namespace {

constexpr auto last_revision = std::numeric_limits<std::uint64_t>::max();

struct Exchange {
  GridKey key;
  std::string alternate;
};

using Batch = std::vector<Exchange>;
using History = std::list<Batch>;

} // namespace

struct GridEdits::State {
  std::mutex mutex;
  std::map<ColumnId, bool> writable;
  std::map<GridKey, GridValue> overlay;
  std::size_t limit;
  History undo;
  History redo;

  // Each batch holds only the opposite value. Swapping it with the current
  // text implements both directions without ever restoring an old revision.
  void apply(Batch& batch) {
    for (auto& item : batch) {
      auto& cell = overlay.at(item.key);
      cell.text.swap(item.alternate);
      ++cell.revision;
    }
  }

  GridCommit replay(History& from, History& to, std::vector<GridKey>& changed) {
    std::lock_guard lock(mutex);
    if (from.empty()) return GridCommit::rejected;
    std::vector<GridKey> keys;
    keys.reserve(from.front().size());
    for (const auto& item : from.front()) {
      if (overlay.at(item.key).revision == last_revision) return GridCommit::rejected;
      keys.push_back(item.key);
    }
    apply(from.front());
    to.splice(to.begin(), from, from.begin());
    changed.swap(keys);
    return GridCommit::applied;
  }
};

GridEdits::GridEdits(std::span<const GridColumn> columns, std::size_t history_limit)
    : state_(std::make_unique<State>()) {
  state_->limit = history_limit;
  for (const auto& column : columns) {
    if (!column.id || !state_->writable.emplace(column.id, !column.read_only).second)
      throw std::invalid_argument("GridEdits requires unique, nonzero column keys");
  }
}

GridEdits::~GridEdits() = default;

GridValue GridEdits::value(GridKey key, std::string_view original) const {
  std::lock_guard lock(state_->mutex);
  const auto it = state_->overlay.find(key);
  if (it != state_->overlay.end()) return it->second;
  return {std::string(original), 0};
}

GridCommit GridEdits::commit(std::span<const GridEdit> changes, std::vector<GridKey>& changed) {
  if (changes.empty()) return GridCommit::rejected;
  auto& s = *state_;
  std::lock_guard lock(s.mutex);
  std::set<GridKey> seen;
  for (const auto& edit : changes) {
    const auto column = s.writable.find(edit.key.column);
    if (!edit.key.row || column == s.writable.end() || !column->second ||
        !seen.insert(edit.key).second) return GridCommit::rejected;
  }

  // Stage new nodes and both sides of each exchange before publishing
  // anything. An invalid final cell cannot leave a partially pasted range.
  std::map<GridKey, GridValue> fresh;
  Batch batch;
  std::vector<GridKey> keys;
  for (const auto& edit : changes) {
    const auto it = s.overlay.find(edit.key);
    if (it == s.overlay.end()) {
      if (edit.before.revision != 0) return GridCommit::conflict;
    } else if (it->second.revision != edit.before.revision || it->second.text != edit.before.text) {
      return GridCommit::conflict;
    }
    if (edit.text == edit.before.text) continue;
    if (edit.before.revision == last_revision) return GridCommit::rejected;
    if (it == s.overlay.end()) fresh.emplace(edit.key, edit.before);
    batch.push_back({edit.key, edit.text});
    keys.push_back(edit.key);
  }
  if (!batch.empty()) {
    s.undo.push_front(std::move(batch));
    s.overlay.merge(fresh);
    s.apply(s.undo.front());
    if (s.undo.size() > s.limit) s.undo.pop_back();
    s.redo.clear();
  }
  changed.swap(keys);
  return GridCommit::applied;
}

GridCommit GridEdits::undo(std::vector<GridKey>& changed) {
  return state_->replay(state_->undo, state_->redo, changed);
}

GridCommit GridEdits::redo(std::vector<GridKey>& changed) {
  return state_->replay(state_->redo, state_->undo, changed);
}

} // namespace cgpui

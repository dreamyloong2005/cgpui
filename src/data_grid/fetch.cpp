#include "grid_internal.hpp"

#include <utility>

namespace cgpui {
namespace {

// Gather only the IDs entering one axis. With both axes changed we use
// a single full visible block instead of issuing several partial reads.
struct Reuse {
  struct Location { bool cached; std::size_t index; };
  std::vector<Location> mapping;
  std::vector<std::uint64_t> missing;

  Reuse(const std::vector<std::uint64_t>& old, const std::vector<std::uint64_t>& next) {
    std::unordered_map<std::uint64_t, std::size_t> indices;
    indices.reserve(old.size());
    for (std::size_t i = 0; i < old.size(); ++i) indices.emplace(old[i], i);
    mapping.reserve(next.size());
    for (const auto key : next) {
      const auto it = indices.find(key);
      if (it != indices.end()) mapping.push_back({true, it->second});
      else {
        mapping.push_back({false, missing.size()});
        missing.push_back(key);
      }
    }
  }
};

} // namespace

bool DataGrid::State::read_block(std::span<const RowId> rows, std::span<const ColumnId> cols,
                                std::stop_token stop, std::vector<std::string>& result) {
  if (stop.stop_requested()) return false;
  if (rows.empty() || cols.empty()) return true;
  ++requests;
  requested += rows.size() * cols.size();
  // A data source can publish a new query during read, even at the same
  // data version. Never merge its old block into a replacement viewport.
  const auto generation = query_generation;
  const auto snapshot = query;
  auto batch = source.read({snapshot, rows, cols, stop});
  if (stop.stop_requested() || generation != query_generation || batch.version != snapshot.version ||
      batch.cells.size() != rows.size() * cols.size()) return false;
  result = std::move(batch.cells);
  return true;
}

bool DataGrid::State::fetch(std::stop_token stop) {
  std::vector<RowId> rows;
  std::vector<ColumnId> cols;
  rows.reserve(y.slots.size());
  cols.reserve(x.slots.size());
  for (const auto& slot : y.slots) {
    const auto id = source.row_id(query, slot.index);
    if (!id || source.row_index(query, id) != slot.index) return false;
    rows.push_back(id);
  }
  for (const auto& slot : x.slots) cols.push_back(columns[slot.index].id);
  if (stop.stop_requested()) return false;
  const bool same_rows = !dirty && rows == row_keys;
  const bool same_cols = !dirty && cols == column_keys;
  if (same_rows && same_cols) return true;

  std::vector<std::string> next;
  if (options.reuse_overlap && (same_rows || same_cols)) {
    const Reuse plan(same_cols ? row_keys : column_keys, same_cols ? rows : cols);
    std::vector<std::string> added;
    if (!read_block(same_cols ? plan.missing : rows, same_rows ? plan.missing : cols,
                    stop, added)) return false;
    // Move strings only after the whole incoming block has passed validation.
    next.reserve(rows.size() * cols.size());
    for (std::size_t r = 0; r < rows.size(); ++r) {
      for (std::size_t c = 0; c < cols.size(); ++c) {
        const auto [cached, index] = plan.mapping[same_cols ? r : c];
        const auto width = cached ? column_keys.size() : plan.missing.size();
        const auto offset = same_cols ? index * cols.size() + c : r * width + index;
        next.push_back(std::move((cached ? cells : added)[offset]));
      }
    }
  } else if (!read_block(rows, cols, stop, next)) return false;
  cells = std::move(next);
  row_keys = std::move(rows);
  column_keys = std::move(cols);
  dirty = false;
  return true;
}

} // namespace cgpui

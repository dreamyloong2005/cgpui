#pragma once

#include "cgpui/data_grid/source.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cgpui {

struct GridValue {
  std::string text;
  std::uint64_t revision = 0;
};

struct GridEdit {
  GridKey key{};
  GridValue before;
  std::string text;
};

enum class GridCommit { applied, conflict, rejected };

// Thread-safe overlay for a single immutable data set. The caller validates
// row existence and supplies its original text for cells at revision zero.
// Revisions belong to keys and increase even when undo restores the original.
// The history limit counts batches; zero disables undo without disabling edits.
class GridEdits {
 public:
  explicit GridEdits(std::span<const GridColumn> columns, std::size_t history_limit = 64);
  ~GridEdits();

  [[nodiscard]] GridValue value(GridKey key, std::string_view original) const;
  // On success, replace changed with the keys actually modified in input
  // order. A no-op preserves undo and redo. Failure leaves changed untouched.
  [[nodiscard]] GridCommit commit(std::span<const GridEdit> changes, std::vector<GridKey>& changed);
  [[nodiscard]] GridCommit undo(std::vector<GridKey>& changed);
  [[nodiscard]] GridCommit redo(std::vector<GridKey>& changed);

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui

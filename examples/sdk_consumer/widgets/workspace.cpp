#include "cgpui/data_grid/grid.hpp"
#include "cgpui/dates/picker.hpp"
#include "cgpui/dock/host.hpp"
#include "cgpui/dock/persistence.hpp"

#include <algorithm>
#include <array>
#include <iostream>

namespace {
using namespace cgpui;

class Ledger final : public GridDataSource {
 public:
  // Keep the old ordering available while the grid remaps its scroll anchor.
  GridQuery filter(DateRange range) {
    auto& rows = versions_.emplace_back();
    for (RowId id = 1; id <= days_.size(); ++id) {
      const auto day = days_[id - 1];
      if (range.first <= day && day <= range.last) rows.push_back(id);
    }
    return {.version = versions_.size() - 1};
  }
  std::vector<GridColumn> columns() const override { return {{1, "Posted"}}; }
  std::size_t row_count(const GridQuery& q) const override {
    return versions_.at(q.version).size();
  }
  RowId row_id(const GridQuery& q, std::size_t index) const override {
    return versions_.at(q.version).at(index);
  }
  std::optional<std::size_t> row_index(const GridQuery& q, RowId id) const override {
    const auto& rows = versions_.at(q.version);
    const auto found = std::ranges::find(rows, id);
    if (found == rows.end()) return {};
    return found - rows.begin();
  }
  GridBatch read(const GridRequest& request) override {
    GridBatch result{request.query.version, {}};
    for (const auto id : request.rows)
      result.cells.push_back(format_date(days_.at(id - 1), DateLocale::english));
    return result;
  }

 private:
  const std::array<CivilDate, 3> days_{{{2024, 2, 27}, {2024, 2, 28}, {2024, 2, 29}}};
  std::vector<std::vector<RowId>> versions_{{1, 2, 3}};
};
} // namespace

int main() {
  Ledger ledger;
  DataGrid grid(ledger);
  DateSelection filter(DateMode::range, {});
  DockSession session({{1, "Ledger"}, {2, "Filter"}});
  DockHost host(session);
  const auto layout = [&] {
    host.layout({{}, {900, 500}}, {}, workbench_theme({}));
    const auto panes = host.panes();
    return !panes.empty() && panes.front().active == 1 && grid.layout(panes.front().content);
  };
  if (!layout() || grid.row_count() != 3 || !grid.select({2, 0})) return 1;
  if (!session.move(2, {session.layout().group_of(1), DockEdge::right}) ||
      !layout() || host.panes().size() != 2) return 2;
  const auto split = encode_dock_layout(session.layout());

  if (!filter.choose({2024, 2, 28}) || filter.value() || filter.choose({2024, 2, 30}) ||
      filter.value() || grid.row_count() != 3) return 3;
  if (!filter.choose({2024, 2, 29}) || !filter.value()) return 4;
  DatePicker picker({.today = {2024, 2, 29}, .mode = DateMode::range, .initial = filter.value()});
  if (!picker.layout(host.panes().back().content) || !picker.value()) return 5;
  grid.set_query(ledger.filter(*picker.value()));
  if (!layout() || grid.row_count() != 2 || grid.cell_text({1, 0}) != picker.draft(1)) return 6;

  // Rejoin the panes, then restore the split without replacing either model.
  if (!session.move(2, {session.layout().group_of(1)}) || !session.select(1) ||
      !layout() || host.panes().size() != 1) return 7;
  const auto restored = decode_dock_layout(split);
  if (!restored || !session.restore(*restored) || !layout() || host.panes().size() != 2 ||
      !picker.layout(host.panes().back().content) || picker.value() != filter.value() ||
      !grid.active() || grid.active()->row != 1 || !grid.selection() ||
      grid.selection()->active != GridKey{3, 1} || grid.cell_text(*grid.active()) != "2024-02-29")
    return 8;
  std::cout << "sdk_workspace_consumer: committed filter, dock restore and ledger selection verified\n";
  return 0;
}

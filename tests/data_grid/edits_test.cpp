#include "cgpui/data_grid/edits.hpp"

#include <array>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <utility>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  const std::array columns{GridColumn{1, "Name"}, GridColumn{2, "City"},
                           GridColumn{.id = 3, .label = "ID", .read_only = true}};
  const GridKey a{7, 1}, b{8, 2}, c{9, 2};
  GridEdits store(columns, 2);
  std::vector<GridKey> changed;
  const auto update = [&](GridKey key, std::string text) {
    const std::array batch{GridEdit{key, store.value(key, ""), std::move(text)}};
    return store.commit(batch, changed);
  };
  const std::array paste{GridEdit{a, {"张三"}, "李四"}, GridEdit{b, {"成都"}, "昆明"},
                         GridEdit{c, {"原文"}, "原文"}};
  const std::vector<GridKey> both{a, b};
  CHECK(store.commit(paste, changed) == GridCommit::applied && changed == both);
  CHECK(store.value(a, "").text == "李四" && store.value(b, "").revision == 1);
  CHECK(store.value(c, "原文").revision == 0);
  CHECK(store.undo(changed) == GridCommit::applied && changed == both);
  CHECK(store.value(a, "").text == "张三" && store.value(b, "").text == "成都");
  CHECK(store.value(a, "").revision == 2);
  // A stale batch still conflicts after undo returns to exactly the same text.
  const std::array stale{GridEdit{c, {"原文"}, "未提交"}, paste[0]};
  CHECK(store.commit(stale, changed) == GridCommit::conflict && changed == both);
  CHECK(store.value(c, "原文").revision == 0);
  CHECK(store.commit({}, changed) == GridCommit::rejected);
  for (const auto bad : {GridKey{0, 1}, GridKey{9, 0}, GridKey{9, 42}, GridKey{9, 3}, c}) {
    const std::array invalid{stale[0], GridEdit{bad, {}, "bad"}};
    CHECK(store.commit(invalid, changed) == GridCommit::rejected && changed == both);
    CHECK(store.value(c, "原文").text == "原文");
  }
  CHECK(update(a, "张三") == GridCommit::applied && changed.empty());
  CHECK(store.redo(changed) == GridCommit::applied && changed == both);
  CHECK(store.value(a, "").text == "李四" && store.value(b, "").revision == 3);
  CHECK(update(a, "王五") == GridCommit::applied && changed == std::vector<GridKey>{a});
  CHECK(update(a, "赵六") == GridCommit::applied);
  CHECK(store.undo(changed) == GridCommit::applied && store.value(a, "").text == "王五");
  CHECK(store.undo(changed) == GridCommit::applied && store.value(a, "").text == "李四");
  CHECK(store.undo(changed) == GridCommit::rejected);
  CHECK(update(b, "大理") == GridCommit::applied);
  CHECK(store.redo(changed) == GridCommit::rejected);
  CHECK(store.value(a, "").revision == 7 && store.value(b, "").revision == 4);

  GridEdits no_history(columns, 0);
  CHECK(no_history.commit(paste, changed) == GridCommit::applied);
  CHECK(no_history.undo(changed) == GridCommit::rejected);
  CHECK(no_history.value(a, "").text == "李四");
  try {
    const std::array duplicate{columns[0], columns[0]};
    GridEdits invalid(duplicate);
    return 1;
  } catch (const std::invalid_argument&) {}

  // Two writers from one snapshot: exactly one wins and contributes a batch.
  GridEdits shared(columns);
  GridCommit left{}, right{};
  std::vector<GridKey> left_keys, right_keys;
  std::thread t([&] { left = shared.commit(paste, left_keys); });
  right = shared.commit(paste, right_keys);
  t.join();
  CHECK((left == GridCommit::applied && right == GridCommit::conflict) ||
        (right == GridCommit::applied && left == GridCommit::conflict));
  CHECK(shared.value(b, "").revision == 1);
  CHECK(shared.undo(changed) == GridCommit::applied && changed == both);
  CHECK(shared.undo(changed) == GridCommit::rejected);
  return 0;
}

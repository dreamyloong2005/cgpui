#include "../../examples/data_grid/generated.hpp"
#include "cgpui/data_grid/pages.hpp"

#include <array>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  lab::grid::Generated source(18);
  GridPages pages(4, 2);
  GridQuery q{.version = 7};
  const std::array<ColumnId, 2> cols{2, 1};
  const auto view = [&](std::initializer_list<RowId> rows) {
    return pages.read({q, rows, cols, {}}, source).cells;
  };
  const auto answer = [&](auto job) {
    return pages.complete(job->ticket, source.read({job->query, job->rows, job->columns, {}}));
  };

  CHECK(view({1, 4, 5}).size() == 6 && pages.pending() && !pages.lookup({1, 1}));
  auto first = pages.take();
  auto next = pages.take();
  CHECK(first && next && !pages.take() && first->rows.size() == 4);
  CHECK(answer(next) && pages.pending() && !answer(next));
  CHECK(view({1, 5})[3] == "REC-5" && !pages.lookup({1, 1}));
  // Leave and return to the same page before the old job completes.
  CHECK(view({5, 10})[1] == "REC-5" && first->stop.stop_requested());
  auto discarded = pages.take();
  CHECK(discarded && view({1, 6})[1] == "..." && discarded->stop.stop_requested());
  auto replacement = pages.take();
  CHECK(replacement && answer(replacement) && !answer(first) && !answer(discarded));
  CHECK(pages.lookup({1, 1}) == "REC-1" && !pages.lookup({2, 1}) && !pages.pending());
  CHECK(pages.cached_cells() == 16 && !pages.failed());
  CHECK(view({17, 18}).size() == 4);
  auto tail = pages.take();
  CHECK(tail && tail->rows.size() == 2 && answer(tail) && pages.cached_cells() == 12);
  CHECK(view({17, 18})[3] == "REC-18" && !pages.take());

  (void)view({9});
  auto previous_query = pages.take();
  q.descending = true; // Same version, different query, same visible key.
  CHECK(view({9})[1] == "..." && previous_query && previous_query->stop.stop_requested());
  auto current = pages.take();
  CHECK(current && !answer(previous_query) && answer(current) && view({9})[1] == "REC-9");
  (void)view({18});
  auto wrong = pages.take();
  CHECK(wrong && pages.complete(wrong->ticket, {8, std::vector<std::string>(8, "wrong")}));
  CHECK(pages.failed() && !pages.pending() && !pages.lookup({18, 1}));
  CHECK(view({18})[0] == "Read error" && !pages.take());
  pages.reset();
  (void)view({18});
  auto truncated = pages.take();
  CHECK(truncated && pages.complete(truncated->ticket, {7, {"short"}}) && pages.failed());
  CHECK(view({18, 18}).empty() && !pages.pending() && !pages.cached_cells());
  CHECK(view({1, 8, 18}).empty() && !pages.take()); // too many pinned pages
  (void)view({9});
  auto old_columns = pages.take();
  const std::array<RowId, 1> row{9};
  CHECK(pages.read({q, row, std::span(cols).last(1), {}}, source).cells.size() == 1);
  CHECK(old_columns && old_columns->stop.stop_requested() && !answer(old_columns));
  auto last = pages.take();
  std::stop_source cancelled;
  cancelled.request_stop();
  CHECK(pages.read({q, row, cols, cancelled.get_token()}, source).cells.empty());
  CHECK(last && last->stop.stop_requested() && !answer(last) && !pages.pending());
  return 0;
}

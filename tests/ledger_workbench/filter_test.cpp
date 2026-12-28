#include "fixture.hpp"

int main() {
  Files files;
  Fixture f(files);
  auto w = f.open();
  auto& dates = f.panels.picker;
  auto& scene = f.panels.ledger;
  auto& grid = scene.grid;
  const DateRange period{{2024, 2, 28}, {2024, 2, 29}};
  CHECK(f.settle(w) && grid.row_count() == 4096);
  const auto base = grid.query();
  const auto reads = scene.page_reads();
  key(w, 'F'); // standalone filter is not a second source of truth here
  click(w, dates.field_rect().value());
  CHECK(w.dispatch_platform_event(ImeComposition{.text = "nian"}));
  key(w, 13);
  CHECK(!dates.value() && dates.draft().empty());
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit,
                                                 .text = "2024年2月28日"}));
  key(w, 9);
  w.draw_frame();
  CHECK(w.dispatch_platform_event(TextInput{"2024-02-30"}));
  key(w, 13);
  CHECK(dates.error() == DateError::invalid && !dates.value());
  key(w, 27);
  click(w, dates.day_rect(period.first).value());
  w.dispatch_pointer_move(center(dates.day_rect(period.last).value()));
  w.draw_frame();
  CHECK(dates.anchor() == period.first && dates.preview() == period);
  CHECK(grid.query() == base && scene.page_reads() == reads && !scene.editing());

  // Retain an actual outstanding page. The event may already pump the new
  // query; the old token and ticket must be invalid regardless.
  grid.scroll_to(0, 32000);
  CHECK(grid.layout({{}, {760, 320}}));
  auto stale = scene.data.pages.take();
  CHECK(stale && !stale->stop.stop_requested());
  const auto day = center(dates.day_rect(period.last).value());
  w.dispatch_pointer_button(MouseButton::left, true, day);
  CHECK(stale->stop.stop_requested() && grid.row_count() == 16);
  CHECK(!scene.data.pages.complete(stale->ticket, {base.version, {"late"}}));
  w.dispatch_pointer_button(MouseButton::left, false, day);
  CHECK(f.settle(w) && dates.value() == period && grid.row_count() == 16);
  CHECK(!grid.selection() && grid.query().version == base.version + 1);
  CHECK(grid.cell_text({0, 0}) == "465" && grid.cell_text({15, 1}) == "Account 480");
  click(w, grid.cell_rect({9, 1}).value());
  key(w, 113);
  CHECK(scene.editing() && w.dispatch_platform_event(TextInput{"Draft only"}));
  click(w, dates.day_rect(period.last).value());
  CHECK(!scene.editing() && grid.query().version == base.version + 1);
  click(w, dates.day_rect(period.last).value());
  CHECK(f.settle(w) && grid.row_count() == 8 && grid.active() && grid.active()->row == 1);
  CHECK(grid.selection()->active == GridKey{474, 2} && grid.cell_text({1, 1}) == "Account 474");
  const auto same = grid.query();
  const auto loaded = scene.page_reads();
  click(w, dates.day_rect(period.last).value());
  click(w, dates.day_rect(period.last).value());
  CHECK(grid.query() == same && scene.page_reads() == loaded);
  key(w, 46);
  CHECK(f.settle(w) && !dates.value() && grid.row_count() == 4096 && grid.active()->row == 473);

  click(w, dates.field_rect(0).value());
  CHECK(w.dispatch_platform_event(TextInput{"2021-01-01"}));
  key(w, 9);
  w.draw_frame();
  CHECK(w.dispatch_platform_event(TextInput{"2021-12-31"}));
  key(w, 13);
  CHECK(f.settle(w) && grid.row_count() == 0 && !grid.selection() && scene.cached_cells() == 0);
  key(w, 46);
  CHECK(f.settle(w) && grid.row_count() == 4096);
}

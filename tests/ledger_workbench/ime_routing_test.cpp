#include "fixture.hpp"

int main() {
  Files files;
  Fixture f(files);
  auto w = f.open();
  auto& dates = f.panels.picker;
  auto& scene = f.panels.ledger;
  auto& grid = scene.grid;
  CHECK(f.settle(w));
  const auto preedit = ImeComposition{.text = "jiu"};
  const auto late_delete = ImeDeleteSurroundingText{.before_length = 1};
  const auto late_text = TextInput{.text = "9", .composed = true};
  const auto start_cell = [&] {
    click(w, grid.cell_rect({1, 1}).value());
    key(w, 113);
    return scene.editing();
  };

  // A replacement can arrive as delete-surrounding then composed text.
  // Neither operation belongs to the date field, even after plain input.
  CHECK(start_cell() && w.dispatch_platform_event(preedit));
  click(w, dates.field_rect().value());
  CHECK(!scene.editing() && w.dispatch_platform_event(TextInput{"20"}));
  CHECK(w.dispatch_platform_event(late_delete) && dates.draft() == "20");
  CHECK(w.dispatch_platform_event(late_text) && dates.draft() == "20");
  CHECK(w.dispatch_platform_event(ImeDeleteSurroundingText{.before_length = 1}) && dates.draft() == "2");
  CHECK(w.dispatch_platform_event(TextInput{.text = "0", .composed = true}) && dates.draft() == "20");

  // Reverse the direction. Retiring the date draft must not truncate
  // the new cell or absorb its next legitimate commit.
  CHECK(w.dispatch_platform_event(preedit) && start_cell());
  CHECK(w.dispatch_platform_event(TextInput{"Entry"}));
  CHECK(w.dispatch_platform_event(late_delete) && w.dispatch_platform_event(late_text));
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "!"}));
  key(w, 13);
  CHECK(f.settle(w) && grid.cell_text({1, 1}) == "Entry!");

  // A new preedit supersedes the retired one without a terminal event.
  CHECK(start_cell() && w.dispatch_platform_event(preedit));
  click(w, dates.field_rect(1).value());
  CHECK(!scene.editing() && w.dispatch_platform_event(preedit));
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "9"}));
  CHECK(dates.draft(1) == "9" && dates.draft() == "20");
  return 0;
}

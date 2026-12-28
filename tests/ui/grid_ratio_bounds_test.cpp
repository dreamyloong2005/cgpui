#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void fit(std::string mode, std::string area, std::string css, float in, float block) {
  const auto axis = "writing-mode:" + mode + ";";
  const auto item = parse_grid_placement(axis + "place-self:start;aspect-ratio:1;" + css).value();
  auto root = grid().grid_template(parse_grid_template(axis + "display:inline-grid;grid:" + area).value())
      .child(div().grid_placement(item)).build();
  const auto snapshot = grid_test::grid_node(root).layout_grid({});
  if (area.ends_with("min-content") && snapshot.columns.sizes.at(0) != in)
    throw std::runtime_error(mode + " min-content: " + snapshot.columns.resolved_css());
  const auto size = mode == "horizontal-tb" ? Size{in, block} : Size{block, in};
  grid_test::expect(root, 0, {{0, 0}, size});
}

// §9: sharing both axes cannot turn normal block alignment into
// stretch. The grandchildren contribute as direct items.
void shared(std::string mode, std::string align, float expected, bool subgrid) {
  const auto axis = "writing-mode:" + mode + ";";
  auto item = div().grid_placement(parse_grid_placement(axis +
      "aspect-ratio:1;min-inline-size:20px;align-self:" + align).value()).build();
  if (subgrid)
    item = grid().grid_template(parse_grid_template(axis + "grid:subgrid / subgrid").value())
               .grid_placement(parse_grid_placement(axis).value()).child(std::move(item)).build();
  auto root = grid().grid_template(parse_grid_template(axis + "display:inline-grid;grid:100px / auto").value())
      .child(std::move(item)).build();
  const auto layout = grid_test::grid_node(root).layout_grid({});
  if (layout.columns.sizes.at(0) != expected)
    throw std::runtime_error(mode + " " + align + (subgrid ? " projected " : " direct ") +
                             layout.columns.resolved_css());
}

// An inherited zero and a row not yet sized have different effects on calc().
void projected(std::string mode) {
  const auto h = mode == "horizontal-tb";
  const auto css = "writing-mode:" + mode + ";";
  const auto common = css + "grid-area:1/1;place-self:start;";
  auto nested = grid().grid_template(parse_grid_template(css + "grid:subgrid / subgrid").value())
      .grid_placement(parse_grid_placement(css).value())
      .child(div().grid_placement(parse_grid_placement(common +
          "inline-size:100%;aspect-ratio:" + (h ? "1/2" : "2/1")).value()))
      .child(div().grid_placement(parse_grid_placement(common +
          "block-size:calc(100% + 20px);aspect-ratio:1").value()));
  auto root = grid().grid_template(parse_grid_template(css + "display:inline-grid;grid:auto / auto").value())
      .child(std::move(nested)).build();
  const auto out = grid_test::grid_node(root).layout_grid({});
  if (out.columns.sizes.at(0) != 20 || out.rows.sizes.at(0) != 40)
    throw std::runtime_error(mode + " shared unknown row became a definite zero");
}

} // namespace

int main() {
  try {
    for (auto mode : {"horizontal-tb", "vertical-lr"}) {
      fit(mode, "auto / 10px", "min-inline-size:20px;min-block-size:40px", 40, 40);
      fit(mode, "10px / 0px", "min-block-size:20px", 20, 20);
      fit(mode, "10px / 0px", "block-size:100%", 10, 10);
      fit(mode, "10px / 0px", "block-size:50px", 50, 50);
      fit(mode, "10px / 0px", "block-size:50px;inline-size:0", 0, 50);
      fit(mode, "10px / 0px", "block-size:50px;justify-self:stretch", 0, 50);
      fit(mode, "auto / 10px", "min-inline-size:20px;max-block-size:10px", 20, 10);
      projected(mode);
      fit(mode, "80px / min-content", "align-self:stretch;min-inline-size:20px", 80, 80);
      for (bool project : {false, true}) {
        shared(mode, "normal", 20, project);
        shared(mode, "start", 20, project);
        shared(mode, "stretch", 100, project);
      }
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

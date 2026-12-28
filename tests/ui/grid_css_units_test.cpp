#include "cgpui/ui/grid_css.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace cgpui;

void tracks(std::string css, std::string expected, GridCssContext context) {
  const auto query = grid_css_value("grid-template-columns:" + css, "grid-template-columns", context, true);
  if (!query) throw std::runtime_error(query.error().message);
  if (*query != expected) throw std::runtime_error(*query + " != " + expected);
}

void logical_units() {
  const GridCssContext ctx{.viewport_width=800, .viewport_height=600,
                           .container_width=300, .container_height=80};
  tracks("10vi 10vb 10cqi 10cqb", "80px 60px 30px 8px", ctx);
  tracks("10vi 10vb 10cqi 10cqb;writing-mode:vertical-rl", "60px 80px 8px 30px", ctx);
  tracks("10vi;writing-mode:vertical-lr!important;writing-mode:initial", "60px", ctx);
  tracks("10vi;writing-mode:vertical-lr;writing-mode:initial!important", "80px", ctx);
  const GridCssRule path[]{{"writing-mode:vertical-lr", ctx},
                           {"grid-template-columns:repeat(2, 10vi);writing-mode:inherit", ctx}};
  if (grid_computed_value(path, "grid-template-columns").value() != "repeat(2, 60px)")
    throw std::runtime_error("viewport unit did not inherit the box's writing mode");
}

void viewports() {
  GridCssContext c{.viewport_width=800, .viewport_height=600};
  c.small_viewport = Size{640, 500};
  c.dynamic_viewport = Size{700, 540};
  tracks("10vw 10lvw 10svw 10dvw 10svmin 10dvmax", "80px 80px 64px 70px 50px 70px", c);
  tracks("10SVH 10lvB 10dvi 10svb;writing-mode:vertical-lr", "50px 80px 54px 64px", c);
  tracks("10cqw 10cqb", "64px 50px", c);
  c.query_height = 0;
  c.container_width = 300;
  tracks("10cqmin 10cqmax 10cqi 10cqb", "0px 30px 30px 0px", c);
  c.query_width = 500;
  c.inherited_writing_mode = GridWritingMode::vertical_rl;
  const auto item = parse_grid_placement("width:calc(10cqb + 10dvi);height:10svb", c).value();
  if (item.limits.width->pixels != 104 || item.limits.height->pixels != 64)
    throw std::runtime_error("inherited logical axis lost in placement");
  if (grid_css_value("column-gap:2DvI", "column-gap", c).value() != "2dvi" ||
      parse_grid_template("gap:20dv", c) || parse_grid_template("gap:20cqvw", c))
    throw std::runtime_error("invalid specified unit handling");
  c.query_height = std::numeric_limits<float>::quiet_NaN();
  if (parse_grid_template("gap:20cqh", c)) throw std::runtime_error("invalid query axis");
}

void fonts() {
  GridCssContext c{.em=20, .rem=10, .rex=4, .rch=6, .cap=15, .rcap=8, .lh=25, .rlh=13};
  tracks("2ic 2ric 1cap 1rcap 1rex 1rch 1lh 1rlh", "40px 20px 15px 8px 4px 6px 25px 13px", c);
  c.ic = 21;
  c.ric = 12;
  tracks("minmax(2ric, 4ic) fit-content(calc(3lh - 1rlh))", "minmax(24px, 84px) fit-content(62px)", c);
  const auto spec = parse_grid_template("grid:1lh / 2ic 3rch;gap:1rcap", c).value();
  if (spec.rows[0].value != 25 || spec.columns[0].value != 42 || spec.columns[1].value != 18 ||
      spec.row_gap != 8 || spec.column_gap != 8)
    throw std::runtime_error("typed tracks diverged from computed units");
  c.lh = -1;
  if (parse_grid_template("grid-auto-rows:1lh", c)) throw std::runtime_error("invalid font metric");
}
} // namespace

int main() {
  try {
    logical_units();
    viewports();
    fonts();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

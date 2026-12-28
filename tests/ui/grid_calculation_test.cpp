#include "grid_test_support.hpp"
#include "cgpui/ui/grid_zoom.hpp"

#include <iostream>

namespace {
using namespace cgpui;

static_assert(GridTrack::minmax(GridTrack::percent(25), GridTrack::fr(2)).lower == 25);

GridTemplate css(std::string_view text) {
  auto result = parse_grid_template(text);
  if (!result) throw std::runtime_error(result.error().message);
  return std::move(*result);
}

void check(const GridTemplate& spec, float width, std::string_view sizes, float gap = 0) {
  GridElement box(spec, {.base = {.preferred_size = {width, 100}}});
  const auto tracks = box.layout_grid({}).columns;
  const auto actual = tracks.resolved_css();
  if (actual != sizes || (gap && tracks.offsets[1] - tracks.sizes[0] != gap))
    throw std::runtime_error("unexpected tracks or gap: " + actual);
}

void comparison() {
  const auto spec = css("grid-template-columns:min(25%, 60px) max(10%, 30px) clamp(30px, 50%, 80px);"
                        "gap:clamp(5px, 5%, 12px)");
  check(spec, 80, "20px 30px 40px", 5);
  check(spec, 200, "50px 30px 80px", 10);
  check(spec, 400, "60px 40px 80px", 12);
  check(css(serialize_grid_css(spec)), 400, "60px 40px 80px", 12);
  check(zoom_grid_template(spec, 2).value(), 800, "120px 80px 160px", 24);
  check(spec, 80, "20px 30px 40px", 5);
  check(css("grid-template-columns:repeat(auto-fill,min(40px, 25%));gap:min(10%, 5px)"),
        200, "40px 40px 40px 40px", 5);
  check(css("grid-template-columns:minmax(min(50%, 40px),max(80px, 25%)) 1fr"), 50, "50px 0px");
  check(css("grid-template-columns:minmax(max(50%, 70px),min(60px, 25%))"), 100, "70px");
}

void resolution() {
  const auto declaration = "grid-template-columns:min(1em, 25%) clamp(0px, 10%, 2em)";
  if (grid_css_value(declaration, "grid-template-columns", {}, true).value() !=
      "min(16px, 25%) clamp(0px, 10%, 32px)")
    throw std::runtime_error("premature resolution of dependent percentages");
  const auto fit = css("grid-template-columns:fit-content(min(30%, 80px))");
  for (const auto w : {100.F, 400.F}) {
    auto node = div().grid_template(fit).size(w, 100)
        .child(div().min_w(0).child(div().w(150))).build();
    const auto used = grid_test::grid_node(node).layout_grid({}).columns;
    if (used.sizes.at(0) != (w == 100 ? 30.F : 80.F))
      throw std::runtime_error("fit-content comparison");
  }
  auto cyclic = div().grid_template(css("display:inline-grid;grid-template-columns:max(20px, 50%) 10px;"
                                        "column-gap:max(2px, 10%)"))
      .child(div().w(88)).build();
  const auto used = grid_test::grid_node(cyclic).layout_grid({}).columns;
  // Indefinite: auto + 10px and max(2px, 0). Used: a 100px basis.
  if (used.resolved_css() != "50px 10px" || used.offsets.at(1) != 60)
    throw std::runtime_error("cyclic resolution: " + used.resolved_css());
}

void serialization() {
  for (const std::string text : {"min(10%, 20%, 60px)", "max(70px, 20%)",
        "min(1% + 1px, 2% + 2px)", "calc(-10px + (2 * min(20%, 30px)))",
        "calc(100% - min(10%, 60px) - max(15px, 1%))", "calc(-1 * min(2px, 50%))"}) {
    const auto rule = "grid-template-columns:" + text;
    for (bool computed : {false, true}) {
      const auto value = grid_css_value(rule, "grid-template-columns", {}, computed).value();
      if (value != text || !parse_grid_template("grid-template-columns:" + value))
        throw std::runtime_error("calculation serialization: " + value);
    }
  }
  // CSS Values §10.10.1: partial simplification is required even if
  // an incomparable third operand keeps the function unresolved.
  for (bool computed : {false, true}) {
    const auto actual = grid_css_value("grid-template-columns:max(60px, 70px, 20%)",
                                       "grid-template-columns", {}, computed).value();
    if (actual != "max(70px, 20%)") throw std::runtime_error("partial maximum: " + actual);
  }
}

void arithmetic() {
  const auto from = css("grid-template-columns:calc(2 * min(20%, 30px) - 10px);"
                        "column-gap:max(5px, 10%)");
  const auto to = css("grid-template-columns:20px;column-gap:10px");
  check(from, 10, "0px");
  check(from, 100, "30px");
  check(from, 200, "50px");
  check(css(serialize_grid_css(from)), 200, "50px");
  check(interpolate_grid(from, to, 0.5F), 200, "35px");
  check(add_grid(from, to), 200, "70px");
  const auto a = css("grid-template-columns:10px 10px;gap:max(20px, 10%)");
  const auto b = css("grid-template-columns:10px 10px;gap:10px");
  check(interpolate_grid(a, b, 0.5F), 300, "10px 10px", 20);
  check(add_grid(a, b), 100, "20px 20px", 30);
  check(css("grid-template-columns:calc(100% - min(10%, 60px) - max(15px, 1%))"), 100, "75px");
  check(css("grid-template-columns:clamp(80px, 50%, 30px) min(20px, 5%, 3px)"), 100, "80px 3px");
  for (const auto invalid : {"min(1, 10%)", "max(10%, 2fr)", "clamp(10%, 4px)",
                             "calc(min(3px, 10%) * 5px)"})
    if (parse_grid_template(std::string("grid-template-columns:") + invalid))
      throw std::runtime_error("invalid math accepted");
}
} // namespace

int main() {
  try {
    comparison();
    resolution();
    serialization();
    arithmetic();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

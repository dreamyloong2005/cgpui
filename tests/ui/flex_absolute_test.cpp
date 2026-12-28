#include "cgpui/ui/element_builder_core.hpp"
#include "flex_absolute_cases.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;
using A = FlexAlign;
using F = FlexFlow;
using W = FlexWritingMode;

void expect(FlexStyle container, FlexItem item, Point expected, GridPlacement placement = {}) {
  auto root = into_element(div().css_flex(container).size(40, 30).p(3).border_1()
      .child(div().size(40, 30))
      .child(div().absolute().size(52, 10).flex_item(item).grid_placement(placement)));
  (void)root->layout({});
  const auto& flex = dynamic_cast<FlexElement&>(*root);
  const auto bounds = flex.children()[1]->layout_bounds().value();
  const Point relative{bounds.origin.x - 4, bounds.origin.y - 4};
  if (!(std::abs(relative.x - expected.x) < .001f && std::abs(relative.y - expected.y) < .001f &&
        bounds.size.width == 52 && bounds.size.height == 10)) {
    std::cerr << "expected (" << expected.x << ", " << expected.y << "), got ("
              << relative.x << ", " << relative.y << ")\n";
    throw std::runtime_error("absolute Flex static position");
  }
}

void baseline_fallback() {
  for (auto wrap : {FlexWrap::nowrap, FlexWrap::wrap_reverse}) {
    expect({.wrap=wrap}, {.align_self=A::baseline}, {0, 0});
    expect({.wrap=wrap}, {.align_self=A::last_baseline}, {0, 20});
    expect({.wrap=wrap, .align_items=A::last_baseline}, {}, {0, 20});
    expect({.direction=F::column, .wrap=wrap, .rtl=true}, {.align_self=A::baseline}, {-12, 0});
    expect({.direction=F::column, .wrap=wrap, .rtl=true}, {.align_self=A::last_baseline}, {0, 0});
  }
}

void static_center() {
  for (auto align : {A::space_around, A::space_evenly}) {
    expect({.justify_content=align}, {}, {-6, 0});
    expect({.direction=F::row_reverse, .justify_content=align}, {}, {-6, 0});
    expect({.direction=F::column, .justify_content=align}, {}, {0, 10});
  }
  expect({.direction=F::row_reverse, .justify_content=A::space_between}, {}, {-12, 0});
  expect({.justify_content=A::center, .safe_justify=true}, {}, {0, 0});
}

void containing_block() {
  for (bool local : {false, true}) {
    GridPlacement edges;
    edges.explicit_insets = {true, true, true, true};
    auto root = div().css_flex({}).relative().size(90, 40).p(3).border_1()
        .child(div().w(15))
        .child(div().size(20, 10).grid_placement({.relative_container=local})
            .child(div().absolute().grid_placement(edges))).build();
    (void)root->layout({});
    const auto& item = *dynamic_cast<FlexElement&>(*root).children()[1];
    const auto r = dynamic_cast<const StyledElement&>(item).children()[0]->layout_bounds().value();
    if (!(r.origin.x == (local ? 19 : 1) && r.origin.y == (local ? 4 : 1) &&
          r.size.width == (local ? 20 : 96) && r.size.height == (local ? 10 : 46)))
      throw std::runtime_error("absolute descendant must use nearest positioned padding box");
  }
}

void child_direction() {
  FlexStyle column{.direction=F::column, .rtl=true};
  expect(column, {.align_self=A::self_start}, {-12, 0});
  expect(column, {.align_self=A::self_start}, {0, 0}, {.rtl=false});
  expect(column, {.align_self=A::self_end}, {-12, 0}, {.rtl=false});
  expect({.writing_mode=W::vertical_rl}, {.align_self=A::self_start}, {0, 0},
         {.writing_mode=GridWritingMode::horizontal_tb});
  expect({.direction=F::column, .writing_mode=W::vertical_rl}, {.align_self=A::self_start},
         {-12, 20}, {.writing_mode=GridWritingMode::vertical_lr, .rtl=true});
}
} // namespace

int main() {
  try {
    baseline_fallback();
    static_center();
    child_direction();
    containing_block();
    absolute_cases::outer_alignment();
    absolute_cases::justify_self_static();
  } catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 1;
  }
}

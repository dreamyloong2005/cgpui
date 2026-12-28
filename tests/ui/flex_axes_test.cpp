#include "element_flex_axes_internal.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace cgpui::flex_detail;
using A = cgpui::FlexAlign;
using F = cgpui::FlexFlow;
using W = cgpui::FlexWritingMode;
using Wrap = cgpui::FlexWrap;

void check(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

void directions() {
  // Physical start edges from Writing Modes §6.4: inline LTR, inline RTL,
  // inline RTL with upright, block. Check the four flex directions and wrap.
  struct Mapping {
    W mode;
    char ltr, rtl, upright_rtl, block;
  };
  constexpr Mapping mappings[] = {
      {W::horizontal_tb, 'L', 'R', 'R', 'T'}, {W::vertical_rl, 'T', 'B', 'T', 'R'},
      {W::vertical_lr, 'T', 'B', 'T', 'L'}, {W::sideways_rl, 'T', 'B', 'B', 'R'},
      {W::sideways_lr, 'B', 'T', 'T', 'L'}};
  const auto verify = [](Axis axis, char start, bool flip) {
    check(axis.horizontal == (start == 'R' || start == 'L'), "physical axis");
    check(axis.reversed == ((start == 'R' || start == 'B') != flip), "physical reversal");
    check(axis.flow_reversed == flip, "logical reversal");
  };
  for (const auto& m : mappings) {
    for (const auto flow : {F::row, F::row_reverse, F::column, F::column_reverse}) {
      for (const auto wrap : {Wrap::nowrap, Wrap::wrap, Wrap::wrap_reverse}) {
        for (const bool rtl : {false, true}) {
          for (const bool upright : {false, true}) {
            const auto a = axes({.direction = flow, .wrap = wrap, .writing_mode = m.mode,
                                 .rtl = rtl, .upright = upright});
            const char line = !rtl ? m.ltr : upright ? m.upright_rtl : m.rtl;
            const bool row = flow == F::row || flow == F::row_reverse;
            verify(a.main, row ? line : m.block, flow == F::row_reverse || flow == F::column_reverse);
            verify(a.cross, row ? m.block : line, wrap == Wrap::wrap_reverse);
          }
        }
      }
    }
  }
}

void positional() {
  const auto a = axes({.direction = F::row_reverse, .wrap = Wrap::wrap_reverse, .rtl = true});
  const auto x = [&](A value) { return distribute(value, 30, 2, a.main, false).start; };
  check(x(A::flex_start) == 0 && x(A::flex_end) == 30, "flex-relative edges");
  check(x(A::start) == 30 && x(A::end) == 0, "logical edges");
  check(x(A::left) == 0 && x(A::right) == 30, "physical edges");
  check(offset(A::self_start, 30, a.cross, false, false) == 30 &&
        offset(A::self_end, 30, a.cross, false, true) == 30, "item-relative edges");

  // css/css-flexbox/flexbox-justify-content-wmvert-003.html and
  // justify-content-sideways-001.html: vertical line vs. physical left/right.
  for (const auto mode : {W::vertical_rl, W::vertical_lr}) {
    const auto axis = axes({.writing_mode = mode}).main;
    check(distribute(A::left, 50, 1, axis, false).start == 0 &&
          distribute(A::right, 50, 1, axis, false).start == 50, "vertical line-left");
  }
  const auto slr = axes({.direction = F::column, .writing_mode = W::sideways_lr});
  check(distribute(A::right, 100, 1, slr.main, false).start == 100, "sideways column right");
  check(distribute(A::left, 100, 1, slr.cross, false).start == 0, "sideways line-left bottom");
  const auto column = axes({.direction = F::column_reverse}).main;
  check(distribute(A::right, 40, 3, column, false).start == 40 &&
        distribute(A::left, 40, 3, column, false).start == 40, "column fallback to start");
}

void distribution() {
  const auto axis = axes({.direction = F::row_reverse}).main;
  const auto expect = [&](A align, float free, std::size_t n, float start, float between) {
    const auto d = distribute(align, free, n, axis, false);
    check(d.start == start && d.between == between, "distribution or implicit fallback");
  };
  expect(A::space_between, 60, 3, 0, 30);
  expect(A::space_between, 60, 1, 0, 0);
  expect(A::space_around, 60, 3, 10, 20);
  expect(A::space_evenly, 60, 3, 15, 15);
  expect(A::space_evenly, 60, 1, 30, 0);
  expect(A::space_around, 60, 1, 30, 0);
  expect(A::center, 60, 0, 0, 0);
  expect(A::center, -15, 2, -7.5F, 0);
  expect(A::flex_end, -15, 2, -15, 0);
  expect(A::center, std::numeric_limits<float>::infinity(), 2, 0, 0);
  for (auto align : {A::space_between, A::space_evenly, A::space_around})
    expect(align, -10, 2, 0, 0);

  // flexbox-safe-overflow-position-002..005: 100px item in 90px space.
  const auto wrapped = axes({.wrap = Wrap::wrap_reverse, .writing_mode = W::vertical_lr});
  for (const auto reversed : {axis, axes({.direction = F::column_reverse}).main,
                              wrapped.cross, axes({.wrap = Wrap::wrap_reverse}).cross})
    check(distribute(A::flex_start, -10, 1, reversed, true).start == -10, "safe reverse");
  check(offset(A::center, -10, wrapped.main, true, false) == 0, "safe center");
  check(offset(A::center, 10, wrapped.main, true, false) == 5, "safe without overflow");

  const auto normal = axes({}).cross;
  for (auto cross : {normal, wrapped.cross}) {
    for (float room : {40.f, -10.f}) {
      const float start = cross.flow_reversed ? room : 0;
      const float end = room < 0 ? start : room - start;
      check(distribute(A::baseline, room, 2, cross, false).start == start, "first baseline fallback");
      check(distribute(A::last_baseline, room, 2, cross, false).start == end, "last baseline fallback");
    }
  }
  for (float total : {45.f, 97.f, 152.f}) {
    auto line = axes({}).main;
    check(distribute(A::right, 30 - total, 1, line, false).start == 30 - total, "unsafe right");
    check(distribute(A::right, 30 - total, 1, line, true).start == 0, "safe right");
  }
}
} // namespace

int main() {
  try {
    directions();
    positional();
    distribution();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

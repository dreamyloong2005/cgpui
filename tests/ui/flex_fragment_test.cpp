#include "cgpui/ui/flex_fragment.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "flex_fragment_overflow.hpp"
#include "flex_fragment_anonymous.hpp"
#include "flex_fragment_breaks.hpp"
#include "flex_fragment_slot_cases.hpp"
#include "flex_fragment_parallel.hpp"
#include "flex_fragment_parallel_axes.hpp"
#include "flex_fragment_nested.hpp"
#include "flex_fragment_reorder.hpp"

#include <array>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;
void check(bool result, const char* message) { if (!result) throw std::runtime_error(message); }

void pages() {
  FlexElement root(FlexStyle{.direction=FlexFlow::column_reverse});
  check(!flex_fragments(root, 100, 100), "layout required");
  root.set_box_style(Style{.preferred_size={250, 245}});
  (void)root.layout({});
  root.offset_layout({2, 5});
  auto a = flex_fragments(root, 100, 45).value();
  check(a.size() == 3 && a[0].remaining == 200 && a[1].clip.origin.y == 50 &&
        a[2].clip.size.height == 100 && a[2].remaining == 0, "page continuation");
  std::array points{FlexBreakpoint{30, 5, FlexBreak::force}, FlexBreakpoint{80, 0, FlexBreak::avoid},
                    FlexBreakpoint{120, 10}};
  auto b = flex_fragments(root, 100, 100, points).value();
  check(b.size() == 4 && b[0].forced_after && b[0].clip.size.height == 30 && b[1].block_offset == 35 &&
        b[1].clip.size.height == 85 && b[2].block_offset == 130, "forced break and gutter");
  check(!flex_fragments(root, 0, 0) && !flex_fragments(root, 50, 51), "invalid page extent");
  points[1].offset = 33;
  check(!flex_fragments(root, 100, 100, points), "overlapping breaks");
  root.set_css_style({.writing_mode=FlexWritingMode::vertical_rl});
  (void)root.layout({});
  auto c = flex_fragments(root, 100, 0).value();
  check(c.size() == 4 && c[0].clip.size.width == 0 && c[1].clip.origin.x == 150 &&
        c.back().clip.origin.x == 0 && c.back().clip.size.width == 50, "right-to-left columns");
}
} // namespace

int main() {
  try {
    pages();
    flex_fragment_checks::mixed_alignment();
    flex_fragment_checks::slot_cases();
    flex_fragment_checks::parallel();
    flex_fragment_checks::parallel_axes();
    flex_fragment_checks::nested();
    flex_fragment_checks::nested_flow();
    flex_fragment_checks::reorder();
    flex_fragment_checks::overflow(false);
    flex_fragment_checks::overflow(true);
    flex_fragment_checks::anonymous();
    flex_fragment_checks::last_break(false);
    flex_fragment_checks::last_break(true);
  } catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 1;
  }
}

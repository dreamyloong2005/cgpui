#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
int failures = 0;
int recipient = 0;

struct Swatch final : StyledElement {
  explicit Swatch(Style style, int id) : StyledElement(style) {
    assign_id({static_cast<std::uint64_t>(id)});
    set_position(style.position);
  }
  EventResult handle_event(const PlatformEvent&, const ElementEventContext&) override {
    recipient = static_cast<int>(id().value);
    return EventResult::consumed_event();
  }
};

auto tile(int id, int z, bool absolute = true) {
  Style s;
  s.preferred_size = {30, 30};
  s.position = absolute ? Position::absolute : Position::relative;
  s.background_color = id == 1 ? rgb(0, 255, 0) : rgb(255, 0, 0);
  s.z_index = z;
  return std::make_unique<Swatch>(s, id);
}

void verify(const char* label, Element& root, int top) {
  (void)root.layout({});
  PaintList list;
  root.paint(list);
  const auto seen = root.hit_test({5, 5}).value;
  recipient = 0;
  (void)root.handle_event({}, {});
  const auto paint = list.commands();
  const int last = paint.size() != 2 ? -1 : paint.back().solid_rect.color.g == 1 ? 1 : 2;
  if (last != top || seen != top || recipient != top) {
    std::cerr << label << ": paint/hit/event " << last << '/' << seen << '/' << recipient
              << ", expected " << top << '\n';
    ++failures;
  }
}

void boxes() {
  // Grid §6.5 and CSS 2 Appendix E: relative with z-index:auto does not
  // isolate. An explicit zero creates a real stacking context.
  for (bool isolate : {false, true}) {
    auto box = div().relative().size(30, 30);
    if (isolate) box = std::move(box).z_index(0);
    auto root = div().css_grid().size(30, 30)
        .child(std::move(box).child(div().child(tile(1, 3))))
        .child(tile(2, 1)).build();
    verify(isolate ? "explicit zero" : "relative auto", *root, isolate ? 2 : 1);
  }
}

void nested() {
  for (bool isolate : {false, true}) {
    auto inner = div().css_grid().size(30, 30);
    if (isolate) inner = std::move(inner).z_index(0);
    auto root = div().css_grid().size(30, 30)
        .child(std::move(inner).child(tile(1, 3, false))).child(tile(2, 1)).build();
    verify(isolate ? "isolated grid" : "nested grid", *root, isolate ? 2 : 1);
  }
}

void outer() {
  auto root = div().size(30, 30).child(div().css_grid().size(30, 30)
      .child(tile(1, 3, false))).child(tile(2, 1)).build();
  verify("outer block", *root, 1);
}

void dynamic() {
  auto mid = div().relative().size(30, 30).child(tile(1, 3)).build();
  auto& subject = *mid;
  auto root = div().css_grid().size(30, 30).child(std::move(mid)).child(tile(2, 1)).build();
  for (auto value : {"auto", "0", "2", "-1", "auto"}) {
    auto p = parse_grid_placement(std::string("z-index:") + value).value();
    p.relative_container = p.stack_level_zero = true;
    subject.set_grid_placement(p);
    verify(value, *root, !p.z_index || *p.z_index > 1 ? 1 : 2);
  }
}

void ties() {
  // A promoted item keeps the outer item's order, not its own.
  for (int order : {-1, 1}) {
    auto a = tile(1, 2, false);
    a->set_grid_placement({.order = -order});
    auto root = div().css_grid().size(30, 30)
        .child(div().css_grid().grid_order(order).size(30, 30).child(std::move(a)))
        .child(tile(2, 2)).build();
    verify("order tie", *root, order > 0 ? 1 : 2);
  }
}
} // namespace

int main() {
  boxes();
  nested();
  outer();
  dynamic();
  ties();
  return failures != 0;
}

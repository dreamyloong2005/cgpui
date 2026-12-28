#pragma once

#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/grid_content.hpp"

#include <stdexcept>

namespace flex_content_cases {

inline void text_joins() {
  using namespace cgpui;
  const auto expect = [](const FlexElement& root, std::string_view value) {
    if (root.children().size() != 1) throw std::runtime_error("unexpected anonymous item count");
    const auto text = dynamic_cast<const LabelElement&>(*root.children()[0]).text();
    if (text != value) throw std::runtime_error("joined text expected [" + std::string(value) +
                                                "], saw [" + std::string(text) + "]");
  };
  const auto pre = GridWhiteSpace::pre;
  FlexElement tail(FlexStyle{});
  tail.append_text("A", pre);
  tail.append_child(div().size(2, 2).build());
  tail.append_text("  ", pre);
  (void)tail.remove_child(1);
  expect(tail, "A  ");
  tail.append_text("B", pre);
  expect(tail, "A  B");

  for (auto mode : {GridWhiteSpace::normal, pre}) for (auto first : {1, 2, 3}) {
    FlexElement root(FlexStyle{});
    root.append_text("A", mode);
    root.append_child(div().size(2, 2).build());
    root.append_text("  ", mode);
    root.append_child(div().size(3, 3).build());
    root.append_text("\n", mode);
    root.append_text(" ", mode);
    root.append_child(div().size(4, 4).build());
    root.append_text("B", mode);
    if (root.children().size() != 5) throw std::runtime_error("whitespace created a flex item");
    (void)root.remove_child(first);
    (void)root.remove_child(1);
    (void)root.remove_child(1);
    expect(root, mode == pre ? "A  \n B" : "A B");
  }
  FlexElement head(FlexStyle{});
  head.append_text("  ", pre);
  head.append_child(div().size(1, 1).build());
  head.append_text("A", pre);
  (void)head.remove_child(0);
  expect(head, "  A");
  FlexElement moved(FlexStyle{});
  moved.append_text(" ", pre);
  moved.append_child(head.remove_child(0));
  expect(moved, "   A");
  moved.append_child(tail.remove_child(0));
  expect(moved, "   AA  B");
  moved.append_child(div().size(1, 1).build());
  moved.append_text("   ", pre);
  (void)moved.remove_child(0);
  (void)moved.remove_child(0);
  if (!moved.children().empty()) throw std::runtime_error("orphan space acquired an item");
  moved.append_text("C", pre);
  expect(moved, "   C");
}

} // namespace flex_content_cases

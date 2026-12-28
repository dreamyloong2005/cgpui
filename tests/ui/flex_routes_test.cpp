#include "flex_routes_runtime.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using flex_routes::button_node;

void ordered_tree() {
  int invoked = 0;
  auto root = std::make_unique<FlexElement>(FlexStyle{});
  auto& row = *root;
  row.append_child(button_node("A", 1, invoked));
  row.append_child(button_node("B", -1, invoked));
  auto nested = std::make_unique<FlexElement>(FlexStyle{});
  auto& sub = *nested;
  auto disabled = button_node("C", 0, invoked);
  disabled->set_enabled(false);
  sub.append_child(std::move(disabled));
  row.append_child(std::move(nested));
  ElementTree tree;
  auto root_id = tree.set_root(std::move(root));
  (void)tree.layout_root({});
  auto id = [&](auto i) { return row.children()[i]->id(); };
  const auto a = id(0), b = id(1), group = id(2), c = sub.children()[0]->id();
  if (!a.value || !b.value || !c.value || a == b || a == root_id || tree.parent(c) != group ||
      tree.get(c) != sub.children()[0].get() || tree.get(a) != row.children()[0].get())
    throw std::runtime_error("owned CSS Flex items must have distinct, resolvable route IDs");
  if (tree.preorder_ids() != std::vector{root_id, a, b, group, c} ||
      tree.enabled_preorder_ids() != std::vector{root_id, a, b, group})
    throw std::runtime_error("visual order must not affect source order or disabled filtering");
  auto ax = tree.accessibility_snapshot({.focused_element_id=b});
  if (ax.nodes.size() != 5 || ax.nodes[0].children != std::vector{a, b, group} ||
      ax.nodes[1].role != AccessibilityRole::button || ax.nodes[1].name != "A" ||
      ax.nodes[2].name != "B" || !ax.nodes[2].focused || ax.nodes[4].enabled ||
      ax.nodes[4].parent_element_id != group || !ax.nodes[1].bounds || !ax.nodes[2].bounds ||
      ax.nodes[1].bounds->origin.x != 40 || ax.nodes[2].bounds->origin.x != 0 ||
      tree.hit_test_root({5, 5}) != b)
    throw std::runtime_error("AX must follow source order with visual bounds and focus");
  row.children()[0]->set_flex_item({.order=-3});
  (void)tree.layout_root({});
  if (id(0) != a || id(1) != b || tree.hit_test_root({5, 5}) != a)
    throw std::runtime_error("style-only reordering must preserve route IDs");
  row.children()[2]->set_flex_item({.collapsed=true});
  (void)tree.layout_root({});
  if (tree.get(group) || tree.get(c) || tree.accessibility_snapshot().nodes.size() != 3)
    throw std::runtime_error("collapsed subtree remains exposed");
  row.remove_child(0).reset();
  if (tree.get(a) || tree.parent(a)) throw std::runtime_error("deleted Flex child still resolves");
  (void)tree.layout_root({});
  if (id(0) != b || tree.get(b) != row.children()[0].get())
    throw std::runtime_error("survivor lost identity when sibling removed");
  if (tree.reconcile_root(div().css_flex().child(div()).build()) != root_id || tree.get(b))
    throw std::runtime_error("stale Flex route after replacing the root");
}

void legacy() {
  ElementTree tree;
  auto id = tree.set_root(div().row().child(div().size(20, 10)).build());
  (void)tree.layout_root({});
  if (tree.preorder_ids() != std::vector{id} || tree.accessibility_snapshot().nodes.size() != 1)
    throw std::runtime_error("legacy row gained synthetic route IDs");
}

void keyed_wrappers() {
  auto panel = [](bool swap) {
    return div().css_flex().focusable()
        .child(div().key(swap ? "y" : "x").focusable().size(30, 20))
        .child(div().key(swap ? "x" : "y").focusable().size(30, 20)).build();
  };
  ElementTree tree;
  const auto host = tree.set_root(div().build());
  const auto row = tree.append_child(host, panel(false));
  (void)tree.layout_root({});
  const auto before = tree.preorder_ids();
  if (before.size() != 4 || !tree.get(before[2])->focusable() || tree.parent(before[2]) != row ||
      tree.hit_test_root({5, 5}) != before[2])
    throw std::runtime_error("route through outer wrapper while preserving its identity");
  if (tree.reconcile_child(host, 0, panel(true)) != row ||
      tree.preorder_ids() != std::vector{host, row, before[3], before[2]})
    throw std::runtime_error("reconciliation failed to preserve uniquely keyed owned items");
  (void)tree.layout_root({});
  if (tree.hit_test_root({5, 5}) != before[3])
    throw std::runtime_error("moved wrapped item no longer hit");
  (void)tree.reconcile_children(host, {});
  if (tree.get(row) || tree.get(before[2]) || tree.parent(before[3]))
    throw std::runtime_error("old owned child still routes after ancestor reconciliation");
}
} // namespace

int main() try {
  legacy();
  ordered_tree();
  keyed_wrappers();
  flex_routes::runtime_test(false);
  flex_routes::runtime_test(true);
} catch (const std::exception& exception) {
  std::cerr << exception.what() << '\n';
  return 1;
}

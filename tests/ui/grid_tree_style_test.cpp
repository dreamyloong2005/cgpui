#include "cgpui/ui/grid_tree_style.hpp"

#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/element_tree.hpp"

#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
using namespace cgpui;

AnyElement box() { return std::make_unique<StyledElement>(Style{}); }

void expect(const GridComputedStyle& handle, std::string_view prop, std::string_view expected) {
  auto result = handle.value(prop);
  if (!result || *result != expected)
    throw std::runtime_error("live " + std::string(prop) + ": " +
                             (result ? *result : result.error().message));
}

void live_inheritance() {
  ElementTree tree;
  const auto root = tree.set_root(box());
  const auto child = tree.append_child(root, box());
  const auto sibling = tree.append_child(root, box());
  tree.emplace_state<int>(child, 23);
  const GridComputedStyle rule(tree, child), other(tree, sibling);
  expect(rule, "grid-template", "none");
  if (!set_grid_style(tree, child, {"grid-template:inherit"}))
    throw std::runtime_error("could not set inherited rule");
  {
    std::string text = "direction:rtl;grid-template:1em / 2em";
    if (!set_grid_style(tree, root, {text, {.em = 8}}))
      throw std::runtime_error("could not set root rule");
  }
  expect(rule, "grid-template", "8px / 16px");
  expect(other, "grid-template", "none");
  expect(other, "direction", "rtl");
  if (tree.reconcile_child(root, 0, box()) != child ||
      !set_grid_style(tree, root, {"grid-template:10px / 12px"}) ||
      set_grid_style(tree, child, {"grid-template:!"}) ||
      rule.value("unknown") || !tree.state<int>(child) || *tree.state<int>(child) != 23)
    throw std::runtime_error("incorrect reconciliation, invalid write or unrelated state");
  expect(rule, "grid-template", "10px / 12px");
  expect(other, "direction", "ltr");
  if (!set_grid_style(tree, child, {})) throw std::runtime_error("could not clear rule");
  expect(rule, "grid-template", "none");
}

GridComputedStyle destroyed_tree() {
  ElementTree tree;
  return GridComputedStyle(tree, tree.set_root(box()));
}

void invalidation() {
  ElementTree tree;
  const auto root = tree.set_root(box());
  const auto parent = tree.append_child(root, box());
  const auto child = tree.append_child(parent, box());
  const GridComputedStyle parent_rule(tree, parent), held(tree, child);
  if (!set_grid_style(tree, child, {"grid-template:10px / 10px"}))
    throw std::runtime_error("could not attach declaration");
  expect(held, "grid-template", "10px / 10px");
  (void)tree.reconcile_children(parent, {});
  expect(held, "grid-template", "");
  expect(parent_rule, "grid-template", "none");
  if (set_grid_style(tree, child, {"direction:rtl"}))
    throw std::runtime_error("accepted style for removed node");
  expect(GridComputedStyle(tree, child), "grid-template", "");
  (void)tree.set_root(box());
  expect(parent_rule, "grid-template", "");
  expect(destroyed_tree(), "grid-template", "");
}

void reused_identifier() {
  ElementTree tree;
  const auto first = tree.set_root(box());
  const GridComputedStyle stale(tree, first);
  tree = ElementTree{};
  const auto second = tree.set_root(box());
  if (first != second) throw std::runtime_error("test requires recycled numeric handle");
  expect(GridComputedStyle(tree, second), "direction", "ltr");
  expect(stale, "direction", "");
}

} // namespace

int main() {
  try {
    live_inheritance();
    invalidation();
    reused_identifier();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

#include "grid_css_legacy_internal.hpp"
#include "grid_css_value_internal.hpp"

namespace cgpui {
namespace {

bool legacy_position(GridAlign value) {
  return value == GridAlign::center || value == GridAlign::left || value == GridAlign::right;
}

// Unlike inherit, the initial keyword legacy only takes a legacy position.
void default_items(GridTemplate& g, GridJustifyItems parent, bool inherit) {
  const bool legacy = parent.legacy && legacy_position(parent.alignment);
  g.justify_items = inherit || legacy ? parent.alignment : GridAlign::normal;
  g.unsafe_justify_items = inherit && !legacy && parent.unsafe;
  g.legacy_justify_items = legacy ? GridLegacy::position : GridLegacy::none;
}

std::string computed_text(GridJustifyItems items) {
  if (items.legacy && legacy_position(items.alignment))
    return "legacy " + grid_css::alignment_text(items.alignment, false, false);
  return grid_css::alignment_text(items.alignment, items.unsafe, false);
}

} // namespace

GridJustifyItems GridTemplate::computed_justify_items() const {
  const bool legacy = legacy_justify_items != GridLegacy::none && legacy_position(justify_items);
  return {justify_items, legacy, !legacy && unsafe_justify_items};
}

namespace grid_css {

GridTemplate initial_template(const GridCssContext& context) {
  auto grid = GridTemplate::css();
  default_items(grid, context.inherited_justify_items, false);
  return grid;
}

// Called after the align-items component, so "place-items:center legacy"
// cannot accidentally bind center to the justify-items keyword.
bool legacy_justify(Cursor& in, GridTemplate& g) {
  g.legacy_justify_items = GridLegacy::none;
  if (!in.wide.empty()) {
    if (!in.empty()) in.next(); // the initial-value validation token
    default_items(g, in.context.inherited_justify_items, equal(in.wide, "inherit"));
    return true;
  }
  const bool first = in.take("legacy");
  if (!first && (in.remaining().size() != 2 || !equal(in.remaining().back().text, "legacy"))) return false;
  if (first && in.empty()) {
    default_items(g, in.context.inherited_justify_items, false);
    g.legacy_justify_items = GridLegacy::bare;
    return true;
  }
  if (in.take("left")) g.justify_items = GridAlign::left;
  else if (in.take("right")) g.justify_items = GridAlign::right;
  else if (in.take("center")) g.justify_items = GridAlign::center;
  else in.fail("expected legacy left, right or center");
  if (!first && !in.take("legacy")) in.fail("expected legacy");
  g.unsafe_justify_items = false;
  g.legacy_justify_items = GridLegacy::position;
  return true;
}

std::string justify_items_text(const GridTemplate& g) {
  if (g.legacy_justify_items == GridLegacy::bare) return "legacy";
  return computed_text(g.computed_justify_items());
}

void resolve_legacy(Values& values, const GridCssContext& context, const Values* parent) {
  auto& item = values.fields[justify_items];
  if (item.assigned && item.wide.empty() && item.text != "legacy") return;
  // Explicit inherit from a rule in the path was already expanded by
  // inherit_values. At the root, use the host's computed value instead.
  const auto& inherited = parent ? parent->get(justify_items) : computed_text(context.inherited_justify_items);
  item.text = item.wide == "inherit" || inherited.starts_with("legacy ") ? inherited : "normal";
  item.assigned = true;
  item.wide.clear();
}

} // namespace grid_css
} // namespace cgpui

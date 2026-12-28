#include "grid_css_value_internal.hpp"
#include "grid_css_page_break_internal.hpp"
#include "grid_css_writing_mode_internal.hpp"

namespace cgpui {

void grid_css::inherit_values(Values& child, const Values& parent) {
  // One declaration block per element: there is no lower layer or origin.
  // Default each longhand *after* local shorthand expansion and precedence.
  for (std::size_t i = 0; i < field_count; ++i) {
    auto& current = child.fields[i];
    const bool inherited = i == text_direction || i == writing_mode || i == text_orientation ||
                           i == widows || i == orphans;
    const bool absent = !current.assigned || current.wide == "unset" ||
                        current.wide == "revert" || current.wide == "revert-layer";
    if (current.wide != "inherit" && !(inherited && absent)) continue;

    // Inherit the computed value, not the source tokens. In particular, em
    // lengths are resolved at the parent's font size, and the parent's
    // declaration priority does not participate in the child's cascade.
    const bool important = current.important;
    const auto order = current.order;
    current = parent.fields[i];
    if (!current.assigned) {
      current.text = parent.get(static_cast<Field>(i));
      current.assigned = true;
    }
    current.wide.clear();
    current.important = important;
    current.order = order;
    if (i == rows) {
      child.row_sizes = parent.row_sizes;
      child.row_lines = parent.row_lines;
      child.explicit_rows = parent.explicit_rows;
    } else if (i == columns) {
      child.explicit_columns = parent.explicit_columns;
    } else if (i == areas) {
      child.area_rows = parent.area_rows;
    }
  }
}

Result<std::string> grid_computed_value(std::span<const GridCssRule> root_to_leaf,
                                        std::string_view property) {
  const auto name = grid_css::lower(property);
  const auto fields = grid_css::longhands(grid_css::break_longhand(name));
  if (fields.empty() || root_to_leaf.empty() ||
      (fields.front() >= grid_css::lane_direction &&
       root_to_leaf.back().context.profile == GridCssProfile::grid))
    return std::unexpected(Error{ErrorCode::invalid_argument,
                                 "expected a Grid property and a nonempty style path"});
  std::optional<grid_css::Values> parent;
  for (const auto& rule : root_to_leaf) {
    auto context = rule.context;
    if (parent) {
      context.inherited_writing_mode = grid_css::writing_mode_keyword(parent->get(grid_css::writing_mode))
          .value_or(GridWritingMode::horizontal_tb);
      context.inherited_rtl = parent->get(grid_css::text_direction) == "rtl";
      const auto& orientation = parent->get(grid_css::text_orientation);
      context.inherited_text_orientation = orientation == "upright" ? GridTextOrientation::upright :
          orientation == "sideways" ? GridTextOrientation::sideways : GridTextOrientation::mixed;
    }
    auto child = grid_css::parse_values(rule.declarations, context, true, parent ? &*parent : nullptr);
    if (!child) return std::unexpected(std::move(child.error()));
    parent = std::move(*child);
  }
  return grid_css::page_break_value(name, grid_css::read(*parent, fields));
}

} // namespace cgpui

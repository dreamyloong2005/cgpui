#include "grid_css_value_internal.hpp"

#include <algorithm>

namespace cgpui::grid_css {
namespace {

std::string compose(const Values& v) {
  Fields sources;
  for (int i = 0; i < field_count; ++i) {
    if (v.fields[i].assigned) sources.push_back(static_cast<Field>(i));
  }
  std::stable_sort(sources.begin(), sources.end(), [&](Field a, Field b) {
    return v.fields[a].order < v.fields[b].order;
  });

  // CSSOM declaration-block serialization prefers the most encompassing
  // expressible shorthand. Never generate a shorthand that would reset
  // an omitted longhand, or lose a per-longhand !important priority.
  std::string text;
  std::array<bool, field_count> emitted{};
  const auto append = [&](std::string_view name, const Fields& fields, Field current) {
    if (std::ranges::find(fields, current) == fields.end()) return false;
    for (Field f : fields) if (emitted[f]) return false;
    if (crosses_logical_mapping(v, fields)) return false;
    const auto value = read(v, fields);
    if (value.empty()) return false;
    join(text, std::string(name) + ": " + value +
               (v.fields[current].important ? " !important;" : ";"));
    for (Field f : fields) emitted[f] = true;
    return true;
  };

  for (Field f : sources) {
    if (emitted[f]) continue;
    for (auto name : {"grid", "grid-lanes", "grid-template", "grid-area", "grid-row", "grid-column",
                      "gap", "place-items", "place-content", "place-self", "margin", "padding", "inset",
                      "margin-inline", "margin-block", "padding-inline", "padding-block",
                      "inset-inline", "inset-block", "overflow"}) {
      if (std::string_view(name) == "grid-lanes") {
        // The shorthand getter ignores the stacking axis. Never emit it
        // into cssText if that would erase an independent declaration.
        const auto other = v.get(lane_direction).starts_with("row") ? columns : rows;
        if (!v.fields[lane_direction].assigned || v.get(other) != "none") continue;
      }
      if (append(name, longhands(name), f)) break;
    }
    if (!emitted[f]) append(field_name(f), {f}, f);
  }
  return text;
}

} // namespace
} // namespace cgpui::grid_css

namespace cgpui {

Result<std::string> grid_css_text(std::string_view source, GridCssContext context) {
  const auto values = grid_css::parse_values(source, context, false);
  if (!values) return std::unexpected(std::move(values.error()));
  return grid_css::compose(*values);
}

} // namespace cgpui

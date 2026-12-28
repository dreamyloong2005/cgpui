#include "grid_css_value_internal.hpp"
#include "grid_css_page_break_internal.hpp"

namespace cgpui::grid_css {
std::string read(const Values& v, const Fields& fields) {
  const auto first = fields.front();
  if (!v.computed) {
    for (Field f : fields) {
      if (!v.fields[f].assigned || v.fields[f].important != v.fields[first].important ||
          v.fields[f].wide != v.fields[first].wide) return {};
    }
    if (!v.fields[first].wide.empty()) return v.fields[first].wide;
  }
  if (fields.size() == 1) return v.get(first);
  if (first == lane_direction) return lanes_text(v);
  if (first == rows) return template_text(v, fields.size() == 6);
  if (first == margin_top || first == inset_top || first == padding_top) return edges_text(v, fields);
  if (first >= row_gap) {
    const auto& a = v.get(first);
    const auto& b = v.get(fields.back());
    // Align §5.2: place-content copies a baseline as start, not baseline.
    if (first == align_content && a.ends_with("baseline") && b == "start") return a;
    return a == b ? a : a + " " + b;
  }
  return placement_text(v, fields);
}

std::string lower(std::string_view input) {
  std::string out(input);
  for (char& c : out) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
  return out;
}

void join(std::string& text, const std::string& word) {
  if (word.empty()) return;
  if (!text.empty()) text += " ";
  text += word;
}

void Values::set(Field field, const Cursor& in, std::string text, bool bare) {
  fields[field] = {std::move(text), true, in.important, bare, lower(in.wide), in.order};
}

void value_property(std::string_view name, Cursor& in, Values& out) {
  const auto fields = longhands(name);
  if (fields.empty()) in.fail("unknown Grid declaration");
  if (fields.front() >= lane_direction) {
    GridTemplate grid;
    return lane_property(name, in, grid, &out);
  }
  if (fields.front() > column_gap) return related_values(name, in, out, fields);
  if (fields.front() >= row_start && fields.front() <= column_end) {
    placement_values(name, in, out, fields);
    return;
  }
  // Validate against the same typed grammar as layout, then serialize
  // using the input units rather than reconstructing them from pixels.
  auto source = in;
  Container container{GridTemplate::css()};
  container_property(name, in, container);
  in.finish();
  if (fields.front() >= row_gap) {
    auto gap = [&] {
      return source.take("normal") ? std::string("normal") : value_size(source, out.computed);
    };
    auto first = gap();
    out.set(fields.front(), in, first);
    if (fields.size() == 2) out.set(column_gap, in, source.empty() ? first : gap());
  } else {
    template_values(name, source, out, container.grid);
    if (out.computed && in.context.profile != GridCssProfile::grid) {
      if (intrinsic_repeat(container.grid.row_repeats)) out.fields[rows].intrinsic_repeat = true;
      if (intrinsic_repeat(container.grid.column_repeats)) out.fields[columns].intrinsic_repeat = true;
    }
  }
  source.finish();
}

} // namespace cgpui::grid_css

namespace cgpui {

Result<std::string> grid_css_value(std::string_view source, std::string_view property,
                                   GridCssContext context, bool computed) {
  const auto name = grid_css::lower(property);
  const auto fields = grid_css::longhands(grid_css::break_longhand(name));
  if (fields.empty() || (fields.front() >= grid_css::lane_direction &&
                         context.profile == GridCssProfile::grid))
    return std::unexpected(Error{ErrorCode::invalid_argument, "unknown Grid property"});
  auto values = grid_css::parse_values(source, context, computed);
  if (!values) return std::unexpected(std::move(values.error()));
  return grid_css::page_break_value(name, grid_css::read(*values, fields));
}

} // namespace cgpui

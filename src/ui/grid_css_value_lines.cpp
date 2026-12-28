#include "grid_css_value_internal.hpp"

namespace cgpui::grid_css {
namespace {

std::string specified_line(const Line& line, const Cursor& in, bool computed) {
  std::string value;
  if (line.span) value = "span";
  if (!computed && !line.expression.empty()) {
    Cursor math(line.expression, line.expression.back().offset, in.context);
    join(value, math_text(math));
  } else if (line.number && !(line.span && line.number == 1 && !line.name.empty())) {
    join(value, std::to_string(line.number));
  }
  if (!line.name.empty()) join(value, escape(line.name));
  return value.empty() ? "auto" : value;
}

} // namespace

void placement_values(std::string_view name, Cursor& in, Values& out, const Fields& fields) {
  Item item;
  item_property(name, in, item);
  const Line* lines[] = {&item.row_start, &item.column_start, &item.row_end, &item.column_end};
  for (auto f : fields) {
    const auto& line = *lines[f - row_start];
    out.set(f, in, specified_line(line, in, out.computed),
            !line.name.empty() && !line.number && !line.span);
  }
}

std::string placement_text(const Values& values, const Fields& fields) {
  // A trailing line may be omitted only if it can be reconstructed
  // from the corresponding start line under the shorthand's defaulting.
  std::size_t n = fields.size();
  while (n > 1) {
    const Field target = fields[n - 1];
    const Field parent = n == 4 ? column_start : fields.front();
    if (values.fields[parent].bare_name ? values.get(target) != values.get(parent)
                                        : values.get(target) != "auto") break;
    --n;
  }
  std::string result = values.get(fields.front());
  for (std::size_t i = 1; i < n; ++i) result += " / " + values.get(fields[i]);
  return result;
}

} // namespace cgpui::grid_css

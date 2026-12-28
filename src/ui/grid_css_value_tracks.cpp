#include "grid_css_value_internal.hpp"
#include "grid_css_integer_internal.hpp"

namespace cgpui::grid_css {
namespace {

bool symbol(const Cursor& in, char c) {
  return in.at(Kind::symbol) && in.peek().text.front() == c;
}

std::string names_value(Cursor& in, bool subgrid) {
  if (!in.accept('[')) return {};
  std::string text;
  do {
    while (!in.accept(']')) join(text, escape(in.name()));
  } while (!subgrid && in.accept('['));
  return text.empty() && !subgrid ? "" : "[" + text + "]";
}

std::string repeat_value(Cursor& in, bool computed, bool subgrid) {
  in.next();
  std::string count;
  if (in.at(Kind::ident)) count = lower(in.next().text);
  else if (!computed && in.at(Kind::function)) count = math_text(in);
  else {
    const auto n = clamped_integer(in);
    count = std::to_string(n > 0 ? n : 1);
  }
  in.expect(',');
  std::string body;
  while (!in.accept(')')) {
    if (symbol(in, '[')) join(body, names_value(in, subgrid));
    else join(body, value_size(in, computed));
  }
  return "repeat(" + count + ", " + body + ")";
}

} // namespace

void resolve_repeat_profile(Values& values, GridCssProfile profile) {
  const auto& box = values.fields[display];
  if (box.assigned ? box.text.ends_with("grid-lanes") : profile == GridCssProfile::lanes) return;
  // In a non-lanes context the whole axis computes to none. Retain this
  // distinction through shorthand expansion and explicit inheritance.
  for (auto field : {rows, columns}) {
    auto& property = values.fields[field];
    if (!property.intrinsic_repeat) continue;
    property.text = "none";
    property.intrinsic_repeat = false;
    if (field == rows) {
      values.row_lines.clear();
      values.row_sizes.clear();
      values.explicit_rows = true;
    } else values.explicit_columns = true;
  }
}

std::string value_size(Cursor& in, bool computed) {
  if (computed) return size_text(track_size(in));
  if (in.at(Kind::function)) {
    const auto name = lower(in.peek().text);
    if (name != "fit-content" && name != "minmax") return math_text(in);
    in.next();
    auto value = name + "(" + value_size(in, false);
    if (in.accept(',')) value += ", " + value_size(in, false);
    in.expect(')');
    return value + ")";
  }
  const auto& t = in.next();
  if (t.kind == Kind::ident) return lower(t.text);
  if (t.kind == Kind::dimension) return number(t.value) + lower(t.text);
  if (t.kind == Kind::percent) return number(t.value) + "%";
  return "0px";
}

void axis_value(Cursor& in, Values& out, Field field, bool with_areas) {
  if (field == rows) {
    out.row_sizes.clear();
    out.row_lines.clear();
  }
  std::string text;
  const bool subgrid = in.take("subgrid");
  bool explicit_list = !subgrid;
  if (subgrid) text = "subgrid";
  if (!subgrid && in.take("none")) text = "none";
  else if (subgrid) {
    while (!in.empty() && !symbol(in, '/')) {
      if (symbol(in, '[')) join(text, names_value(in, true));
      else join(text, repeat_value(in, out.computed, true));
    }
  } else {
    for (;;) {
      auto line = names_value(in, false);
      join(text, line);
      if (field == rows) out.row_lines.push_back(std::move(line));
      if (in.empty() || symbol(in, '/')) break;
      if (with_areas) in.next();
      std::string size;
      if (with_areas && (in.empty() || in.at(Kind::string) || in.at(Kind::symbol))) {
        size = "auto";
      } else if (in.at(Kind::function) && equal(in.peek().text, "repeat")) {
        explicit_list = false;
        size = repeat_value(in, out.computed, false);
      } else {
        size = value_size(in, out.computed);
      }
      join(text, size);
      if (field == rows) out.row_sizes.push_back(std::move(size));
    }
  }
  if (field == rows) out.explicit_rows = explicit_list;
  if (field == columns) out.explicit_columns = explicit_list;
  out.set(field, in, text.empty() ? "auto" : std::move(text));
}

} // namespace cgpui::grid_css

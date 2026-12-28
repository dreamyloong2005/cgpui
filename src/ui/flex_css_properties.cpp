#include "flex_css_internal.hpp"

namespace cgpui::flex_css {
namespace {

std::string keyword(Cursor& in, std::initializer_list<std::string_view> allowed) {
  for (auto name : allowed)
    if (in.take(name)) return std::string(name);
  in.fail("invalid keyword");
}

std::string display_value(Cursor& in) {
  if (in.take("-webkit-box")) return "-webkit-box";
  if (in.take("-webkit-inline-box")) return "-webkit-inline-box";
  if (in.take("-webkit-flex")) return "flex";
  if (in.take("-webkit-inline-flex")) return "inline-flex";
  if (in.is("inline") || in.is("block")) {
    const auto outer = lower(in.next().text);
    if (!in.take("flex")) return outer;
    return outer == "inline" ? "inline-flex" : "flex";
  }
  if (in.take("flex")) {
    if (in.take("inline")) return "inline-flex";
    in.take("block");
    return "flex";
  }
  return keyword(in, {"inline-flex", "none", "contents", "grid", "inline-grid", "inline-block",
                      "flow-root", "table", "inline-table", "table-row", "table-row-group",
                      "table-header-group", "table-footer-group", "table-cell", "table-column",
                      "table-column-group", "table-caption"});
}

std::string other(Field f, Cursor& in, bool computed) {
  switch (f) {
    case display: return display_value(in);
    case position: return keyword(in, {"relative", "absolute", "static", "fixed", "sticky"});
    case floating: return keyword(in, {"none", "left", "right", "inline-start", "inline-end"});
    case min_width:
    case min_height:
      if (in.at(Kind::ident))
        return keyword(in, {"auto", "min-content", "max-content", "fit-content", "stretch"});
      return length_text(in, computed);
    case box_sizing: return keyword(in, {"border-box", "content-box"});
    case visibility: return keyword(in, {"visible", "collapse", "hidden"});
    case writing_mode: return keyword(in, {"vertical-rl", "vertical-lr", "horizontal-tb",
                                           "sideways-rl", "sideways-lr"});
    case bidi: return keyword(in, {"ltr", "rtl"});
    case text_orientation: return keyword(in, {"upright", "mixed", "sideways"});
    // CSS Overflow 3: this computes on the container but is not inherited
    // and a Flex formatting context has no inline line to ellipsize.
    case text_overflow: return keyword(in, {"clip", "ellipsis"});
    default: in.fail("unknown flex property");
  }
}

} // namespace

void property(std::string_view name, Cursor& in, Block& out) {
  const auto first = expand(name).front();
  if (first >= box_align) return legacy_property(first, in, out);
  if (first <= basis) return flexibility(name, in, out);
  if (first <= wrap) return flow(name, in, out);
  if (first == line_count) return lines(in, out);
  if (first == order) {
    auto source = in;
    const auto value = in.integer();
    return out.set(order, in, !out.computed && source.at(Kind::function) ?
        expression_text(source) : std::to_string(value));
  }
  if (first <= justify_content || first == justify_self) return alignment(name, in, out);
  if (first <= column_gap) {
    auto gap = [&] { return in.take("normal") ? "normal" : length_text(in, out.computed); };
    const auto value = gap();
    out.set(first, in, value);
    if (name == "gap") out.set(column_gap, in, in.empty() ? value : gap());
    return;
  }
  out.set(first, in, other(first, in, out.computed));
}

} // namespace cgpui::flex_css

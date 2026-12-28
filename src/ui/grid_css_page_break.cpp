#include "grid_css_page_break_internal.hpp"
#include "grid_css_internal.hpp"

namespace cgpui::grid_css {

// CSS Break §3.4: these are legacy one-longhand shorthands, not an
// alternative spelling of the full modern grammar.
std::string_view break_longhand(std::string_view name) {
  if (name == "page-break-before" || name == "page-break-after" || name == "page-break-inside")
    return name.substr(5);
  return name;
}

std::string expand_page_break(std::string_view name, Cursor& in) {
  if (in.take("auto")) return "auto";
  if (in.take("avoid")) return "avoid";
  if (name != "page-break-inside") {
    if (in.take("always")) return "page";
    if (in.take("left")) return "left";
    if (in.take("right")) return "right";
  }
  in.fail("expected a legacy page break value");
}

std::string page_break_value(std::string_view name, std::string value) {
  if (break_longhand(name) == name) return value;
  if (value == "page") return "always";
  if (value == "auto" || value == "avoid" || value == "left" || value == "right" ||
      value == "inherit" || value == "initial" || value == "unset" ||
      value == "revert" || value == "revert-layer") return value;
  return {};
}

} // namespace cgpui::grid_css

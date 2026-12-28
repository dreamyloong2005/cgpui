#include "grid_css_display_value_internal.hpp"
#include "grid_css_internal.hpp"

namespace cgpui::grid_css {
namespace {

// CSS Display §2: omit default components, preferring one legacy
// keyword when it expresses the same outer and inner display types.
std::string canonical(std::string_view outer, std::string_view inner, bool marker) {
  if (inner.empty()) inner = "flow";
  if (outer.empty()) outer = inner == "ruby" ? "inline" : "block";
  if (marker) {
    std::string out;
    if (outer != "block") out = std::string(outer) + " ";
    if (inner == "flow-root") out += "flow-root ";
    return out + "list-item";
  }
  if (inner == "flow") return std::string(outer);
  if (inner == "ruby") return outer == "inline" ? "ruby" : std::string(outer) + " ruby";
  if (outer == "block") return std::string(inner);
  if (outer == "inline")
    return inner == "flow-root" ? "inline-block" : "inline-" + std::string(inner);
  return std::string(outer) + " " + std::string(inner);
}

} // namespace

std::string parse_display_value(Cursor& in, DisplayUse use) {
  const bool item = use == DisplayUse::grid_item;
  // The existing item API handles both Grid and Grid Lanes. CSSOM only
  // accepts the latter when the host requests its draft profile.
  const bool lanes = item || in.context.profile != GridCssProfile::grid;
  if (in.take("none")) return "none";
  if (in.take("contents")) return "contents";
  if (in.take("inline-grid")) return item ? "grid" : "inline-grid";
  if (lanes && in.take("inline-grid-lanes")) return item ? "grid-lanes" : "inline-grid-lanes";
  if (in.take("inline-flex")) return item ? "flex" : "inline-flex";
  if (in.take("inline-table")) return item ? "table" : "inline-table";
  if (in.take("inline-block")) return item ? "block" : "inline-block";
  for (auto word : {"table-row-group", "table-header-group", "table-footer-group",
                    "table-row", "table-cell", "table-column-group", "table-column",
                    "table-caption", "ruby-base", "ruby-text", "ruby-base-container",
                    "ruby-text-container"}) {
    if (in.take(word)) return item ? "block" : word;
  }

  bool marker = false;
  std::string_view outer, inner;
  while (!in.empty()) {
    if (!marker && in.take("list-item")) {
      marker = true;
      continue;
    }
    if (outer.empty()) {
      if (in.take("block")) { outer = "block"; continue; }
      if (in.take("inline")) { outer = "inline"; continue; }
      if (in.take("run-in")) { outer = "run-in"; continue; }
    }
    if (!inner.empty()) in.fail("duplicate or invalid display keyword");
    for (auto word : {"flow", "flow-root", "table", "flex", "grid", "ruby"}) {
      if (in.take(word)) {
        inner = word;
        break;
      }
    }
    if (inner.empty() && lanes && in.take("grid-lanes")) inner = "grid-lanes";
    if (inner.empty()) in.fail("unsupported display keyword");
  }
  if (marker && !inner.empty() && inner != "flow" && inner != "flow-root")
    in.fail("list-item requires flow or flow-root");
  if (item) {
    // §2.7: preserve inner formatting except inline-block/run-in flow-root.
    if (inner == "flow-root" && (outer == "inline" || outer == "run-in")) inner = "flow";
    outer = "block";
  }
  return canonical(outer, inner, marker);
}

} // namespace cgpui::grid_css

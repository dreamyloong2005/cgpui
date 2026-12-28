#pragma once

#include "grid_wpt_assignments.hpp"

namespace grid_wpt {

inline std::string item_minimum(const Request& r) {
  std::vector<std::string_view> path;
  std::string_view rest = r.underlying;
  while (!rest.empty()) {
    const auto end = rest.find('\x1e');
    path.push_back(rest.substr(0, end));
    if (end == rest.npos) break;
    rest.remove_prefix(end + 1);
  }
  return checked(cgpui::grid_item_resolved_minimum(path, {r.css, r.context}, r.property));
}

// Independent input/output trace for the WPT CSSStyleDeclaration host. No
// expected values, comparison outcomes or fixture JavaScript enter CGPUI.
inline std::string cssom_trace(const Request& r, std::string (*longhands)(const Request&)) {
  using namespace cgpui;
  if (r.css.find_first_of(";\x1e") != std::string::npos)
    throw std::runtime_error("expected one CSS property assignment");
  const auto colon = r.css.find(':');
  if (colon == std::string::npos) throw std::runtime_error("missing property name");
  const auto setter = r.css.substr(0, colon);
  const auto valid = grid_css_value(r.css, setter, r.context);
  // All upstream helpers explicitly clear the property before assigning.
  if (valid && r.css.find('!') != std::string::npos)
    throw std::runtime_error("CSSOM assignments do not accept declaration priorities");
  if (!valid) {
    // 'property in getComputedStyle(target)' is independent of whether
    // this particular declaration is supported by the native parser.
    if (!grid_css_value("", r.property, r.context, true)) return "missing\x1e\x1e";
    return "0\x1e\x1e";
  }
  if (r.underlying == "longhands") return "1\x1e" + longhands(r) + "\x1e";
  const auto get = [&](const std::string& css) {
    if (r.underlying == "resolved") {
      auto query = r;
      query.kind = "resolved";
      return layout(query, css);
    }
    if (r.underlying != "computed" && r.underlying != "specified" && r.underlying != "invalid")
      throw std::runtime_error("unsupported CSSOM method");
    return style_read(r, css, r.underlying == "computed");
  };
  const auto first = get(r.css);
  const auto second = first.empty() ? std::string{} : get(r.property + ":" + first);
  return "1\x1e" + first + "\x1e" + second;
}

} // namespace grid_wpt

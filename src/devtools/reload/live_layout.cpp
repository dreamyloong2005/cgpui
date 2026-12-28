#include "live_layout_internal.hpp"
#include "json_cursor_internal.hpp"

#include <algorithm>

namespace cgpui::devtools::detail {
namespace {
LayoutOverride node(JsonCursor& in, const LayoutField& rule) {
  LayoutOverride value;
  in.object([&](const std::string& property) {
    if (property == "width" && rule.width) {
      const float width = in.number();
      if (!(width >= rule.width->minimum && width <= rule.width->maximum))
        in.fail("width outside allowed range: " + rule.key);
      value.width = width;
    } else if (property == "visible" && rule.visibility) {
      value.visible = in.boolean();
    } else if (property == "action" && !rule.actions.empty()) {
      value.action = in.string();
      if (value.action->empty() || std::ranges::find(rule.actions, *value.action) == rule.actions.end())
        in.fail("unregistered action for: " + rule.key);
    } else {
      in.fail("unregistered property for " + rule.key + ": " + property);
    }
  });
  if (value == LayoutOverride{}) in.fail("empty layout override: " + rule.key);
  return value;
}
} // namespace

void parse_live_layout(JsonCursor& in, const std::vector<LayoutField>& rules,
                       std::map<std::string, LayoutOverride>& layout) {
  if (rules.empty()) in.fail("layout not registered for this scene");
  in.object([&](const std::string& key) {
    const auto rule = std::ranges::find(rules, key, &LayoutField::key);
    if (key.empty() || rule == rules.end()) in.fail("unregistered layout key: " + key);
    if (std::ranges::count(rules, key, &LayoutField::key) != 1) in.fail("ambiguous layout key: " + key);
    layout.emplace(key, node(in, *rule));
  });
}

} // namespace cgpui::devtools::detail

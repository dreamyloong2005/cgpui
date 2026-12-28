#include "live_controls_internal.hpp"
#include "json_cursor_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::devtools::detail {
namespace {
ControlOverride child(JsonCursor& in, const ControlsField& rule) {
  ControlOverride value;
  bool typed = false;
  in.object([&](const std::string& field) {
    if (field == "key") {
      value.key = in.string();
      if (value.key.empty() || value.key == rule.key || std::ranges::count(rule.keys, value.key) != 1)
        in.fail("unregistered or ambiguous control key: " + value.key);
    } else if (field == "type") {
      const auto type = in.string();
      if (type != "slider" && type != "number") in.fail("unknown control type: " + type);
      value.number = type == "number";
      typed = true;
    } else in.fail("unknown control property: " + field);
  });
  if (value.key.empty() || !typed) in.fail("control key and type are required");
  return value;
}

void children(JsonCursor& in, const ControlsField& rule, std::vector<ControlOverride>& out) {
  in.expect('[');
  if (in.consume(']')) return;
  do {
    if (out.size() == 2) in.fail("too many controls");
    auto value = child(in, rule);
    if (!out.empty() && (out.front().key == value.key || out.front().number == value.number))
      in.fail("duplicate control key or type");
    out.push_back(std::move(value));
  } while (in.consume(','));
  in.expect(']');
}
} // namespace

ControlsOverride parse_live_controls(JsonCursor& in, const ControlsField& rule) {
  ControlsOverride value;
  bool typed = false, listed = false;
  in.object([&](const std::string& field) {
    if (field == "key") {
      value.key = in.string();
      if (value.key.empty() || value.key != rule.key) in.fail("unregistered container: " + value.key);
    } else if (field == "type") {
      const auto type = in.string();
      if (type != "row" && type != "column") in.fail("unknown container type: " + type);
      value.column = type == "column";
      typed = true;
    } else if (field == "gap") {
      value.gap = in.number();
    } else if (field == "children") {
      children(in, rule, value.children);
      listed = true;
    } else in.fail("unknown container property: " + field);
  });
  if (value.key.empty() || !typed || !listed) in.fail("container key, type and children are required");
  if (!(value.gap >= 0 && value.gap <= rule.maximum_gap)) in.fail("container gap outside allowed range");
  return value;
}

// Run after the complete document so field order cannot bypass a type check.
void validate_live_controls(JsonCursor& in, const ControlsField& rule, const ControlsOverride& controls,
                            const std::map<std::string, LayoutOverride>& layout) {
  for (const auto& [key, edit] : layout) {
    if (!edit.width && !edit.action) continue;
    if (std::ranges::find(rule.keys, key) == rule.keys.end()) continue;
    const auto node = std::ranges::find(controls.children, key, &ControlOverride::key);
    if (node == controls.children.end() || node->number)
      in.fail("layout requires a slider at: " + key);
  }
}

} // namespace cgpui::devtools::detail

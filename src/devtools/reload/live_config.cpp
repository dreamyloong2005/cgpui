#include "cgpui/devtools/live_config.hpp"
#include "json_cursor_internal.hpp"
#include "live_controls_internal.hpp"
#include "live_layout_internal.hpp"

#include <algorithm>
#include <charconv>

namespace cgpui::devtools {
namespace {
using detail::JsonCursor;

LiveRgb color(JsonCursor& in) {
  const auto text = in.string();
  if (text.size() != 7 || text.front() != '#') in.fail("expected #RRGGBB");
  unsigned packed = 0;
  const auto* end = text.data() + text.size();
  const auto parsed = std::from_chars(text.data() + 1, end, packed, 16);
  if (parsed.ec != std::errc{} || parsed.ptr != end) in.fail("invalid hex color");
  return {static_cast<std::uint8_t>(packed >> 16), static_cast<std::uint8_t>(packed >> 8),
          static_cast<std::uint8_t>(packed)};
}

void colors(JsonCursor& in, const std::vector<std::string>& allowed,
            std::map<std::string, LiveRgb>& values) {
  in.object([&](const std::string& name) {
    if (std::ranges::find(allowed, name) == allowed.end()) in.fail("unregistered color: " + name);
    values.emplace(name, color(in));
  });
}

void theme(JsonCursor& in, const LiveSchema& schema, LivePatch& patch) {
  in.object([&](const std::string& field) {
    if (field == "colors") return colors(in, schema.colors, patch.colors);
    if (field != "spacing") in.fail("unknown theme field: " + field);
    in.object([&](const std::string& name) {
      auto rule = std::ranges::find(schema.spacing, name, &SpacingField::name);
      if (rule == schema.spacing.end()) in.fail("unregistered spacing: " + name);
      const auto value = in.number();
      if (!(value >= rule->minimum && value <= rule->maximum))
        in.fail("spacing outside allowed range: " + name);
      patch.spacing.emplace(name, value);
    });
  });
}
} // namespace

LiveResult parse_live_config(std::string_view text, const LiveSchema& schema) {
  if (text.size() > live_config_byte_limit)
    return std::unexpected(LiveError{0, 0, "live config exceeds byte limit"});
  JsonCursor in(text);
  try {
    LivePatch patch;
    bool version = false, scene = false;
    in.object([&](const std::string& name) {
      if (name == "schema") {
        in.expect('1');
        version = true;
      } else if (name == "scene") {
        if (in.string() != schema.scene) in.fail("scene mismatch");
        scene = true;
      } else if (name == "theme") {
        theme(in, schema, patch);
      } else if (name == "parameters") {
        colors(in, schema.color_parameters, patch.parameters);
      } else if (name == "layout") {
        detail::parse_live_layout(in, schema.layout, patch.layout);
      } else if (name == "controls") {
        if (!schema.controls) in.fail("controls not registered for this scene");
        patch.controls = detail::parse_live_controls(in, *schema.controls);
      } else in.fail("unknown field: " + name);
    });
    in.finish();
    if (!version || !scene) in.fail("schema and scene are required");
    if (patch.controls) detail::validate_live_controls(in, *schema.controls, *patch.controls, patch.layout);
    return patch;
  } catch (const LiveError& error) {
    return std::unexpected(error);
  }
}

Color LiveRgb::color() const {
  return {red / 255.f, green / 255.f, blue / 255.f, 1.f};
}

Theme live_theme(const Theme& original, const LivePatch& patch) {
  auto theme = original;
  for (const auto& [name, rgb] : patch.colors) theme.set_color(theme_token(name), rgb.color());
  for (const auto& [name, value] : patch.spacing) theme.set_spacing(theme_token(name), value);
  return theme;
}

} // namespace cgpui::devtools

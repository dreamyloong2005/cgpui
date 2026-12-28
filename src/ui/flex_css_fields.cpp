#include "flex_css_internal.hpp"

namespace cgpui::flex_css {
namespace {

constexpr std::string_view properties[count] = {
    "flex-grow", "flex-shrink", "flex-basis", "flex-direction", "flex-wrap", "order",
    "align-items", "align-self", "align-content", "justify-content", "row-gap", "column-gap",
    "display", "position", "min-width", "min-height", "box-sizing", "visibility",
    "writing-mode", "direction", "text-orientation", "flex-line-count", "justify-self", "text-overflow",
    "float", "-webkit-box-align", "-webkit-box-pack", "-webkit-box-orient", "-webkit-box-direction",
    "-webkit-box-flex", "-webkit-box-ordinal-group"};

constexpr std::string_view initial[count] = {
    "0", "1", "auto", "row", "nowrap", "0", "normal", "auto", "normal", "normal",
    "normal", "normal", "inline", "static", "auto", "auto", "content-box", "visible",
    "horizontal-tb", "ltr", "mixed", "1", "auto", "clip", "none", "stretch", "start", "horizontal", "normal", "0", "1"};

} // namespace

std::string canonical(std::string_view raw) {
  auto name = lower(raw);
  if (name.starts_with("-webkit-")) {
    auto suffix = name.substr(8);
    if (suffix == "flex" || suffix == "flex-flow") return suffix;
    for (int f = grow; f <= justify_content; ++f)
      if (suffix == properties[f]) return suffix;
  }
  return name;
}

std::string_view name_of(Field field) { return properties[field]; }

Fields expand(std::string_view name) {
  if (name == "flex") return {grow, shrink, basis};
  if (name == "flex-flow") return {direction, wrap};
  if (name == "gap") return {row_gap, column_gap};
  if (name == "place-content") return {align_content, justify_content};
  for (int f = 0; f < count; ++f)
    if (name == properties[f]) return {static_cast<Field>(f)};
  throw Failure{0, "unknown flex property"};
}

void Block::set(Field f, const Cursor& in, std::string value) {
  fields[f] = {std::move(value), std::string(in.wide), {}, in.important, in.order};
}

std::string Block::get(Field f) const {
  const auto& item = fields[f];
  if (item.value.empty() && computed) return std::string(initial[f]);
  return item.value;
}

std::string Block::read(const Fields& ids) const {
  const auto first = ids.front();
  const auto& entry = fields[first];
  if (!computed) {
    for (auto f : ids) {
      const auto& item = fields[f];
      if (item.value.empty() || item.important != entry.important || item.wide != entry.wide ||
          item.pending != entry.pending || (!entry.pending.empty() && entry.value != item.value))
        return {};
    }
    if (!entry.pending.empty()) return ids.size() == 1 ? "" : entry.value;
    if (!entry.wide.empty()) return entry.wide;
  }
  if (ids.size() == 1) return get(first);
  if (first == grow) return get(grow) + " " + get(shrink) + " " + get(basis);
  const auto a = get(first), b = get(ids.back());
  if (first == direction) {
    if (b == "nowrap") return a;
    if (a == "row") return b;
  } else if (a == b) return a;
  return a + " " + b;
}

} // namespace cgpui::flex_css

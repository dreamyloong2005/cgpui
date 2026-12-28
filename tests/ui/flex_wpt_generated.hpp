#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/grid_content.hpp"
#include "flex_wpt_css.hpp"

#include <map>

namespace flex_wpt {

// Whitespace between real children must reach append_text, even when the
// correct outcome is no anonymous item. Do not pre-filter it in the fixture.
struct GeneratedItems {
  std::map<int, std::map<int, char>> gaps;
  std::string display;

  bool set(std::string_view key, float n) {
    if (key == "pseudo_row" || key == "pseudo_cell") {
      if (n != 1 || !display.empty()) throw std::runtime_error("invalid pseudo display");
      display = key == "pseudo_row" ? "display:table-row" : "display:table-cell";
      return true;
    }
    if (!key.starts_with("pre_gap_")) return false;
    int slot, offset;
    const char* end = key.data() + key.size();
    auto a = std::from_chars(key.data() + 8, end, slot);
    if (a.ec != std::errc{} || a.ptr == end || *a.ptr != '_') throw std::runtime_error("invalid gap");
    auto b = std::from_chars(a.ptr + 1, end, offset);
    if (b.ec != std::errc{} || b.ptr != end || slot < 0 || offset < 0 ||
        (n != 9 && n != 10 && n != 13 && n != 32) ||
        !gaps[slot].emplace(offset, static_cast<char>(n)).second)
      throw std::runtime_error("invalid whitespace");
    return true;
  }

  void check(bool flex_parent, bool container, int count) const {
    if (!gaps.empty() && (!container || gaps.rbegin()->first > count))
      throw std::runtime_error("unreachable whitespace");
    if (display.empty()) return;
    const cgpui::FlexCssRule rules[]{{"display:flex"}, {display}};
    if (!flex_parent || count || css_detail::checked(cgpui::flex_computed_value(rules, "display")) != "block")
      throw std::runtime_error("generated table item failed to blockify");
  }

  void append(cgpui::FlexElement& owner, int slot) const {
    const auto gap = gaps.find(slot);
    if (gap == gaps.end()) return;
    std::string raw;
    for (const auto& [index, c] : gap->second) {
      if (index != raw.size()) throw std::runtime_error("missing whitespace character");
      raw += c;
    }
    const auto count = owner.children().size();
    owner.append_text(raw, cgpui::GridWhiteSpace::pre);
    if (count != owner.children().size()) throw std::runtime_error("unexpected whitespace item");
  }
};

} // namespace flex_wpt

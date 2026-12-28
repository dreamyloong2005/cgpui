#pragma once

#include "grid_wpt_protocol.hpp"

#include <algorithm>

namespace grid_wpt {

// CSS Flexbox §8.5: the startmost/endmost line is in visual order.
// Inputs are fixed-size atomic inline boxes with a zero strut. All
// lengths here are logical; only the exported baselines are physical.
struct FlexAtom {
  float main;
  float cross;
  float baseline;
};

struct FlexLine {
  float main = 0;
  float cross = 0;
  FlexAtom first{}, last{};
  bool empty = true;
  struct Group { bool present = false; float before = 0, after = 0; };
  Group groups[3];

  void add(FlexAtom atom, int group, float gap) {
    if (empty) first = atom;
    last = atom;
    main += atom.main + (empty ? 0 : gap);
    empty = false;
    cross = std::max(cross, atom.cross);
    if (group != 0) {
      auto& g = groups[group];
      g.present = true;
      g.before = std::max(g.before, atom.baseline);
      g.after = std::max(g.after, atom.cross - atom.baseline);
      cross = std::max(cross, g.before + g.after);
    }
  }

  float baseline(bool trailing, bool column, bool reverse, float main_size) const {
    const bool from_end = trailing != reverse;
    const auto& atom = from_end ? last : first;
    if (column) {
      // Content starts at the main-end edge in a reversed column.
      const float origin = reverse ? main_size - main : 0;
      return origin + atom.baseline + (trailing ? main - atom.main : 0);
    }
    // Prefer the matching alignment group, then its opposite, then
    // the startmost/endmost item with a natural baseline in this line.
    for (int id : {trailing ? 2 : 1, trailing ? 1 : 2}) {
      if (groups[id].present)
        return id == 1 ? groups[id].before : cross - groups[id].after;
    }
    return atom.baseline;
  }
};

inline Box flex_metrics(const Box& b) {
  const bool column = b.get("column") != 0;
  const bool vertical = b.get("vertical") != 0;
  const bool reverse = b.get("reverse_main") != 0;
  const bool flip = b.get("reverse_lines") != 0;
  const float cap = b.get(column == vertical ? "width" : "height");
  const float gap = b.get("main_gap");
  const float count = b.get("flex_count");
  if (!(count >= 1 && count <= 16 && static_cast<int>(count) == count))
    throw std::runtime_error("invalid flex item count");
  std::vector<FlexLine> lines(1);
  for (int i = 0; i < count; ++i) {
    const auto key = "_" + std::to_string(i);
    const float w = b.values.at("inline" + key);
    const float h = b.values.at("block" + key);
    const float before = b.get("before" + key);
    const float block = h + before + b.get("after" + key);
    const float group = b.get("group" + key);
    if (group != 0 && group != 1 && group != 2)
      throw std::runtime_error("invalid flex baseline group");
    const FlexAtom atom{column ? block : w, column ? w : block,
                        before + (vertical ? h / 2 : h)};
    if (cap && !lines.back().empty && lines.back().main + gap + atom.main > cap)
      lines.emplace_back();
    lines.back().add(atom, static_cast<int>(group), gap);
  }
  if (flip) std::reverse(lines.begin(), lines.end());
  const float main = cap ? cap : lines.front().main;
  float cross = b.get("cross_gap") * (lines.size() - 1);
  for (const auto& line : lines) cross += line.cross;
  Box out;
  auto& v = out.values;
  v["vertical"] = vertical;
  v["min_content"] = v["max_content"] = column ? cross : main;
  v["line_height"] = column ? main : cross;
  for (bool last : {false, true}) {
    const auto& line = last ? lines.back() : lines.front();
    float base = line.baseline(last, column, reverse, main);
    if (last && !column) base += cross - line.cross;
    const std::string key = vertical ? "baseline_x" : "baseline_y";
    v[last ? "last_" + key : key] = b.get("vertical_rl") ? v["line_height"] - base : base;
  }
  return out;
}

} // namespace grid_wpt

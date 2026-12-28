#pragma once

#include "grid_wpt_lane_baseline_tile.hpp"
#include "grid_wpt_lane_baseline_axis.hpp"

namespace grid_wpt {

// Match documents: only ordinary block / absolute / multicolumn /
// explicit flex-column layout. Never query any tested lane tracks.
inline LaneTile column_reference(cgpui::GridElement& root, const Box& frame) {
  using namespace cgpui;
  const auto& e = root.style().border_width;
  const auto n = root.children().size();
  const auto leaf = [&](auto i) -> LaneLine& { return dynamic_cast<LaneLine&>(*root.children()[i]); };
  LaneTile tile;
  if (frame.get("fixed_host")) {
    for (std::size_t i = 0; i < n; ++i) {
      auto& line = leaf(i);
      const auto size = line.layout({}).size;
      line.place_layout({{line.b.get("abs_x"), line.b.get("abs_y")+line.b.get("outside_top")}, size});
    }
    const auto& padding = root.style().padding;
    tile.size = {frame.get("width")+e.left+e.right+padding.left+padding.right,
                 frame.get("height")+e.top+e.bottom+padding.top+padding.bottom};
  } else if (frame.get("columns")) {
    const BaselineAxis axes(frame);
    const auto inline_size = axes.vertical ? "height" : "width";
    const auto count = static_cast<std::size_t>(frame.get("columns"));
    if (count > n || count < 2 || n > 10) throw std::runtime_error("unexpected column balance");
    const auto gap = frame.get("gap");
    const bool flex = frame.get("tracks") != 0;
    float width = frame.get("column_width");
    std::vector<Size> sizes;
    for (std::size_t i = 0; i < n; ++i) {
      const auto size = axes.swap(leaf(i).layout({}).size);
      if (!width && !i) width = size.width;
      if (!flex && leaf(i).b.get(inline_size)) width = std::max(width, size.width);
    }
    for (std::size_t i = 0; i < n; ++i) {
      auto& line = leaf(i);
      LayoutInput input;
      if (!line.b.get(inline_size)) {
        input.constraints.min_size = axes.swap({width, 0});
        input.constraints.max_size = axes.swap({width, std::numeric_limits<float>::infinity()});
      }
      const auto size = axes.swap(line.layout(input).size);
      if (!(size.height > 0 && size.width > 0)) throw std::runtime_error("empty column item");
      sizes.push_back(size);
    }
    // Minimize the tallest fragment over all legal partitions of the
    // unbreakable blocks. Break margins are discarded. Fixed column
    // groups in a flex reference supply their own boundaries instead.
    float best = std::numeric_limits<float>::infinity();
    std::vector<Point> positions;
    for (unsigned mask = 0; mask < (1U << (n-1)); ++mask) {
      std::vector<Point> current;
      std::size_t col = 0;
      float y = 0, h = 0;
      for (std::size_t i = 0; i < n; ++i) {
        const auto& b = leaf(i).b;
        if (i && (mask & (1U << (i-1)))) { ++col; y = 0; }
        else if (i) y += flex ? gap : leaf(i-1).b.get("after_block");
        if (flex && col != b.get("column")) break;
        y += b.get("outside_top");
        current.push_back({col*(width+gap), y});
        y += sizes[i].height;
        h = std::max(h, std::max(y, b.get("column_height")));
      }
      if (current.size() != n || col+1 != count || h > best) continue;
      best = h;
      positions = std::move(current);
    }
    if (positions.size() != n) throw std::runtime_error("invalid column groups");
    // The vertical panels require a uniform outer border.
    const Size logical{e.left + count*(width+gap)-gap + e.right, e.top + best + e.bottom};
    std::optional<float> initial, terminal;
    for (std::size_t i = 0; i < n; ++i) {
      auto& line = leaf(i);
      const auto p = positions[i];
      line.place_layout({axes.physical({e.left+p.x, e.top+p.y}, sizes[i], logical), axes.swap(sizes[i])});
      if (i == 0 || positions[i-1].x != p.x) initial = terminal = {};
      for (bool last : {false, true}) {
        if (flex && !line.b.get(last ? "export_last" : "export_first")) continue;
        auto value = line.grid_baseline(axes.swap(sizes[i]), {}, last, axes.vertical);
        if (value) *value = axes.distance(*value, sizes[i].height);
        if (!value && !flex) continue;
        const auto at = e.top + p.y + value.value_or(sizes[i].height);
        if (last) terminal = at;
        else if (!initial) initial = at;
      }
      // Each multicol fragment exports its first and last *line*, not
      // the geometric extremum of all lines within that column.
      if (i+1 == n || positions[i+1].x != p.x) {
        if (initial && (!tile.first || *initial < *tile.first)) tile.first = initial;
        if (terminal && (!tile.last || *terminal > *tile.last)) tile.last = terminal;
      }
    }
    tile.size = axes.swap(logical);
    for (auto* d : {&tile.first, &tile.last}) if (*d) **d = axes.distance(**d, logical.height);
  } else throw std::runtime_error("unknown baseline reference");
  root.set_layout_bounds({{}, tile.size});
  return tile;
}

} // namespace grid_wpt

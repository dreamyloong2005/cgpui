#include "cgpui/ui/grid_fragment_paint.hpp"
#include "grid_test_support.hpp"
#include "grid_wpt_clip.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>

namespace {
using namespace cgpui;
constexpr auto green = rgb(0, 128, 0), red = rgb(255, 0, 0);

// css/css-break/grid/grid-item-008 and -009 (not grid-item-oof).
AnyElement panel(int id) {
  const auto rows = parse_grid_template(id == 8 ? "grid-template:100px 100px / auto" :
                                                   "grid-template:auto 30px / auto").value();
  auto first = div().bg(green);
  if (id == 9) {
    const auto block = [] { return div().w_pct(100).h(70).grid_breaks({.inside=GridBreak::avoid}); };
    first = std::move(first).child(block()).child(block());
  }
  const auto place = parse_grid_placement("top:0;left:0;grid-row-start:2;grid-row-end:2").value();
  return grid().w(50).relative().grid_template(rows).bg(red).child(std::move(first))
      .child(div().absolute().size(50, id == 8 ? 100 : 30).bg(green).grid_placement(place)).build();
}

int color(Color c) {
  if (c.a == 1 && !c.b && !c.r && c.g == green.g) return 1;
  if (c.a == 1 && !c.b && !c.g && c.r == red.r) return 0;
  throw std::runtime_error("unexpected Grid background");
}

void bounds(std::ostream& out, const Rect& box) {
  const auto& [p, s] = box;
  out << p.x << ',' << p.y << ',' << s.width << ',' << s.height;
}

void geometry(std::ostream& out, const GridElement& node, const GridLayout& layout) {
  const auto& rows = layout.rows;
  if (layout.break_points(GridFragmentainer::column) != std::vector(rows.sizes.size() + 1, GridBreak::automatic))
    throw std::runtime_error("unexpected row boundary rule");
  out << ",\"size\":[" << layout.content.size.width << ',' << layout.content.size.height << "],\"rows\":[";
  for (std::size_t i = 0; i < rows.sizes.size(); ++i)
    out << (i ? "," : "") << '[' << rows.offsets.at(i) << ',' << rows.sizes[i] << ']';
  out << "],\"items\":[";
  for (std::size_t i = 0; i < node.children().size(); ++i) {
    const auto& item = *node.children()[i];
    out << (i ? "," : "") << '[' << int(item.position() == Position::absolute) << ',';
    bounds(out, item.layout_bounds().value());
    out << ']';
  }
  out << "],\"children\":[";
  bool comma = false;
  for (const auto& block : dynamic_cast<const StyledElement&>(*node.children().at(0)).children()) {
    bounds(out << (comma ? "," : "") << '[', block->layout_bounds().value());
    out << ']';
    comma = true;
  }
  out << ']';
}

void fragments(std::ostream& out, const GridElement& node, const GridFragmentFlow& flow) {
  out << ",\"clips\":[";
  bool comma = false;
  for (const auto& s : flow.slices) {
    if (s.forced_after || !s.descendants.empty()) throw std::runtime_error("unexpected internal cut");
    out << (comma ? "," : "") << '[' << s.child_index << ",-1,";
    bounds(out, s.clip);
    out << ',' << s.page_index << ',' << s.offset << ']';
    comma = true;
  }
  out << "],\"fills\":[";
  comma = false;
  for (const auto& f : flow.background_fills) {
    const auto& owner = *node.children().at(flow.slices.at(f.slice_index).child_index);
    const auto paint = dynamic_cast<const StyledElement&>(owner).style().background_color.value();
    out << (comma ? "," : "") << '[' << f.slice_index << ',' << f.page_index << ',' << f.offset
        << ',' << f.extent << ',' << color(paint) << ']';
    comma = true;
  }
  out << "],\"rects\":[";
  comma = false;
  for (std::size_t i = 0; i < flow.slices.size(); ++i) {
    const auto& s = flow.slices[i];
    PaintList ink;
    const auto painted = paint_grid_fragment_slice(node, s, ink);
    if (!painted) throw std::runtime_error(painted.error().message);
    for (const auto& cmd : ink.commands()) {
      if (cmd.kind != PaintCommandKind::solid_rect || !cmd.clip_rect)
        throw std::runtime_error("expected clipped solid paint");
      const auto [p, size] = grid_wpt::clipped_fill(cmd);
      if (!size.width || !size.height) continue;
      out << (comma ? "," : "") << '[' << i << ',' << s.page_index << ',' << p.x << ','
          << s.offset + p.y - s.clip.origin.y << ',' << size.width << ',' << size.height << ','
          << color(cmd.solid_rect.color) << ']';
      comma = true;
    }
  }
  out << ']';
}

void measure(int id, std::ostream& out) {
  const auto tree = panel(id);
  const auto& node = grid_test::grid_node(tree);
  const auto flow = layout_grid_fragment_flow(node, {}, {100, {}, GridFragmentainer::column});
  if (!flow) throw std::runtime_error(flow.error().message);
  out << "{\"id\":" << id << ",\"columns\":" << flow->page_count << ",\"extent\":" << flow->content_extent
      << ",\"overflow\":" << flow->overflow_extent << ",\"page\":100,\"background\":"
      << color(node.style().background_color.value());
  geometry(out, node, flow->continuous);
  fragments(out, node, *flow);
  out << '}';
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    measure(8, out << '[');
    measure(9, out << ',');
    if (const auto* path = std::getenv("CGPUI_GRID_COINCIDENT_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str() << ']').flush()) throw std::runtime_error("cannot save coincident-line fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

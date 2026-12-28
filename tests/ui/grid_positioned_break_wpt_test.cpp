#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_positioned_break_panels.hpp"
#include "grid_wpt_clip.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>

namespace {
using namespace positioned_break;

void bounds(std::ostream& out, const Rect& box) {
  const auto& [p, s] = box;
  out << p.x << ',' << p.y << ',' << s.width << ',' << s.height;
}

void geometry(std::ostream& out, const GridElement& node, const GridLayout& layout) {
  const auto& items = node.children();
  const auto points = layout.break_points(GridFragmentainer::column);
  if (points.size() != layout.rows.sizes.size() + 1) throw std::runtime_error("invalid row boundaries");
  out << ",\"size\":[" << layout.content.size.width << ',' << layout.content.size.height << "],\"rows\":[";
  for (std::size_t i = 0; i < layout.rows.sizes.size(); ++i) out << (i ? "," : "") << layout.rows.sizes[i];
  out << "],\"forced\":[";
  bool comma = false;
  for (std::size_t i = 0; i < points.size(); ++i) {
    if (points[i] != GridBreak::force) continue;
    out << (comma ? "," : "") << i;
    comma = true;
  }
  out << "],\"items\":[";
  for (std::size_t i = 0; i < items.size(); ++i) {
    const auto& item = *items[i];
    out << (i ? "," : "") << '[' << int(item.position() == Position::absolute) << ',';
    bounds(out, item.layout_bounds().value());
    if (const auto& cb = item.grid_placement().external_containing_block) bounds(out << ',', *cb);
    out << ']';
  }
  out << "],\"children\":[";
  comma = false;
  for (std::size_t i = 0; i < items.size(); ++i) {
    for (const auto& block : dynamic_cast<const StyledElement&>(*items[i]).children()) {
      out << (comma ? "," : "") << '[' << i << ',';
      bounds(out, block->layout_bounds().value());
      out << ']';
      comma = true;
    }
  }
  out << ']';
}

int color(Color c) {
  if (c.a == 1) {
    if (!c.r && c.g == green.g && !c.b) return 1;
    if (c.r == red.r && !c.g && !c.b) return 0;
    if (c.r == white.r && c.g == white.g && c.b == white.b) return 2;
  }
  throw std::runtime_error("unexpected positioned paint color");
}

void fragments(std::ostream& out, const GridElement& node, const GridFragmentFlow& flow) {
  out << ",\"clips\":[";
  bool comma = false;
  for (const auto& s : flow.slices) {
    if (s.forced_after || !s.descendants.empty()) throw std::runtime_error("unexpected internal item cut");
    out << (comma ? "," : "") << '[' << s.child_index << ',';
    bounds(out, s.clip);
    out << ',' << s.page_index << ',' << s.offset << ']';
    comma = true;
  }
  out << "],\"fills\":[";
  comma = false;
  for (const auto& f : flow.background_fills) {
    const auto& s = flow.slices.at(f.slice_index);
    const auto& item = dynamic_cast<const StyledElement&>(*node.children().at(s.child_index));
    if (item.style().background_color) throw std::runtime_error("expected a transparent stack extension");
    out << (comma ? "," : "") << '[' << f.slice_index << ',' << f.page_index << ',' << f.offset
        << ',' << f.extent << ']';
    comma = true;
  }
  out << "],\"rects\":[";
  comma = false;
  for (const auto& s : flow.slices) {
    const auto& item = *node.children().at(s.child_index);
    PaintList ink;
    ink.push_clip(s.clip);
    item.paint(ink);
    ink.pop_clip();
    for (const auto& cmd : ink.commands()) {
      if (cmd.kind != PaintCommandKind::solid_rect || !cmd.clip_rect)
        throw std::runtime_error("expected solid, clipped paint");
      const auto [p, size] = grid_wpt::clipped_fill(cmd);
      if (!size.width || !size.height) continue;
      out << (comma ? "," : "") << '[' << s.child_index << ',' << s.page_index << ',' << p.x << ','
          << s.offset + p.y - s.clip.origin.y << ',' << size.width << ',' << size.height << ','
          << color(cmd.solid_rect.color) << ']';
      comma = true;
    }
  }
  out << ']';
}

void measure(int id, std::ostream& out) {
  const auto tree = id < 8 ? local(id) : external(id);
  const auto& node = grid_test::grid_node(tree);
  GridFragmentContext context{100, {}, GridFragmentainer::column};
  context.external_unfragmented = id >= 8;
  const auto flow = layout_grid_fragment_flow(node, {}, context);
  if (!flow) throw std::runtime_error(std::to_string(id) + ": " + flow.error().message);
  out << "{\"id\":" << id << ",\"columns\":" << flow->page_count << ",\"extent\":" << flow->content_extent
      << ",\"overflow\":" << flow->overflow_extent;
  geometry(out, node, flow->continuous);
  fragments(out, node, *flow);
  out << '}';
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    out << '[';
    for (int id : {1, 2, 3, 4, 5, 8, 9, 10, 11}) {
      if (id != 1) out << ',';
      measure(id, out);
    }
    if (const auto* path = std::getenv("CGPUI_GRID_POSITIONED_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str() << ']').flush()) throw std::runtime_error("cannot save positioned fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

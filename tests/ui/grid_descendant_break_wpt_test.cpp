#include "cgpui/ui/grid_fragment_paint.hpp"
#include "grid_descendant_break_panels.hpp"
#include "grid_wpt_clip.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>

namespace {
using namespace descendant_break;

void bounds(std::ostream& out, const Rect& box) {
  const auto& [p, s] = box;
  out << p.x << ',' << p.y << ',' << s.width << ',' << s.height;
}

void geometry(std::ostream& out, const GridElement& node, const GridLayout& layout) {
  const auto& rows = layout.rows;
  const auto points = layout.break_points(GridFragmentainer::column);
  if (points != std::vector(rows.sizes.size() + 1, GridBreak::automatic))
    throw std::runtime_error("unexpected row boundary");
  out << ",\"size\":[" << layout.content.size.width << ',' << layout.content.size.height << "],\"rows\":[";
  for (std::size_t i = 0; i < rows.sizes.size(); ++i)
    out << (i ? "," : "") << '[' << rows.offsets.at(i) << ',' << rows.sizes[i] << ']';
  out << "],\"items\":[";
  const auto& items = node.children();
  for (std::size_t i = 0; i < items.size(); ++i) {
    bounds(out << (i ? "," : "") << '[', items[i]->layout_bounds().value());
    out << ']';
  }
  out << "],\"children\":[";
  bool comma = false;
  for (std::size_t i = 0; i < items.size(); ++i) {
    const auto& wrapper = dynamic_cast<const StyledElement&>(*items[i]);
    for (const auto& child : wrapper.children()) {
      out << (comma ? "," : "") << '[' << i << ',' << int(child->position() == Position::absolute) << ',';
      bounds(out, child->layout_bounds().value());
      out << ']';
      comma = true;
    }
  }
  out << ']';
}

void fragments(std::ostream& out, const GridElement& node, const GridFragmentFlow& flow) {
  out << ",\"clips\":[";
  bool comma = false;
  for (const auto& s : flow.slices) {
    if (s.forced_after || s.descendants.size() > 1) throw std::runtime_error("unexpected internal slice");
    out << (comma ? "," : "") << '[' << s.child_index << ',';
    if (s.descendants.empty()) out << -1;
    else out << s.descendants.front();
    bounds(out << ',', s.clip);
    out << ',' << s.page_index << ',' << s.offset << ']';
    comma = true;
  }
  out << "],\"fills\":[";
  comma = false;
  for (const auto& f : flow.background_fills) {
    const auto& item = owner(node, flow.slices.at(f.slice_index));
    const auto& color = item.style().background_color;
    out << (comma ? "," : "") << '[' << f.slice_index << ',' << f.page_index << ',' << f.offset
        << ',' << f.extent << ',' << (color ? pigment(*color) : -1) << ']';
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
        throw std::runtime_error("expected solid, clipped paint");
      const auto [p, size] = grid_wpt::clipped_fill(cmd);
      if (!size.width || !size.height) continue;
      out << (comma ? "," : "") << '[' << i << ',' << s.page_index << ',' << p.x << ','
          << s.offset + p.y - s.clip.origin.y << ',' << size.width << ',' << size.height << ','
          << pigment(cmd.solid_rect.color) << ']';
      comma = true;
    }
  }
  out << ']';
}

void measure(int id, std::ostream& out) {
  const auto tree = panel(id);
  const auto& node = grid_test::grid_node(tree);
  const float page = id == 12 ? 300 : 100;
  const auto flow = layout_grid_fragment_flow(node, {}, {page, {}, GridFragmentainer::column});
  if (!flow) throw std::runtime_error(std::to_string(id) + ": " + flow.error().message);
  out << "{\"id\":" << id << ",\"columns\":" << flow->page_count << ",\"extent\":" << flow->content_extent
      << ",\"overflow\":" << flow->overflow_extent << ",\"page\":" << page;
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
    for (int id : {6, 7, 12, 13, 14}) {
      if (id != 6) out << ',';
      measure(id, out);
    }
    if (const auto* path = std::getenv("CGPUI_GRID_DESCENDANT_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str() << ']').flush()) throw std::runtime_error("cannot save descendant fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

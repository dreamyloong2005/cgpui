#include "cgpui/ui/grid_fragment_paint.hpp"
#include "grid_test_support.hpp"
#include "grid_wpt_clip.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>

namespace {
using namespace cgpui;
constexpr auto green = rgb(0, 128, 0);
constexpr auto column = GridFragmentainer::column;

AnyElement panel(int id) {
  if (id == 39)
    return div().css_grid().w(50)
        .child(div().h(100).bg(green).grid_breaks({.after=GridBreak::column}))
        .child(div().h(100).bg(green)).build();
  const auto size = parse_grid_template("contain:size").value().containment;
  return grid().w(50).grid_template(parse_grid_template("grid-template-rows:110px 100px").value())
      .child(div().h(150).flex_item({.containment=size}).child(div().w_pct(100).h(100).bg(green)))
      .child(div().h(100).bg(green)).build();
}

// 039 has one requested column, no gaps and an automatic block size.
// Forced runs overflow inline, so the host needs the tallest such run.
float balance(const GridLayout& layout) {
  const auto points = layout.break_points(column);
  float run = 0, maximum = 0;
  for (std::size_t i = 0; i < layout.rows.sizes.size(); ++i) {
    if (points.at(i) == GridBreak::force) run = 0;
    run += layout.rows.sizes[i];
    maximum = std::max(maximum, run);
  }
  return maximum;
}

void bounds(std::ostream& out, const Rect& r) {
  out << r.origin.x << ',' << r.origin.y << ',' << r.size.width << ',' << r.size.height;
}

void geometry(std::ostream& out, const GridElement& node, const GridLayout& layout) {
  const auto points = layout.break_points(column);
  if (points.size() != layout.rows.sizes.size() + 1) throw std::runtime_error("missing break points");
  out << ",\"size\":[" << layout.content.size.width << ',' << layout.content.size.height << "],\"forced\":[";
  bool comma = false;
  for (std::size_t i = 0; i < points.size(); ++i) {
    if (points[i] == GridBreak::automatic) continue;
    if (points[i] != GridBreak::force) throw std::runtime_error("unexpected row break");
    out << (comma ? "," : "") << i;
    comma = true;
  }
  out << "],\"rows\":[";
  for (std::size_t i = 0; i < layout.rows.sizes.size(); ++i)
    out << (i ? "," : "") << layout.rows.sizes[i];
  out << "],\"items\":[";
  const auto& items = node.children();
  for (std::size_t i = 0; i < items.size(); ++i) {
    bounds(out << (i ? "," : "") << '[', items[i]->layout_bounds().value());
    out << ']';
  }
  const auto& first = dynamic_cast<const StyledElement&>(*items.at(0));
  out << "],\"contained\":" << int(first.flex_item().containment.contains_size(false)) << ",\"child\":[";
  if (first.children().size() == 1 && !first.style().background_color)
    bounds(out, first.children()[0]->layout_bounds().value());
  else if (!first.children().empty()) throw std::runtime_error("unexpected transparent wrapper");
  out << ']';
}

void fragments(std::ostream& out, const GridElement& node, const GridFragmentFlow& flow) {
  if (!flow.background_fills.empty()) throw std::runtime_error("unexpected background continuation");
  out << ",\"fills\":[],\"clips\":[";
  for (std::size_t i = 0; i < flow.slices.size(); ++i) {
    const auto& s = flow.slices[i];
    if (s.forced_after || !s.descendants.empty()) throw std::runtime_error("unexpected internal break");
    bounds(out << (i ? "," : "") << '[' << s.child_index << ',', s.clip);
    out << ',' << s.page_index << ',' << s.offset << ']';
  }
  out << "],\"rects\":[";
  bool comma = false;
  for (std::size_t i = 0; i < flow.slices.size(); ++i) {
    const auto& s = flow.slices[i];
    PaintList ink;
    const auto painted = paint_grid_fragment_slice(node, s, ink);
    if (!painted) throw std::runtime_error(painted.error().message);
    for (const auto& cmd : ink.commands()) {
      const auto c = cmd.solid_rect.color;
      if (cmd.kind != PaintCommandKind::solid_rect || !cmd.clip_rect || c.r || c.g != green.g || c.b || c.a != 1)
        throw std::runtime_error("expected clipped green paint");
      auto rect = grid_wpt::clipped_fill(cmd);
      if (!rect.size.width || !rect.size.height) continue;
      rect.origin.y += s.offset - s.clip.origin.y;
      bounds(out << (comma ? "," : "") << '[' << i << ',' << s.page_index << ',', rect);
      out << ",1]"; // Green; use the shared ordered descendant-paint comparator.
      comma = true;
    }
  }
  out << ']';
}

void measure(int id, std::ostream& out) {
  const auto tree = panel(id);
  const auto& node = grid_test::grid_node(tree);
  const auto page = id == 39 ? balance(node.layout_grid({})) : 100.F;
  const auto flow = layout_grid_fragment_flow(node, {}, {page, {}, column});
  if (!flow) throw std::runtime_error(flow.error().message);
  out << "{\"id\":" << id << ",\"page\":" << page << ",\"columns\":" << flow->page_count
      << ",\"extent\":" << flow->content_extent << ",\"overflow\":" << flow->overflow_extent;
  geometry(out, node, flow->continuous);
  fragments(out, node, *flow);
  out << '}';
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    measure(39, out << '[');
    measure(0, out << ','); // unnumbered grid-item-skipped-fragmentainer.html
    if (const auto* path = std::getenv("CGPUI_GRID_COLUMN_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str() << ']').flush()) throw std::runtime_error("cannot save Grid column fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

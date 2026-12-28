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
constexpr auto green = rgb(0, 128, 0);
constexpr float page = 90;

// grid-item-fragmentation-027.tentative: the host positions its columns
// 10px below the top of the red panel. Keep all native paint column-local.
AnyElement panel() {
  const auto leaf = parse_grid_placement("margin-top:-10px;height:100px").value();
  return grid().w(50).grid_template(parse_grid_template("grid-template:90px 90px / 50px").value())
      .child(div().child(div().w_pct(100).grid_placement(leaf).bg(green)))
      .child(div().grid_placement(leaf).bg(green)).build();
}

void bounds(std::ostream& out, const Rect& r) {
  out << r.origin.x << ',' << r.origin.y << ',' << r.size.width << ',' << r.size.height;
}

void geometry(std::ostream& out, const GridElement& node, const GridLayout& layout) {
  if (layout.break_points(GridFragmentainer::column) != std::vector(3, GridBreak::automatic))
    throw std::runtime_error("unexpected row boundaries");
  out << ",\"size\":[" << layout.content.size.width << ',' << layout.content.size.height << "],\"rows\":[";
  for (std::size_t i = 0; i < layout.rows.sizes.size(); ++i)
    out << (i ? "," : "") << '[' << layout.rows.offsets.at(i) << ',' << layout.rows.sizes[i] << ']';
  out << "],\"boxes\":[";
  const auto& wrapper = dynamic_cast<const StyledElement&>(*node.children().at(0));
  const auto& block = dynamic_cast<const StyledElement&>(*wrapper.children().at(0));
  const auto& item = dynamic_cast<const StyledElement&>(*node.children().at(1));
  if (wrapper.style().background_color || !block.style().background_color || !item.style().background_color)
    throw std::runtime_error("wrong negative margin paint owner");
  for (const auto* box : {&wrapper, &block, &item}) {
    out << (box == &wrapper ? "" : ",") << '[' << box->style().margin.top << ',';
    bounds(out, box->layout_bounds().value());
    out << ']';
  }
  out << ']';
}

void fragments(std::ostream& out, const GridElement& node, const GridFragmentFlow& flow) {
  if (!flow.background_fills.empty()) throw std::runtime_error("unexpected continuation");
  out << ",\"clips\":[";
  for (std::size_t i = 0; i < flow.slices.size(); ++i) {
    const auto& s = flow.slices[i];
    if (s.forced_after || !s.descendants.empty()) throw std::runtime_error("unexpected internal break");
    out << (i ? "," : "") << '[' << s.child_index << ',';
    bounds(out, s.clip);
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
        throw std::runtime_error("expected clipped green fill");
      auto rect = grid_wpt::clipped_fill(cmd);
      if (!rect.size.width || !rect.size.height) continue;
      rect.origin.y += s.offset - s.clip.origin.y;
      out << (comma ? "," : "") << '[' << i << ',' << s.page_index << ',';
      bounds(out, rect);
      out << ']';
      comma = true;
    }
  }
  out << ']';
}

void measure(std::ostream& out) {
  const auto tree = panel();
  const auto& node = grid_test::grid_node(tree);
  const auto flow = layout_grid_fragment_flow(node, {}, {page, {}, GridFragmentainer::column});
  if (!flow) throw std::runtime_error(flow.error().message);
  out << "[{\"id\":27,\"tentative\":true,\"page\":" << page << ",\"columns\":" << flow->page_count
      << ",\"extent\":" << flow->content_extent << ",\"overflow\":" << flow->overflow_extent;
  geometry(out, node, flow->continuous);
  fragments(out, node, *flow);
  out << "}]";
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    measure(out);
    if (const auto* path = std::getenv("CGPUI_GRID_MARGIN_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str()).flush()) throw std::runtime_error("cannot save negative margin fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

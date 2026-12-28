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

int pigment(Color c) {
  if (c.a == 1 && !c.r && c.g == green.g && !c.b) return 1;
  if (c.a == 1 && c.r == red.r && !c.g && !c.b) return 0;
  throw std::runtime_error("unexpected Grid item background");
}

void bounds(std::ostream& out, const Rect& r) {
  out << r.origin.x << ',' << r.origin.y << ',' << r.size.width << ',' << r.size.height;
}

void geometry(std::ostream& out, const GridElement& node, const GridLayout& layout) {
  const auto points = layout.break_points(GridFragmentainer::column);
  if (points.size() != layout.rows.sizes.size() + 1) throw std::runtime_error("missing row break");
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
  const auto& children = node.children();
  for (std::size_t i = 0; i < children.size(); ++i) {
    bounds(out << (i ? "," : "") << '[', children[i]->layout_bounds().value());
    out << ']';
  }
  out << "],\"colors\":[";
  for (std::size_t i = 0; i < children.size(); ++i) {
    const auto& style = dynamic_cast<const StyledElement&>(*children[i]).style();
    out << (i ? "," : "") << pigment(style.background_color.value());
  }
  out << ']';
}

void paint(std::ostream& out, const GridElement& node, const GridFragmentFlow& flow) {
  if (!flow.background_fills.empty()) throw std::runtime_error("unexpected background continuation");
  out << ",\"clips\":[";
  bool comma = false;
  for (const auto& s : flow.slices) {
    if (!s.descendants.empty() || s.forced_after) throw std::runtime_error("unexpected nested or forced clip");
    bounds(out << (comma ? "," : "") << '[' << s.child_index << ',', s.clip);
    out << ',' << s.page_index << ',' << s.offset << ']';
    comma = true;
  }
  out << "],\"rects\":[";
  comma = false;
  for (const auto& s : flow.slices) {
    PaintList ink;
    const auto result = paint_grid_fragment_slice(node, s, ink);
    if (!result) throw std::runtime_error(result.error().message);
    for (const auto& cmd : ink.commands()) {
      if (cmd.kind != PaintCommandKind::solid_rect || !cmd.clip_rect)
        throw std::runtime_error("expected clipped solid paint");
      const auto [p, size] = grid_wpt::clipped_fill(cmd);
      if (!size.width || !size.height) continue;
      out << (comma ? "," : "") << '[' << s.page_index << ',' << p.x << ',' << s.offset + p.y - s.clip.origin.y
          << ',' << size.width << ',' << size.height << ',' << pigment(cmd.solid_rect.color) << ']';
      comma = true;
    }
  }
  out << ']';
}

void measure(std::ostream& out) {
  // grid-container-fragmentation-007: unlike 008, overflow:clip and the
  // definite height belong to a wrapper, not to the auto-height Grid.
  const auto tree = div().css_grid().w(20)
      .child(div().h(300).bg(green)).child(div().h(200).bg(red))
      .child(div().h(10).bg(red).grid_breaks({.before=GridBreak::column})).build();
  const auto& node = grid_test::grid_node(tree);
  GridFragmentContext ctx{100, {}, GridFragmentainer::column};
  ctx.clip_extent = 300;
  const auto flow = layout_grid_fragment_flow(node, {}, ctx);
  if (!flow) throw std::runtime_error(flow.error().message);
  out << "[{\"id\":7,\"clip_extent\":" << *ctx.clip_extent << ",\"columns\":" << flow->page_count
      << ",\"extent\":" << flow->content_extent << ",\"overflow\":" << flow->overflow_extent;
  geometry(out, node, flow->continuous);
  paint(out, node, *flow);
  out << "}]";
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    measure(out);
    if (const auto* path = std::getenv("CGPUI_GRID_HOST_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str()).flush()) throw std::runtime_error("cannot save host-clipped Grid fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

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
constexpr float page = 100;

AnyElement panel(int id) {
  if (id == 18) {
    // The line boxes and inner grid are transparent. Only the outer
    // grid's auto block size determines the painted area.
    auto lines = div().child(div().size(50, 50).flex_item({.inline_block=true}))
                      .child(div().size(50, 100).flex_item({.inline_block=true}));
    return div().css_grid().w(50).bg(green).child(div().css_grid().child(std::move(lines))).build();
  }
  return div().css_grid().w(50)
      .child(div().h(50).bg(green))
      .child(div().child(div().w_pct(100).h(100).grid_breaks({.inside=GridBreak::avoid}).bg(green)))
      .child(div().grid_placement(parse_grid_placement("width:0;height:50px;break-inside:avoid").value()))
      .build();
}

void bounds(std::ostream& out, const Rect& r) {
  out << r.origin.x << ',' << r.origin.y << ',' << r.size.width << ',' << r.size.height;
}

void geometry(std::ostream& out, const StyledElement& node, int depth = 0) {
  out << (depth ? "," : "") << '[' << depth << ',';
  bounds(out, node.layout_bounds().value());
  out << ']';
  for (const auto& child : node.children())
    geometry(out, dynamic_cast<const StyledElement&>(*child), depth + 1);
}

void paint(std::ostream& out, const GridElement& node, const GridFragmentFlow& flow, bool root) {
  bool comma = false;
  const auto emit = [&](const PaintList& ink, int index, std::size_t column, float dy) {
    for (const auto& cmd : ink.commands()) {
      const auto c = cmd.solid_rect.color;
      if (cmd.kind != PaintCommandKind::solid_rect || !cmd.clip_rect || c.r || c.g != green.g || c.b || c.a != 1)
        throw std::runtime_error("expected a clipped green fill");
      auto rect = grid_wpt::clipped_fill(cmd);
      if (!rect.size.width || !rect.size.height) continue;
      rect.origin.y += dy;
      out << (comma ? "," : "") << '[' << index << ',' << column << ',';
      bounds(out, rect);
      out << ']';
      comma = true;
    }
  };
  for (std::size_t i = 0; i < flow.slices.size(); ++i) {
    const auto& s = flow.slices[i];
    PaintList ink;
    const auto painted = paint_grid_fragment_slice(node, s, ink);
    if (!painted) throw std::runtime_error(painted.error().message);
    emit(ink, static_cast<int>(i), s.page_index, s.offset - s.clip.origin.y);
  }
  if (!root) return;
  // Root decorations cover fragmented auto-size growth, unlike item clips.
  for (std::size_t i = 0; i < flow.page_count; ++i) {
    PaintList ink;
    const auto painted = paint_grid_fragment_background(node, flow, {page, {}, GridFragmentainer::column}, i, ink);
    if (!painted) throw std::runtime_error(painted.error().message);
    emit(ink, -1, i, -static_cast<float>(i) * page);
  }
}

void measure(int id, std::ostream& out) {
  const auto tree = panel(id);
  const auto& node = grid_test::grid_node(tree);
  const auto flow = layout_grid_fragment_flow(node, {}, {page, {}, GridFragmentainer::column});
  if (!flow) throw std::runtime_error(std::to_string(id) + ": " + flow.error().message);
  const auto& rows = flow->continuous.rows.sizes;
  if (flow->continuous.break_points(GridFragmentainer::column) != std::vector(rows.size()+1, GridBreak::automatic))
    throw std::runtime_error("unexpected row break");
  out << "{\"id\":" << id << ",\"columns\":" << flow->page_count << ",\"extent\":" << flow->content_extent
      << ",\"overflow\":" << flow->overflow_extent << ",\"rows\":[";
  for (std::size_t i = 0; i < rows.size(); ++i) out << (i ? "," : "") << rows[i];
  out << "],\"boxes\":[";
  geometry(out, node);
  out << "],\"clips\":[";
  bool comma = false;
  for (const auto& s : flow->slices) {
    if (s.forced_after || s.descendants.size() > 1) throw std::runtime_error("unexpected internal break");
    out << (comma ? "," : "") << '[' << s.child_index << ',';
    if (s.descendants.empty()) out << -1;
    else out << s.descendants.front();
    bounds(out << ',', s.clip);
    out << ',' << s.page_index << ',' << s.offset << ']';
    comma = true;
  }
  out << "],\"fills\":[";
  comma = false;
  for (const auto& f : flow->background_fills) {
    out << (comma ? "," : "") << '[' << f.slice_index << ',' << f.page_index << ',' << f.offset << ',' << f.extent << ']';
    comma = true;
  }
  out << "],\"rects\":[";
  paint(out, node, *flow, id == 18);
  out << "]}";
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    measure(18, out << '[');
    measure(43, out << ',');
    if (const auto* path = std::getenv("CGPUI_GRID_NESTED_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str() << ']').flush()) throw std::runtime_error("cannot save nested fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

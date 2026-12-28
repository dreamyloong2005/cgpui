#include "cgpui/ui/grid_fragment_paint.hpp"
#include "grid_test_support.hpp"
#include "grid_wpt_clip.hpp"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>

namespace {
using namespace cgpui;
constexpr auto green = rgb(0, 128, 0), red = rgb(255, 0, 0);

AnyElement panel(int id) {
  // grid-item-infinite-expansion: the percentage resolves against the
  // stretched minimum; the resulting ink is not a new track minimum.
  if (id == 1)
    return div().css_grid().w(50)
        .child(div().min_h(100).child(div().w_pct(100).h_pct(200).bg(green))).build();
  // grid-item-overflow-001: project the 100px painted strip of the
  // auto-filled first column. Its following sibling is outside the Grid.
  return div().css_grid().w(100)
      .child(div().w(100).max_h(50)
          .child(div().w_pct(100).h(50).bg(green))
          .child(div().w_pct(100).h(50).bg(red))).build();
}

void bounds(std::ostream& out, const Rect& r) {
  out << r.origin.x << ',' << r.origin.y << ',' << r.size.width << ',' << r.size.height;
}

void geometry(std::ostream& out, const GridElement& node, const GridLayout& layout) {
  if (node.children().size() != 1 || layout.rows.sizes.size() != 1 ||
      layout.break_points(GridFragmentainer::column) != std::vector(2, GridBreak::automatic))
    throw std::runtime_error("unexpected item, row or break");
  const auto& item = dynamic_cast<const StyledElement&>(*node.children().front());
  const auto& style = item.style();
  const float cap = style.max_size.height;
  const auto& first = dynamic_cast<const StyledElement&>(*item.children().at(0));
  out << ",\"size\":[" << layout.content.size.width << ',' << layout.content.size.height
      << "],\"rows\":[" << layout.rows.sizes.front() << "],\"limits\":[" << style.min_size.height << ','
      << (std::isinf(cap) ? -1 : cap) << "],\"percent\":" << first.style().percentage_size.height.value_or(0);
  bounds(out << ",\"items\":[[", item.layout_bounds().value());
  for (const auto& child : item.children()) bounds(out << "],[", child->layout_bounds().value());
  out << "]]";
}

int pigment(Color c) {
  if (c.a == 1 && !c.r && c.g == green.g && !c.b) return 1;
  if (c.a == 1 && c.r == red.r && !c.g && !c.b) return 0;
  throw std::runtime_error("unexpected parallel flow paint");
}

void paint(std::ostream& out, const GridElement& node, const GridFragmentFlow& flow, const Element* sibling) {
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
  const auto emit = [&](const PaintList& ink, const GridItemSlice* slice) {
    for (const auto& cmd : ink.commands()) {
      if (cmd.kind != PaintCommandKind::solid_rect || cmd.clip_rect.has_value() != bool(slice))
        throw std::runtime_error("unexpected clip on Grid or sibling");
      auto rect = grid_wpt::clipped_fill(cmd);
      if (!rect.size.width || !rect.size.height) continue;
      if (slice) rect.origin.y += slice->offset - slice->clip.origin.y;
      bounds(out << (comma ? "," : "") << '[' << (slice ? slice->page_index : 0) << ',', rect);
      out << ',' << pigment(cmd.solid_rect.color) << ']';
      comma = true;
    }
  };
  for (const auto& s : flow.slices) {
    PaintList ink;
    const auto result = paint_grid_fragment_slice(node, s, ink);
    if (!result) throw std::runtime_error(result.error().message);
    emit(ink, &s);
  }
  if (sibling) {
    PaintList ink;
    sibling->paint(ink);
    emit(ink, nullptr);
  }
  out << ']';
}

void measure(int id, std::ostream& out) {
  const auto tree = panel(id);
  const auto& node = grid_test::grid_node(tree);
  const GridFragmentContext context{100, {}, GridFragmentainer::column};
  const auto flow = layout_grid_fragment_flow(node, {}, context);
  if (!flow) throw std::runtime_error(flow.error().message);
  out << "{\"id\":" << id << ",\"page\":" << context.page_extent << ",\"columns\":" << flow->page_count
      << ",\"extent\":" << flow->content_extent << ",\"overflow\":" << flow->overflow_extent;
  geometry(out, node, flow->continuous);
  out << ",\"sibling\":[";
  AnyElement sibling;
  if (id == 2) {
    sibling = div().relative().size(100, 50).bg(green).build();
    sibling->place_layout({{0, static_cast<float>(flow->content_extent)}, sibling->layout({}).size});
    bounds(out, sibling->layout_bounds().value());
  }
  out << ']';
  paint(out, node, *flow, sibling.get());
  out << '}';
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    measure(1, out << '[');
    measure(2, out << ',');
    if (const auto* path = std::getenv("CGPUI_GRID_PARALLEL_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str() << ']').flush()) throw std::runtime_error("cannot save parallel Grid fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

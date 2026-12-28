#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"
#include "grid_wpt_clip.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>

namespace {
using namespace cgpui;
constexpr Color green = rgb(0, 128, 0), red = rgb(255, 0, 0);

auto contained(float height) {
  const auto size = parse_grid_template("contain:size").value().containment;
  return div().flex_item({.containment=size}).h(height).bg(green);
}

AnyElement panel(int id) {
  if (id == 6)
    return grid().grid_template(parse_grid_template("overflow-x:clip").value()).size(25, 200)
        .child(div().w(100).bg(red).child(div().size(25, 400).bg(green))).build();
  if (id == 8)
    return grid().grid_template(parse_grid_template("overflow:clip").value()).w(20).max_h(300)
        .child(div().h(300).bg(green)).child(div().h(200).bg(red))
        .child(div().h(10).bg(red).grid_breaks({.before=GridBreak::column})).build();
  if (id == 9)
    return grid().grid_template(parse_grid_template("overflow:clip").value()).w(50).max_h(200)
        .child(contained(50).w(50)).child(contained(150).w(50)).build();
  if (id == 12)
    return div().css_grid().w(50).child(contained(50).w_pct(200)).child(contained(50)).build();
  return grid().grid_template(parse_grid_template("align-content:center").value()).size(50, 200)
      .child(div().h(300).bg(green)).build();
}

// Keep the color and order of every visible command, including the red
// wrapper behind the green block in 006. The host clip in 013 is separate.
void paint(std::ostream& out, const Element& item, bool& comma, const GridItemSlice* slice = nullptr) {
  PaintList ink;
  if (slice) ink.push_clip(slice->clip);
  item.paint(ink);
  if (slice) ink.pop_clip();
  for (const auto& cmd : ink.commands()) {
    const auto c = cmd.solid_rect.color;
    const bool good = !c.r && c.g == green.g;
    if (cmd.kind != PaintCommandKind::solid_rect || cmd.clip_rect.has_value() != bool(slice) ||
        c.b || c.a != 1 || (!good && (c.r != red.r || c.g)))
      throw std::runtime_error("unexpected clipped paint");
    const auto [p, s] = grid_wpt::clipped_fill(cmd);
    if (!s.width || !s.height) continue;
    const float y = slice ? slice->offset + p.y - slice->clip.origin.y : p.y;
    out << (comma ? "," : "") << '[' << (slice ? slice->page_index : 0) << ',' << p.x << ',' << y
        << ',' << s.width << ',' << s.height << ',' << int(good) << ']';
    comma = true;
  }
}

void measure(int id, std::ostream& out) {
  const auto tree = panel(id);
  const auto& node = grid_test::grid_node(tree);
  GridFragmentContext context{100, {}, GridFragmentainer::column};
  AnyElement prefix;
  if (id == 12) {
    prefix = contained(50).w(50).build();
    const auto size = prefix->layout({}).size;
    prefix->place_layout({{}, size});
    context.page_extent = 110;
    context.first_extent = context.page_extent - size.height;
  }
  const auto flow = layout_grid_fragment_flow(node, {}, context);
  if (!flow) throw std::runtime_error(std::to_string(id) + ": " + flow.error().message);
  const auto& layout = flow->continuous;
  const auto points = layout.break_points(GridFragmentainer::column);
  if (points.size() != layout.rows.sizes.size() + 1 || !flow->background_fills.empty())
    throw std::runtime_error("unexpected row breaks or background fills");
  out << "{\"id\":" << id << ",\"columns\":" << flow->page_count << ",\"extent\":" << flow->content_extent
      << ",\"overflow\":" << flow->overflow_extent << ",\"size\":[" << layout.content.size.width << ','
      << layout.content.size.height << "],\"forced\":[";
  bool comma = false;
  for (std::size_t i = 0; i < points.size(); ++i) {
    if (points[i] != GridBreak::force) continue;
    out << (comma ? "," : "") << i;
    comma = true;
  }
  out << "],\"rows\":[";
  for (std::size_t i = 0; i < layout.rows.sizes.size(); ++i)
    out << (i ? "," : "") << layout.rows.sizes[i];
  out << "],\"items\":[";
  comma = false;
  for (const auto& item : node.children()) {
    const auto [p, s] = item->layout_bounds().value();
    out << (comma ? "," : "") << '[' << p.x << ',' << p.y << ',' << s.width << ',' << s.height << ']';
    comma = true;
  }
  out << "],\"clips\":[";
  comma = false;
  for (const auto& s : flow->slices) {
    if (!s.descendants.empty() || s.forced_after) throw std::runtime_error("unexpected forced/nested slice");
    out << (comma ? "," : "") << '[' << s.child_index << ',' << s.clip.origin.x << ',' << s.clip.origin.y
        << ',' << s.clip.size.width << ',' << s.clip.size.height << ',' << s.page_index << ',' << s.offset << ']';
    comma = true;
  }
  out << "],\"rects\":[";
  comma = false;
  if (prefix) paint(out, *prefix, comma);
  for (const auto& s : flow->slices) paint(out, *node.children().at(s.child_index), comma, &s);
  out << "]}";
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    out << '[';
    for (int id : {6, 8, 9, 12, 13}) {
      if (id != 6) out << ',';
      measure(id, out);
    }
    if (const auto* path = std::getenv("CGPUI_GRID_CLIP_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str() << ']').flush()) throw std::runtime_error("cannot save clipped fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

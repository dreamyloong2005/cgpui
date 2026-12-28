#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_fragment_wpt_panels.hpp"
#include "grid_fragment_wpt_nested.hpp"
#include "grid_test_support.hpp"
#include "grid_wpt_clip.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>

namespace {
using namespace cgpui;
using B = GridBreak;
using F = GridFragmentainer;

void measure(int id, const AnyElement& tree, std::ostream& out) {
  const auto& node = grid_test::grid_node(tree);
  const auto flow = layout_grid_fragment_flow(node, {}, {100, {}, F::column});
  if (!flow) throw std::runtime_error(std::to_string(id) + ": " + flow.error().message);
  const auto lines = flow->continuous.break_points(F::column);
  out << "{\"id\":" << id << ",\"columns\":" << flow->page_count << ",\"forced\":[";
  bool comma = false;
  for (std::size_t i = 1; i+1 < lines.size(); ++i) {
    if (lines[i] != B::force) continue;
    out << (comma ? "," : "") << i;
    comma = true;
  }
  out << "],\"rects\":[";
  comma = false;
  const auto rect = [&](const GridItemSlice& s, std::size_t page, float offset, float height) {
    if (!s.descendants.empty()) throw std::runtime_error("expected direct green item");
    out << (comma ? "," : "") << '[' << page << ',' << s.clip.origin.x << ',' << offset
        << ',' << s.clip.size.width << ',' << height << ']';
    comma = true;
  };
  for (const auto& s : flow->slices) {
    // A margin-only slice is not a green rectangle.
    PaintList ink;
    ink.push_clip(s.clip);
    node.children().at(s.child_index)->paint(ink);
    ink.pop_clip();
    if (ink.commands().size() != 1 || ink.commands().front().kind != PaintCommandKind::solid_rect)
      throw std::runtime_error("expected one painted item");
    const auto& command = ink.commands().front();
    const auto box = grid_wpt::clipped_fill(command);
    const auto color = command.solid_rect.color;
    if (color.r || color.g != rgb(0,128,0).g || color.b || color.a != 1 || !command.clip_rect ||
        box.origin.x != s.clip.origin.x || box.size.width != s.clip.size.width)
      throw std::runtime_error("unexpected green strip");
    if (box.size.height > 0) rect(s, s.page_index, s.offset + box.origin.y - s.clip.origin.y, box.size.height);
  }
  for (const auto& fill : flow->background_fills)
    rect(flow->slices.at(fill.slice_index), fill.page_index, fill.offset, fill.extent);
  out << "]}";
}
} // namespace

int main() {
  try {
    std::ostringstream result;
    result.precision(std::numeric_limits<float>::max_digits10);
    result << '[';
    for (const auto& panel : grid_break_panels::panels) {
      auto root = grid().w(50).grid_template(parse_grid_template(panel.tracks).value());
      for (const auto* item : panel.items) {
        if (!item) break;
        root = std::move(root).child(grid_break_panels::green().grid_placement(parse_grid_placement(item).value()));
      }
      if (panel.id != 1) result << ',';
      measure(panel.id, std::move(root).build(), result);
    }
    for (int id : {40,42,44,45,46,47,48}) measure(id, grid_break_panels::nested(id), result << ',');
    result << ']';
    if (const auto* path = std::getenv("CGPUI_GRID_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << result.str()).flush()) throw std::runtime_error("cannot write native Grid fragments");
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

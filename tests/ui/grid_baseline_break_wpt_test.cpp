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
constexpr auto green = rgb(0, 128, 0);

// With line-height:0 and no text, the one empty inline-block is the
// entire line. Let Grid measure it, align the items and choose the cuts.
auto block(float height, float span_height) {
  return div().h(height).bg(green)
      .child(div().h(span_height).flex_item({.inline_block=true}));
}

void bounds(std::ostream& out, Rect r) {
  out << '[' << r.origin.x << ',' << r.origin.y << ',' << r.size.width << ',' << r.size.height << ']';
}

void geometry(std::ostream& out, const GridElement& node, const GridLayout& layout) {
  const auto& items = node.children();
  // The two item heights and the inline-block heights have the same
  // difference. Testing paint alone would accept synthesized baselines.
  out << ",\"baseline\":" << node.block_baseline().value() << ",\"box\":";
  bounds(out, layout.content);
  for (const auto* axis : {&layout.rows, &layout.columns}) {
    out << (axis == &layout.rows ? ",\"rows\":[" : ",\"tracks\":[");
    for (std::size_t i = 0; i < axis->sizes.size(); ++i)
      out << (i ? "," : "") << '[' << axis->offsets.at(i) << ',' << axis->sizes[i] << ']';
    out << ']';
  }
  out << ",\"items\":[";
  for (std::size_t i = 0; i < items.size(); ++i)
    bounds(out << (i ? "," : ""), items[i]->layout_bounds().value());
  out << "],\"spans\":[";
  for (std::size_t i = 0; i < items.size(); ++i) {
    const auto& spans = dynamic_cast<const StyledElement&>(*items[i]).children();
    if (spans.size() != 1 || !spans.front()->flex_item().inline_block)
      throw std::runtime_error("expected one inline-block");
    bounds(out << (i ? "," : ""), spans.front()->layout_bounds().value());
  }
  out << ']';
}

void measure(std::ostream& out) {
  const auto tree = grid().w(50).grid_template(parse_grid_template(
      "align-items:baseline;grid-template-columns:auto auto").value())
      .child(block(150, 10)).child(block(200, 60)).build();
  const auto& node = grid_test::grid_node(tree);
  const auto flow = layout_grid_fragment_flow(node, {}, {100, {}, GridFragmentainer::column});
  if (!flow) throw std::runtime_error(flow.error().message);
  const auto points = flow->continuous.break_points(GridFragmentainer::column);
  if (points != std::vector(flow->continuous.rows.sizes.size()+1, GridBreak::automatic) ||
      !flow->background_fills.empty())
    throw std::runtime_error("unexpected break rules or extra backgrounds");
  out << "{\"id\":8,\"columns\":" << flow->page_count << ",\"extent\":" << flow->content_extent
      << ",\"overflow\":" << flow->overflow_extent << ",\"forced\":[]";
  geometry(out, node, flow->continuous);
  out << ",\"clips\":[";
  bool comma = false;
  for (const auto& s : flow->slices) {
    if (s.forced_after || !s.descendants.empty()) throw std::runtime_error("unexpected forced or nested slice");
    out << (comma ? "," : "") << '[' << s.child_index << ',' << s.clip.origin.x << ',' << s.clip.origin.y
        << ',' << s.clip.size.width << ',' << s.clip.size.height << ',' << s.page_index << ',' << s.offset << ']';
    comma = true;
  }
  out << "],\"rects\":[";
  comma = false;
  for (const auto& s : flow->slices) {
    const auto& item = *node.children().at(s.child_index);
    PaintList ink;
    ink.push_clip(s.clip);
    item.paint(ink);
    ink.pop_clip();
    if (ink.commands().size() != 1) throw std::runtime_error("expected one painted background");
    const auto& cmd = ink.commands().front();
    const auto c = cmd.solid_rect.color;
    const auto [p, size] = grid_wpt::clipped_fill(cmd);
    if (cmd.kind != PaintCommandKind::solid_rect || !cmd.clip_rect || c.r || c.g != green.g || c.b || c.a != 1)
      throw std::runtime_error("wrong clipped background");
    out << (comma ? "," : "") << '[' << s.page_index << ',' << p.x << ',' << s.offset + p.y - s.clip.origin.y
        << ',' << size.width << ',' << size.height << ']';
    comma = true;
  }
  out << "]}";
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    measure(out << '[');
    if (const auto* path = std::getenv("CGPUI_GRID_BASELINE_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str() << ']').flush()) throw std::runtime_error("cannot save baseline fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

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
constexpr GridBreaks avoid{.before = GridBreak::avoid};

// The host supplies one line box per full-width inline-block, with
// line-height:0 and the initial orphans/widows values (2/2).
AnyElement panel(int id) {
  if (id == 35 || id == 36) {
    auto spans = div().child(div().size(50, 30).flex_item({.inline_block=true}).bg(green))
                      .child(div().size(50, 70).flex_item({.inline_block=true}).bg(green));
    auto first = div().h(70).bg(green);
    if (id == 35)
      return grid().w(50).child(std::move(first)).child(std::move(spans).grid_breaks(avoid)).build();
    return grid().w(50).grid_template(parse_grid_template("grid-template-columns:0% 100%").value())
        .child(std::move(first).col_start(1).col_span(2))
        .child(div().grid_breaks(avoid)).child(std::move(spans)).build();
  }
  return grid().w(id == 37 ? 50 : 25)
      .child(div().h(id == 37 ? 50 : 150).bg(green))
      .child(div().h(id == 37 ? 40 : 110).bg(green))
      .child(div().bg(green).grid_breaks(avoid)
          .child(div().w_pct(100).h(60).flex_item({.inline_block=true}))).build();
}

void bounds(std::ostream& out, const Element& element) {
  const auto [p, s] = element.layout_bounds().value();
  out << '[' << p.x << ',' << p.y << ',' << s.width << ',' << s.height << ']';
}

void paint(std::ostream& out, const GridElement& node, const GridFragmentFlow& flow) {
  bool comma = false;
  for (const auto& slice : flow.slices) {
    if (slice.forced_after || !slice.descendants.empty())
      throw std::runtime_error("expected only natural direct cuts");
    const auto& item = dynamic_cast<const StyledElement&>(*node.children().at(slice.child_index));
    PaintList ink;
    ink.push_clip(slice.clip);
    item.paint(ink);
    ink.pop_clip();
    // In 035/036 the two green backgrounds belong to the actual spans.
    // The wrapper and the zero-width peer are both transparent.
    for (const auto& cmd : ink.commands()) {
      const auto color = cmd.solid_rect.color;
      if (cmd.kind != PaintCommandKind::solid_rect || !cmd.clip_rect ||
          color.r || color.g != green.g || color.b || color.a != 1)
        throw std::runtime_error("unexpected paint");
      const auto [p, s] = grid_wpt::clipped_fill(cmd);
      if (!s.width || !s.height) continue;
      out << (comma ? "," : "") << '[' << slice.page_index << ',' << p.x << ','
          << slice.offset + p.y - slice.clip.origin.y << ',' << s.width << ',' << s.height << ']';
      comma = true;
    }
  }
}

void measure(int id, std::ostream& out) {
  const auto tree = panel(id);
  const auto& node = grid_test::grid_node(tree);
  const auto flow = layout_grid_fragment_flow(node, {}, {100, {}, GridFragmentainer::column});
  if (!flow) throw std::runtime_error(std::to_string(id) + ": " + flow.error().message);
  const auto points = flow->continuous.break_points(GridFragmentainer::column);
  if (points.size() != flow->continuous.rows.sizes.size() + 1 || !flow->background_fills.empty())
    throw std::runtime_error("unexpected boundaries or background extensions");
  out << "{\"id\":" << id << ",\"columns\":" << flow->page_count << ",\"extent\":" << flow->content_extent;
  for (auto rule : {GridBreak::force, GridBreak::avoid}) {
    out << (rule == GridBreak::force ? ",\"forced\":[" : ",\"avoid\":[");
    bool comma = false;
    for (std::size_t i = 0; i < points.size(); ++i) {
      if (points[i] != rule) continue;
      out << (comma ? "," : "") << i;
      comma = true;
    }
    out << ']';
  }
  out << ",\"items\":[";
  const auto& items = node.children();
  for (std::size_t i = 0; i < items.size(); ++i)
    bounds(out << (i ? "," : ""), *items[i]);
  const auto& wrapper = dynamic_cast<const StyledElement&>(*items.back());
  if (wrapper.style().background_color.has_value() != (id >= 37))
    throw std::runtime_error("wrong inline wrapper background");
  out << "],\"spans\":[";
  for (std::size_t i = 0; i < wrapper.children().size(); ++i)
    bounds(out << (i ? "," : ""), *wrapper.children()[i]);
  out << "],\"clips\":[";
  bool comma = false;
  for (const auto& s : flow->slices) {
    out << (comma ? "," : "") << '[' << s.child_index << ',' << s.clip.origin.x << ',' << s.clip.origin.y
        << ',' << s.clip.size.width << ',' << s.clip.size.height << ',' << s.page_index << ',' << s.offset << ']';
    comma = true;
  }
  out << "],\"rects\":[";
  paint(out, node, *flow);
  out << "]}";
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    out << '[';
    for (int id : {35, 36, 37, 38}) {
      if (id != 35) out << ',';
      measure(id, out);
    }
    if (const auto* path = std::getenv("CGPUI_GRID_AVOID_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str() << ']').flush()) throw std::runtime_error("cannot save Grid avoid fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

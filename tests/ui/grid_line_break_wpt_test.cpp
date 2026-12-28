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
using F = GridFragmentainer;

auto green() { return div().bg(rgb(0, 128, 0)); }

// In these line-height:0 panels each full-width atomic inline occupies
// one line of its own. The host supplies the line boxes, never a cut.
auto lines(float width, float first, float last) {
  return green().child(div().size(width, first).flex_item({.inline_block=true}))
                .child(div().size(width, last).flex_item({.inline_block=true}));
}

AnyElement panel(int id) {
  if (id <= 15) {
    const char* row = id == 10 ? "minmax(min-content, 10px)" : id == 11 ? "auto" :
                      id == 12 ? "1fr" : id == 13 ? "minmax(0, auto)" : "minmax(0, 1fr)";
    return grid().w(50).grid_template(parse_grid_template(std::string("grid-template-rows:") + row).value())
        .child(lines(50, 50, 100)).build();
  }
  if (id == 19)
    return grid().w(50).grid_template(parse_grid_template("grid-template-rows:auto 70px").value())
        .child(lines(50, 80, 30)).child(green()).build();
  if (id == 21)
    return grid().w(50).grid_template(parse_grid_template("grid-template-columns:25px 25px").value())
        .child(green()).child(lines(25, 80, 100)).build();
  if (id == 23 || id == 24) {
    auto peer = lines(25, 60, 60);
    if (id == 24) peer = std::move(peer).align_self(GridAlign::end);
    return grid().w(50).grid_template(parse_grid_template(
        "grid-template-columns:25px 25px;grid-template-rows:auto 40px").value())
        .child(lines(25, 80, 50)).child(std::move(peer))
        .child(green().col_start(1).col_span(2)).build();
  }
  if (id == 25)
    return grid().w(50).grid_template(parse_grid_template("grid-template-areas:'a b' 'c c'").value())
        .child(lines(25, 80, 50).grid_area("b")).child(green().grid_area("c").h(40))
        .child(lines(25, 60, 60).grid_area("a")).build();
  return grid().w(25).child(id == 30 ? lines(25, 80, 90) : lines(25, 90, 80))
      .child(green().h(id == 30 ? 80 : 30).grid_breaks({.inside=GridBreak::avoid}))
      .child(green().h(id == 30 ? 120 : 170)).build();
}

void measure(int id, std::ostream& out) {
  const auto tree = panel(id);
  const auto& node = grid_test::grid_node(tree);
  const auto flow = layout_grid_fragment_flow(node, {}, {100, {}, F::column});
  if (!flow) throw std::runtime_error(std::to_string(id) + ": " + flow.error().message);
  const auto& rows = flow->continuous.rows.sizes;
  const auto points = flow->continuous.break_points(F::column);
  if (points.size() != rows.size() + 1) throw std::runtime_error("missing row boundaries");
  out << "{\"id\":" << id << ",\"columns\":" << flow->page_count << ",\"extent\":" << flow->content_extent
      << ",\"overflow\":" << flow->overflow_extent << ",\"rows\":[";
  for (std::size_t i = 0; i < rows.size(); ++i) out << (i ? "," : "") << rows[i];
  out << "],\"forced\":[";
  bool comma = false;
  for (std::size_t i = 0; i < points.size(); ++i) {
    if (points[i] != GridBreak::force) continue;
    out << (comma ? "," : "") << i;
    comma = true;
  }
  out << "],\"forced_slices\":[";
  comma = false;
  for (std::size_t i = 0; i < flow->slices.size(); ++i) {
    if (!flow->slices[i].forced_after) continue;
    out << (comma ? "," : "") << i;
    comma = true;
  }
  out << "],\"sources\":[";
  comma = false;
  for (const auto& s : flow->slices) {
    if (!s.descendants.empty()) throw std::runtime_error("expected direct line item");
    out << (comma ? "," : "") << '[' << s.child_index << ',' << s.clip.origin.y << ',' << s.clip.size.height << ']';
    comma = true;
  }
  const auto rect = [&](const GridItemSlice& s, std::size_t page, float offset, float height) {
    out << (comma ? "," : "") << '[' << page << ',' << s.clip.origin.x << ',' << offset
        << ',' << s.clip.size.width << ',' << height << ']';
    comma = true;
  };
  out << "],\"rects\":[";
  comma = false;
  for (const auto& s : flow->slices) {
    PaintList ink;
    ink.push_clip(s.clip);
    node.children().at(s.child_index)->paint(ink);
    ink.pop_clip();
    if (ink.commands().size() != 1) throw std::runtime_error("expected one item background");
    const auto& cmd = ink.commands().front();
    const auto color = cmd.solid_rect.color;
    const auto box = grid_wpt::clipped_fill(cmd);
    if (cmd.kind != PaintCommandKind::solid_rect || !cmd.clip_rect ||
        color.r || color.g != rgb(0, 128, 0).g || color.b || color.a != 1 ||
        box.origin.x != s.clip.origin.x || box.origin.y != s.clip.origin.y ||
        box.size.width != s.clip.size.width || box.size.height != s.clip.size.height)
      throw std::runtime_error("unexpected clipped item paint");
    rect(s, s.page_index, s.offset, box.size.height);
  }
  out << "],\"fills\":[";
  comma = false;
  for (const auto& fill : flow->background_fills)
    rect(flow->slices.at(fill.slice_index), fill.page_index, fill.offset, fill.extent);
  out << "]}";
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    out << '[';
    for (int id : {10, 11, 12, 13, 15, 19, 21, 23, 24, 25, 30, 31}) {
      if (id != 10) out << ',';
      measure(id, out);
    }
    if (const auto* path = std::getenv("CGPUI_GRID_LINE_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str() << ']').flush()) throw std::runtime_error("cannot save Grid line fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

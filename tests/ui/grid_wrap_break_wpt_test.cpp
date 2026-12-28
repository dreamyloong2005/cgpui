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
constexpr auto green = rgb(0, 128, 0);

auto lines(float width, std::initializer_list<float> heights) {
  auto item = div().bg(green);
  for (float h : heights)
    item = std::move(item).child(div().size(width, h).flex_item({.inline_block=true}));
  return item;
}

AnyElement panel(int id) {
  if (id == 20) {
    // The element host supplies the multicolumn parent's inherited value.
    // No rule or artificial boundary is assigned to the line boxes.
    const auto parent = parse_grid_placement("orphans:1");
    if (!parent) throw std::runtime_error("020: " + parent.error().message);
    return grid().w(25).grid_breaks(parent->breaks)
        .grid_template(parse_grid_template("grid-template-rows:auto auto 170px").value())
        .child(lines(25, {80, 30})).child(lines(25, {60, 30})).child(div().bg(green)).build();
  }
  return grid().w(25).grid_template(parse_grid_template(
      "grid-template-columns:12.5px 12.5px;grid-template-rows:auto 140px").value())
      .child(div().bg(green)).child(lines(12.5F, {60, 60, 60}))
      .child(div().bg(green).grid_placement(parse_grid_placement("grid-column:1 / span 2").value())).build();
}

void geometry(std::ostream& out, const GridElement& node, const GridLayout& layout) {
  out << ",\"orphans\":" << layout.container_breaks.orphans.value_or(2)
      << ",\"widows\":" << layout.container_breaks.widows.value_or(2);
  for (const auto* axis : {&layout.rows, &layout.columns}) {
    out << (axis == &layout.rows ? ",\"rows\":[" : ",\"tracks\":[");
    for (std::size_t i = 0; i < axis->sizes.size(); ++i) out << (i ? "," : "") << axis->sizes[i];
    out << ']';
  }
  out << ",\"items\":[";
  const auto& items = node.children();
  for (std::size_t i = 0; i < items.size(); ++i) {
    const auto [p, s] = items[i]->layout_bounds().value();
    out << (i ? "," : "") << '[' << p.x << ',' << p.y << ',' << s.width << ',' << s.height << ']';
  }
  out << "],\"lines\":[";
  bool comma = false;
  for (std::size_t i = 0; i < items.size(); ++i) {
    for (const auto& line : dynamic_cast<const StyledElement&>(*items[i]).children()) {
      if (!line->flex_item().inline_block) throw std::runtime_error("expected an atomic inline");
      const auto [p, s] = line->layout_bounds().value();
      out << (comma ? "," : "") << '[' << i << ',' << p.x << ',' << p.y << ',' << s.width << ',' << s.height << ']';
      comma = true;
    }
  }
  out << ']';
}

void measure(int id, std::ostream& out) {
  const auto tree = panel(id);
  const auto& node = grid_test::grid_node(tree);
  const auto flow = layout_grid_fragment_flow(node, {}, {100, {}, F::column});
  if (!flow) throw std::runtime_error(std::to_string(id) + ": " + flow.error().message);
  const auto points = flow->continuous.break_points(F::column);
  if (points != std::vector(flow->continuous.rows.sizes.size()+1, GridBreak::automatic))
    throw std::runtime_error("expected automatic row boundaries");
  out << "{\"id\":" << id << ",\"columns\":" << flow->page_count << ",\"extent\":" << flow->content_extent
      << ",\"overflow\":" << flow->overflow_extent;
  geometry(out, node, flow->continuous);
  bool comma = false;
  // Keep each fill tied to the actual source slice, even when the fill
  // continues into a later column than its stretched peer's last clip.
  const auto emit = [&](const GridItemSlice& slice, std::size_t page, float y, float h) {
    out << (comma ? "," : "") << '[' << slice.child_index << ',' << slice.clip.origin.y << ',' << page
        << ',' << slice.clip.origin.x << ',' << y << ',' << slice.clip.size.width << ',' << h << ']';
    comma = true;
  };
  out << ",\"rects\":[";
  for (const auto& s : flow->slices) {
    if (s.forced_after || !s.descendants.empty()) throw std::runtime_error("unexpected forced or nested slice");
    const auto& item = *node.children().at(s.child_index);
    PaintList ink;
    ink.push_clip(s.clip);
    item.paint(ink);
    ink.pop_clip();
    if (ink.commands().size() != 1) throw std::runtime_error("expected one painted background");
    const auto& cmd = ink.commands().front();
    const auto c = cmd.solid_rect.color;
    const auto [p, size] = grid_wpt::clipped_fill(cmd);
    if (cmd.kind != PaintCommandKind::solid_rect || !cmd.clip_rect || c.r || c.g != green.g || c.b || c.a != 1 ||
        p.x != s.clip.origin.x || p.y != s.clip.origin.y || size.width != s.clip.size.width ||
        size.height != s.clip.size.height)
      throw std::runtime_error("wrong clipped background");
    emit(s, s.page_index, s.offset, size.height);
  }
  out << "],\"fills\":[";
  comma = false;
  for (const auto& fill : flow->background_fills)
    emit(flow->slices.at(fill.slice_index), fill.page_index, fill.offset, fill.extent);
  out << "]}";
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    out << '[';
    measure(20, out);
    out << ',';
    measure(22, out);
    if (const auto* path = std::getenv("CGPUI_GRID_WRAP_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str() << ']').flush()) throw std::runtime_error("cannot save wrapped fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

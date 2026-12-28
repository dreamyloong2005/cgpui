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

// CSS Break grid-item-fragmentation-014, -016, -017. Each transparent,
// full-width inline-block occupies one line. Only its parent paints.
AnyElement panel(int id) {
  const char* track = id == 14 ? "minmax(0, auto)" : id == 16 ? "minmax(0, 1fr)" : "200px";
  auto root = grid().w(50).grid_template(
      parse_grid_template(std::string("grid-template-rows:") + track).value());
  if (id != 17) root = std::move(root).h(200);
  auto stack = div().bg(green);
  for (float h : {50, 100, 100})
    stack = std::move(stack).child(div().size(50, h).flex_item({.inline_block=true}));
  return std::move(root).child(std::move(stack)).build();
}

void bounds(std::ostream& out, const Rect& r) {
  out << r.origin.x << ',' << r.origin.y << ',' << r.size.width << ',' << r.size.height;
}

void geometry(std::ostream& out, const GridElement& node, const GridLayout& layout) {
  // Different inputs with the same used track must remain distinguishable.
  const auto& track = node.grid_template().rows.at(0);
  using K = GridTrack::Kind;
  const bool ranged = track.kind == K::minmax && track.minimum == K::pixels && !track.lower;
  const bool flexible = ranged && track.maximum == K::fraction && track.value == 1;
  const bool automatic = ranged && track.maximum == K::automatic;
  if (!flexible && !automatic && track.kind != K::pixels)
    throw std::runtime_error("unexpected rigid track");
  if (node.children().size() != 1 || layout.rows.sizes.size() != 1 ||
      layout.break_points(GridFragmentainer::column) != std::vector(2, GridBreak::automatic))
    throw std::runtime_error("unexpected Grid item, track or break");
  const auto& item = dynamic_cast<const StyledElement&>(*node.children().front());
  out << ",\"track\":" << (automatic ? 0 : flexible ? 1 : track.value)
      << ",\"specified_height\":" << node.style().preferred_size.height
      << ",\"size\":[" << layout.content.size.width << ',' << layout.content.size.height
      << "],\"rows\":[[" << layout.rows.offsets.at(0) << ',' << layout.rows.sizes.front() << "]]";
  bounds(out << ",\"item\":[", item.layout_bounds().value());
  out << "],\"lines\":[";
  bool comma = false;
  for (const auto& child : item.children()) {
    if (!child->flex_item().inline_block) throw std::runtime_error("expected an atomic line");
    bounds(out << (comma ? "," : "") << '[', child->layout_bounds().value());
    out << ']';
    comma = true;
  }
  out << ']';
}

int pigment(Color c) {
  if (c.a == 1 && !c.r && c.g == green.g && !c.b) return 1;
  throw std::runtime_error("unexpected item background color");
}

void fragments(std::ostream& out, const GridElement& node, const GridFragmentFlow& flow) {
  out << ",\"clips\":[";
  for (std::size_t i = 0; i < flow.slices.size(); ++i) {
    const auto& s = flow.slices[i];
    if (s.forced_after || !s.descendants.empty()) throw std::runtime_error("unexpected line cut");
    out << (i ? "," : "") << '[' << s.child_index << ",-1,";
    bounds(out, s.clip);
    out << ',' << s.page_index << ',' << s.offset << ']';
  }
  out << "],\"fills\":[";
  bool comma = false;
  for (const auto& f : flow.background_fills) {
    const auto& owner = *node.children().at(flow.slices.at(f.slice_index).child_index);
    const auto paint = dynamic_cast<const StyledElement&>(owner).style().background_color.value();
    out << (comma ? "," : "") << '[' << f.slice_index << ',' << f.page_index << ','
        << f.offset << ',' << f.extent << ',' << pigment(paint) << ']';
    comma = true;
  }
  out << "],\"rects\":[";
  comma = false;
  for (std::size_t i = 0; i < flow.slices.size(); ++i) {
    const auto& s = flow.slices[i];
    PaintList ink;
    const auto painted = paint_grid_fragment_slice(node, s, ink);
    if (!painted) throw std::runtime_error(painted.error().message);
    for (const auto& cmd : ink.commands()) {
      if (cmd.kind != PaintCommandKind::solid_rect || !cmd.clip_rect)
        throw std::runtime_error("expected clipped solid paint");
      const auto [p, size] = grid_wpt::clipped_fill(cmd);
      if (!size.width || !size.height) continue;
      out << (comma ? "," : "") << '[' << i << ',' << s.page_index << ',' << p.x << ','
          << s.offset + p.y - s.clip.origin.y << ',' << size.width << ',' << size.height << ','
          << pigment(cmd.solid_rect.color) << ']';
      comma = true;
    }
  }
  out << ']';
}

void measure(int id, std::ostream& out) {
  const auto tree = panel(id);
  const auto& node = grid_test::grid_node(tree);
  const auto flow = layout_grid_fragment_flow(node, {}, {100, {}, GridFragmentainer::column});
  if (!flow) throw std::runtime_error(flow.error().message);
  out << "{\"id\":" << id << ",\"columns\":" << flow->page_count << ",\"extent\":" << flow->content_extent
      << ",\"overflow\":" << flow->overflow_extent << ",\"page\":100";
  geometry(out, node, flow->continuous);
  fragments(out, node, *flow);
  out << '}';
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    for (int id : {14, 16, 17}) measure(id, out << (id == 14 ? '[' : ','));
    if (const auto* path = std::getenv("CGPUI_GRID_RIGID_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str() << ']').flush()) throw std::runtime_error("cannot save rigid Grid fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

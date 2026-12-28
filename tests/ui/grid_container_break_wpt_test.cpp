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
constexpr Color green = rgb(0, 128, 0);

// The Grid itself owns the background, including when it has no children.
AnyElement container(int id, float width) {
  auto g = grid().w(width).bg(green);
  if (id == 1) return std::move(g).h(200).build();
  if (id == 2) return std::move(g).grid_template(parse_grid_template("grid-template-rows:200px").value()).build();
  if (id == 3) return std::move(g).h(100).grid_breaks({.inside=B::avoid}).build();
  if (id == 4) return std::move(g).h(300).grid_breaks({.before=B::column}).build();
  if (id == 5) return std::move(g).h(50).grid_breaks({.after=B::column}).build();
  auto peers = std::move(g).h(50).grid_template(parse_grid_template("grid-template-columns:auto auto").value());
  if (id == 10)
    return std::move(peers).child(div()).child(div().grid_breaks({.before=B::column})).build();
  return std::move(peers).child(div().grid_breaks({.after=B::column})).child(div()).build();
}

using Fills = std::vector<std::pair<int, Rect>>;
struct Host {
  float width;
  int column = 0;
  float y = 0;
  Fills grids, blocks;

  void advance() { ++column; y = 0; }

  void paint(const Element& node, Fills& fills, std::optional<Rect> clip = {}) const {
    PaintList list;
    if (clip) list.push_clip(*clip);
    node.paint(list);
    if (clip) list.pop_clip();
    if (list.commands().size() != 1) throw std::runtime_error("expected one background");
    const auto& cmd = list.commands().front();
    const auto c = cmd.solid_rect.color;
    if (cmd.kind != PaintCommandKind::solid_rect || c.r || c.g != green.g || c.b || c.a != 1 ||
        cmd.clip_rect.has_value() != clip.has_value())
      throw std::runtime_error("expected green paint with the host clip");
    auto rect = grid_wpt::clipped_fill(cmd);
    rect.origin.x -= column * width;
    fills.emplace_back(column, rect);
  }

  void block(bool overflow = false) {
    auto box = overflow ? div().size(width, 50).child(div().size(width, 100).bg(green)).build()
                        : div().size(width, 50).bg(green).build();
    const auto size = box->layout({}).size;
    if (y + size.height > 100) advance();
    box->place_layout({{width * column, y}, size});
    paint(*box, blocks);
    y += size.height; // The overflowing child paints but doesn't advance the flow.
  }
};

void emit(std::ostream& out, const Fills& fills) {
  bool comma = false;
  for (const auto& [column, r] : fills) {
    out << (comma ? "," : "") << '[' << column << ',' << r.origin.x << ',' << r.origin.y
        << ',' << r.size.width << ',' << r.size.height << ']';
    comma = true;
  }
}

void measure(int id, std::ostream& out) {
  Host host{id == 4 ? 25.F : 50.F};
  if (id == 3 || id == 4) host.block(true);
  if (id == 10) host.block();
  const auto tree = container(id, host.width);
  const auto state = grid_test::grid_node(tree).layout_grid({});
  const auto points = state.break_points(F::column);
  if (points.size() != state.rows.sizes.size() + 1)
    throw std::runtime_error("missing container break points");
  // With no tracks the two edges share one line. Use the declared side
  // to disambiguate that line; otherwise use the propagated peer breaks.
  const auto rules = state.container_breaks;
  const bool before = points.size() == 1 ? rules.before == B::column : points.at(0) == B::force;
  const bool after = points.size() == 1 ? rules.after == B::column : points.back() == B::force;
  if ((points.size() == 1 && (points.front() == B::force) != (before || after)) ||
      state.row_breaks != std::vector(points.size(), B::automatic))
    throw std::runtime_error("wrong container edge or fragmentation target");
  if (before) host.advance();
  const auto parts = state.fragments(100, 100 - host.y, F::column).value();
  float consumed = 0;
  for (std::size_t i = 0; i < parts.size(); ++i) {
    if (i) host.advance();
    const auto& clip = parts[i].clip;
    if (parts[i].block_offset != consumed || clip.origin.y != consumed || parts[i].forced_after)
      throw std::runtime_error("unexpected container source cut");
    consumed += clip.size.height;
    if (parts[i].remaining != state.content.size.height - consumed)
      throw std::runtime_error("wrong container remainder");
    if (!clip.size.height) continue;
    const float x = host.column * host.width;
    tree->place_layout({{x, host.y - clip.origin.y}, state.box.size});
    host.paint(*tree, host.grids, Rect{{x + clip.origin.x, host.y}, clip.size});
    host.y += clip.size.height;
  }
  if (after) host.advance();
  if (id == 5) host.block(true);
  if (id == 10 || id == 11) host.block();
  if (id == 11) host.block();
  if (host.grids.empty() || consumed != state.content.size.height)
    throw std::runtime_error("missing container fragments");
  out << "{\"id\":" << id << ",\"columns\":" << host.column + 1
      << ",\"rows\":" << state.rows.sizes.size() << ",\"forced\":[";
  if (before) out << '0';
  if (after) out << (before ? ",1" : "1");
  out << "],\"avoid\":" << std::boolalpha << (rules.inside == B::avoid)
      << ",\"deferred\":" << !parts.front().clip.size.height << ",\"rects\":[";
  emit(out, host.grids);
  out << "],\"blocks\":[";
  emit(out, host.blocks);
  out << "]}";
}
} // namespace

int main() {
  try {
    std::ostringstream out;
    out.precision(std::numeric_limits<float>::max_digits10);
    out << '[';
    for (int id : {1, 2, 3, 4, 5, 10, 11}) {
      if (id != 1) out << ',';
      measure(id, out);
    }
    if (const auto* path = std::getenv("CGPUI_GRID_CONTAINER_BREAK_RESULT")) {
      std::ofstream file(path);
      if (!(file << out.str() << ']').flush()) throw std::runtime_error("cannot save container fragments");
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

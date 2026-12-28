#pragma once

#include "flex_wpt_crash_document.hpp"
#include "flex_wpt_crash_events.hpp"

namespace flex_wpt {
namespace crash_detail {

struct Program {
  cgpui::FlexElement* parent = nullptr;
  cgpui::Element* victim = nullptr;
  std::size_t visited = 0, text_runs = 0;
  int layouts = 0, removals = 0;
  Events events;

  cgpui::AnyElement read(std::istream& in, int depth = 0) {
    using namespace cgpui;
    int count;
    auto b = read_box(in, visited++, depth, count);
    const auto op = events.host(in, b);
    int remove;
    std::string text;
    if (!(in >> remove >> text) || remove < -1 || remove >= count)
      throw std::runtime_error("invalid crash node");
    AnyElement node;
    if (b.flex) {
      auto flex = std::make_unique<FlexElement>(b.css);
      flex->set_box_style(b.style);
      if (text.starts_with('+')) {
        flex->append_text(css_detail::decode(text.substr(1)));
        if (flex->children().size() != 1) throw std::runtime_error("missing anonymous item");
        ++text_runs;
        text = "-";
      }
      for (int i = 0; i < count; ++i) {
        auto child = read(in, depth + 1);
        if (i == remove) {
          if (victim) throw std::runtime_error("multiple removal targets");
          parent = flex.get();
          victim = child.get();
        }
        flex->append_child(std::move(child));
      }
      if (text != "-") {
        flex->append_text(css_detail::decode(text));
        ++text_runs;
      }
      node = flex_control(b, std::move(flex));
    } else {
      if (!depth && !b.block_host) throw std::runtime_error("missing flex or block host");
      if (remove >= 0 || (text != "-" && op != "@move-first")) throw std::runtime_error("unexpected block text");
      if (op == "@move-first") ++text_runs;
      if (!b.text.values.empty()) {
        if (count) throw std::runtime_error("mixed block content");
        if (op == "@unbreakable") node = word_block(b);
        else node = std::make_unique<grid_wpt::AhemBox>(measured_text(b.text), b.style);
        ++text_runs;
      } else {
        auto block = std::make_unique<StyledElement>(b.style);
        for (int i = 0; i < count; ++i) block->children().push_back(read(in, depth + 1));
        node = std::move(block);
      }
    }
    apply_box(*node, b);
    events.bind(*node, b, op, text);
    return node;
  }

  void erase() {
    auto children = parent->children();
    const auto found = std::ranges::find_if(children, [&](const auto& p) { return p.get() == victim; });
    if (found == children.end()) throw std::runtime_error("missing removal target");
    const auto count = children.size();
    auto detached = parent->remove_child(static_cast<std::size_t>(found - children.begin()));
    if (detached.get() != victim || parent->children().size() + 1 != count)
      throw std::runtime_error("failed to remove original child");
    ++removals;
  }
  void layout(const cgpui::Element& tree, cgpui::LayoutInput input) {
    const auto size = tree.layout(input).size;
    if (!std::isfinite(size.width) || !std::isfinite(size.height) || size.width < 0 || size.height < 0)
      throw std::runtime_error("invalid native root size");
    events.paint_if_needed(tree);
    ++layouts;
  }
};

} // namespace crash_detail

inline std::string crash_query(std::string_view request) {
  std::istringstream in{std::string(request)};
  const auto input = parent_constraints(in);
  if ((in >> std::ws).peek() == '@') return crash_detail::document(in, input);
  crash_detail::Program program;
  auto tree = program.read(in);
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra crash input");
  program.layout(*tree, input);
  if (program.victim || program.events.move.parent) {
    if (program.victim) program.erase();
    else program.events.move.append_to_same_parent();
    program.layout(*tree, input);
  }
  program.events.check();
  return std::to_string(program.visited) + " " + std::to_string(program.text_runs) +
         " " + std::to_string(program.layouts) + " " + std::to_string(program.removals) + program.events.completed;
}

} // namespace flex_wpt

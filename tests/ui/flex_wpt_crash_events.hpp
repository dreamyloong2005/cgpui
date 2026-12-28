#pragma once

#include "flex_wpt_crash_inline.hpp"
#include "flex_wpt_crash_hosts.hpp"
#include "flex_wpt_crash_gutter.hpp"
#include "cgpui/ui/flex_scroll.hpp"
#include "cgpui/ui/scroll.hpp"

namespace flex_wpt::crash_detail {

struct Events {
  Gutter gutter;
  SpanMove move;
  cgpui::ButtonElement* button = nullptr;
  cgpui::Element* scroller = nullptr;
  std::string completed;
  bool paint_hosts = false;

  std::string host(std::istream& in, Box& b) {
    if ((in >> std::ws).peek() != '@') return {};
    std::string op;
    in >> op;
    if (op == "@gutter-x" || op == "@gutter-both") {
      gutter.prepare(b, op == "@gutter-both");
      paint_hosts = true;
      return op;
    }
    if (op == "@button" && b.form.button && b.flex) return op;
    if (op == "@span" && !b.flex) {
      b.item.inline_block = true;
      return op;
    }
    if (op == "@unbreakable" && !b.text.values.empty()) return op;
    if (op == "@scroll-auto" &&
        b.placement.scrollable_x.value_or(false) && b.placement.scrollable_y.value_or(false)) {
      b.style.overflow = cgpui::Overflow::hidden; // Clip the native overlay scrollport.
      return op;
    }
    if (op == "@orthogonal" || op == "@move-first") {
      float em;
      if (!(in >> em) || !(em > 0 && em < 256)) throw std::runtime_error("invalid Ahem size");
      b.style = b.style.with_font({.family="Ahem"}).with_font_size(em);
      if (op == "@orthogonal" && (!b.flex || b.css.writing_mode != cgpui::FlexWritingMode::vertical_rl))
        throw std::runtime_error("expected vertical flex");
      return op;
    }
    read_host(in, b, op);
    paint_hosts = true;
    return op;
  }

  void bind(cgpui::Element& node, const Box& b, const std::string& op, const std::string& text) {
    if (op.starts_with("@gutter-")) gutter.target = &node;
    if (op == "@button") button = &dynamic_cast<cgpui::ButtonElement&>(node);
    if (op == "@span") move.target = &node;
    if (op == "@move-first") move.attach(dynamic_cast<cgpui::StyledElement&>(node), text, b.style.font_size);
    if (op == "@scroll-auto") {
      if (scroller) throw std::runtime_error("multiple scroll targets");
      scroller = &node;
      paint_hosts = true;
    }
  }

  void paint_if_needed(const cgpui::Element& tree) const {
    if (!paint_hosts) return;
    cgpui::PaintList paint;
    tree.paint(paint);
  }

  void check() {
    completed += gutter.check();
    using namespace cgpui;
    if (button) {
      auto& flex = dynamic_cast<FlexElement&>(*button->child());
      if (!flex.layout_bounds() || flex.children().size() != 1 || flex.css_style()->direction != FlexFlow::column ||
          flex.css_style()->wrap != FlexWrap::wrap || !flex.children().front()->layout_bounds())
        throw std::runtime_error("missing wrapped button content");
      completed += " button";
    }
    if (move.parent) {
      move.verify();
      completed += " move-first";
    }
    if (!scroller) return;
    const auto metrics = css_detail::checked(flex_scroll_metrics(*scroller));
    ScrollState state;
    state.set_viewport_size(metrics.client);
    state.set_content_size(metrics.scroll);
    const auto& children = dynamic_cast<StyledElement&>(*scroller).children();
    if (!state.can_scroll_x() || children.size() != 2 || !children.back()->layout_bounds() ||
        children.back()->position() != Position::absolute)
      throw std::runtime_error("missing horizontal overflow or positioned descendant");
    completed += " scroll-auto";
  }
};

} // namespace flex_wpt::crash_detail

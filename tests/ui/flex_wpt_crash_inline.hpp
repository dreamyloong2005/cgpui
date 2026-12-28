#pragma once

#include "flex_wpt_boxes.hpp"
#include "cgpui/ui/grid_text.hpp"

namespace flex_wpt::crash_detail {

// Use one continuous inline run for the single unbreakable word. A
// size-constrained border box alone would hide its scrollable ink extent.
inline cgpui::AnyElement word_block(const Box& b) {
  using namespace cgpui;
  const auto word = ascii_run(b.text, "text_char_");
  if (word.empty() || word.find(' ') != std::string::npos)
    throw std::runtime_error("expected one unbreakable word");
  auto block = std::make_unique<StyledElement>(b.style);
  const auto font = Style{}.with_font({.family=ascii_run(b.text, "text_family_")})
                           .with_font_size(b.text.get("text_em"));
  auto label = std::make_unique<LabelElement>(word, font);
  label->set_flex_item({.inline_block=true});
  block->children().push_back(std::move(label));
  return block;
}

struct SpanMove {
  cgpui::StyledElement* parent = nullptr;
  cgpui::Element* target = nullptr;

  void attach(cgpui::StyledElement& owner, const std::string& encoded, float em) {
    using namespace cgpui;
    auto& children = owner.children();
    if (parent || !target || children.size() != 1 || children.front().get() != target ||
        !owner.flex_item().zeros.min_height ||
        owner.grid_placement().writing_mode != GridWritingMode::horizontal_tb)
      throw std::runtime_error("invalid orthogonal move target");
    const auto word = grid_anonymous_text(css_detail::decode(encoded));
    if (word.empty() || word.find(' ') != std::string::npos) throw std::runtime_error("expected one Ahem word");
    const auto advance = static_cast<float>(word.size()) * em;
    grid_wpt::Box run;
    run.values = {{"word_0", advance}, {"line_height", em}, {"space_width", em},
                  {"max_content", advance}, {"min_content", advance}};
    auto label = std::make_unique<grid_wpt::AhemBox>(measured_text(run), Style{});
    label->set_flex_item({.inline_block=true});
    children.push_back(std::move(label));
    parent = &owner;
  }

  void append_to_same_parent() {
    auto& children = parent->children();
    if (children.front().get() != target || !target->layout_bounds() || !children.back()->layout_bounds())
      throw std::runtime_error("span moved before forced layout");
    auto span = std::move(children.front());
    children.erase(children.begin());
    children.push_back(std::move(span));
  }

  void verify() const {
    const auto& children = parent->children();
    if (children.back().get() != target || !target->layout_bounds() || !children.front()->layout_bounds() ||
        target->layout_bounds()->origin.x <= children.front()->layout_bounds()->origin.x)
      throw std::runtime_error("missing retained inline reflow");
  }
};

} // namespace flex_wpt::crash_detail

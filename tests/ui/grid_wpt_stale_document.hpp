#pragma once

#include "grid_wpt_paint.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_tree.hpp"
#include "cgpui/ui/text_model.hpp"

namespace grid_wpt::stale {

// The caption is the first editable text in designMode. Paint it as part
// of the document, not an invariant header outside the comparison.
class Caption final : public cgpui::Element {
 public:
  explicit Caption(const cgpui::TextModel& text) : text_(text) {}

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    const auto size = cgpui::measure_text(text_.text(), {}, 16).logical_size;
    if (!(size.height > 0 && size.width <= input.constraints.max_size.width))
      throw std::runtime_error("unexpected wrapping in keyboard caption");
    set_layout_bounds({{8, 16}, size});
    return {.origin={8, 16}, .size=size};
  }

  void paint(cgpui::PaintList& list) const override {
    auto p = layout_bounds().value().origin;
    const float space = cgpui::measure_text(" ", {}, 16).logical_size.width;
    std::istringstream words{std::string(text_.text())};
    std::string word;
    while (words >> word) {
      const auto size = cgpui::measure_text(word, {}, 16).logical_size;
      list.fill_text({p, size}, {}, word, {}, 16);
      p.x += size.width + space;
    }
  }

 private:
  const cgpui::TextModel& text_;
};

class Document {
 public:
  Document(cgpui::ElementTree& tree, const Request& r, cgpui::TextModel& text)
      : tree_(tree), embed_(!r.boxes.front().get("plaintext")) {
    using namespace cgpui;
    const auto root = tree_.root_id();
    caption_ = tree_.append_child(root, std::make_unique<Caption>(text));
    auto grid = std::make_unique<GridElement>(checked(parse_grid_template(r.css, r.context)));
    if (embed_) {
      // Unavailable embed: transparent replaced box, CSS default object size.
      auto object = std::make_unique<StyledElement>(Style{}.with_preferred_size({300, 150}));
      object->set_position(Position::absolute);
      grid->children().push_back(std::move(object));
    }
    grid_ = tree_.append_child(root, std::move(grid));
    if (r.boxes.front().get("highlight")) append_highlight(r.boxes.front());
    flush();
  }

  void append_highlight(const Box& b) {
    // An empty inline sibling. A delay without animation-name is inert.
    if (!embed_ || highlight_.value || !(b.get("delay_seconds") > 0))
      throw std::runtime_error("invalid keyboard highlight");
    highlight_ = tree_.append_child(tree_.root_id(), std::make_unique<cgpui::StyledElement>(cgpui::Style{}));
    if (tree_.parent(highlight_) != tree_.root_id()) throw std::runtime_error("lost keyboard sibling");
  }

  void flush() const {
    using namespace cgpui;
    LayoutInput input{.constraints={.max_size={784, 584}}};
    auto& grid = dynamic_cast<GridElement&>(*tree_.get(grid_));
    const auto caption = tree_.get(caption_)->layout(input);
    const auto layout = grid.layout_grid(input);
    grid.offset_layout({8, caption.origin.y + caption.size.height + 16});
    if (highlight_.value) (void)tree_.get(highlight_)->layout(input);
    if (tree_.children(tree_.root_id()).size() != (highlight_.value ? 3 : 2) ||
        grid.children().size() != static_cast<std::size_t>(embed_) ||
        !layout.columns.sizes.empty() || !layout.rows.sizes.empty() ||
        layout.box.size.width != 784 || layout.box.size.height != 0)
      throw std::runtime_error("unexpected in-flow item in empty Grid after edit");
    if (embed_) {
      const auto bounds = grid.children().front()->layout_bounds();
      if (!bounds || bounds->size.width != 300 || bounds->size.height != 150 ||
          bounds->origin.x != 8 || bounds->origin.y != grid.layout_bounds()->origin.y)
        throw std::runtime_error("stale absolute embed layout");
    }
  }

  std::string paint() const {
    flush();
    cgpui::PaintList list;
    tree_.paint(list);
    return paint_commands(list, {});
  }

 private:
  cgpui::ElementTree& tree_;
  bool embed_;
  cgpui::ElementId caption_, grid_, highlight_;
};

} // namespace grid_wpt::stale

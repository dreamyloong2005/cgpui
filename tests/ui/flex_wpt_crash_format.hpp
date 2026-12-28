#pragma once

#include "flex_wpt_crash_edit.hpp"

namespace flex_wpt::crash_detail {

// One editable anchor containing a pending image and one inline-flex
// paragraph. Formatting the entire selection splits the anchor, takes
// the run out of its preformatted block, and removes its empty flex host.
class EditableParagraph {
 public:
  explicit EditableParagraph(std::string initial)
      : model_(std::move(initial)), root_(cgpui::Style{}) {
    using namespace cgpui;
    auto anchor = std::make_unique<StyledElement>(Style{});
    auto image = std::make_unique<ImageElement>(ImageElementKind::image, ImageSource{}, StyleState{});
    image_ = image.get();
    anchor->children().push_back(std::move(image));
    auto flex = std::make_unique<FlexElement>(FlexStyle{.inline_flex=true});
    flex_ = flex.get();
    auto pre = std::make_unique<StyledElement>(Style{}.with_font({.family="monospace"}));
    pre_ = pre.get();
    attach();
    flex->append_child(std::move(pre));
    anchor->children().push_back(std::move(flex));
    root_.children().push_back(std::move(anchor));
  }

  void update(const std::string& replacement) {
    model_.set_selection(0, model_.text().size());
    model_.insert_text(replacement);
    pre_->children().clear();
    attach();
    if (model_.text() != replacement || model_.text().empty()) throw std::runtime_error("lost textContent");
  }

  void select_children(cgpui::LayoutInput input) {
    layout_edit(root_, input);
    if (!image_->layout_bounds() || !flex_->layout_bounds() || !pre_->layout_bounds() || !pre_->child() ||
        !pre_->child()->layout_bounds()) throw std::runtime_error("incomplete initial editable layout");
    select_run(model_);
    selected_anchor_ = &dynamic_cast<cgpui::StyledElement&>(*root_.child());
  }

  void format_block(std::string_view tag, cgpui::LayoutInput input) {
    using namespace cgpui;
    if (!selected_anchor_ || tag.size() != 2 || tag[0] != 'h' || tag[1] < '1' || tag[1] > '6')
      throw std::runtime_error("invalid heading command");
    constexpr float factors[]{2, 1.5F, 1.17F, 1, .83F, .67F};
    auto style = Style{}.with_font_size(16 * factors[tag[1] - '1']).with_font({.weight=700});
    auto heading = std::make_unique<StyledElement>(style);
    auto paragraph = flex_->remove_child(0);
    if (paragraph.get() != pre_ || selected_anchor_->children().back().get() != flex_)
      throw std::runtime_error("wrong selected paragraph");
    auto run = std::move(pre_->children().front());
    auto* retained = run.get();
    pre_->children().clear();
    selected_anchor_->children().pop_back();
    paragraph.reset();
    flex_ = nullptr;
    pre_ = nullptr;
    // The anchor up to the hard break becomes the heading's first line;
    // the trailing empty anchor remains a sibling in the same document.
    auto first_line = std::make_unique<StyledElement>(Style{});
    first_line->children().push_back(std::move(selected_anchor_->children().front()));
    first_line->children().push_back(std::make_unique<StyledElement>(Style{.preferred_size={0, style.font_size}}));
    selected_anchor_->children().clear();
    heading->children().push_back(std::move(first_line));
    heading->children().push_back(std::move(run));
    root_.children().insert(root_.children().begin(), std::move(heading));
    layout_edit(root_, input);
    if (!retained->layout_bounds() || !image_->layout_bounds() ||
        retained->layout_bounds()->origin.y <= image_->layout_bounds()->origin.y ||
        model_.selected_text() != model_.text() || root_.children().back().get() != selected_anchor_)
      throw std::runtime_error("selection or reparented content was lost");
  }

 private:
  void attach() {
    if (!model_.text().empty()) pre_->children().push_back(std::make_unique<cgpui::TextElement>(&model_));
  }
  cgpui::TextModel model_;
  cgpui::StyledElement root_;
  cgpui::StyledElement* selected_anchor_ = nullptr;
  cgpui::StyledElement* pre_ = nullptr;
  cgpui::FlexElement* flex_ = nullptr;
  cgpui::ImageElement* image_ = nullptr;
};

inline std::string format_document(std::istream& in, cgpui::LayoutInput input) {
  std::string source, op, heading;
  if (!(in >> source >> op)) throw std::runtime_error("missing edit operations");
  EditableParagraph paragraph(css_detail::decode(source));
  std::string events = "inline-flex";
  if (op == "text-content") {
    if (!(in >> source >> op)) throw std::runtime_error("missing textContent");
    paragraph.update(css_detail::decode(source));
    events += " updated";
  }
  if (op != "select-children") throw std::runtime_error("missing selectAllChildren");
  paragraph.select_children(input);
  if (!(in >> op >> heading) || op != "format-block") throw std::runtime_error("missing FormatBlock");
  paragraph.format_block(heading, input);
  return events + " selected unwrap " + heading + " relayout";
}

} // namespace flex_wpt::crash_detail

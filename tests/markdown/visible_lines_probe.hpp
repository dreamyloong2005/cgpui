#pragma once

#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <cstdint>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace markdown_probe {

// Cut backwards from inside italic text into the preceding task's link.
// Existing tasks keep their own checked state, not a generated list marker.
class VisibleLinesProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, const cgpui::FrameSample& frame) {
    auto& e = scene.workspace.editor();
    const auto& doc = e.document();
    if (scene.workspace.preview_active() || e.can_undo() || e.can_redo() || e.history_bytes() ||
        doc.blocks().size() != 10'000 || doc.line(6) != first || doc.line(7) != second)
      return fail("fixture");
    tail_ = doc.blocks().back().id;
    lines_ = doc.line_count();
    base_ = doc.line_start(6);
    revision_ = e.revision();
    if (!e.select(doc.line_start(7) + reef, base_ + chart)) return fail("selection");
    return inject(scene, cx, frame.key);
  }

  bool observe(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
               const cgpui::FrameSample& frame, const cgpui::NodeSample& source,
               const cgpui::NodeSample& preview, std::string_view original) {
    if (frame.key != expected_ || frame.statistics.present_count != 1 ||
        frame.statistics.frame_index != cx.frame_index) return fail("present");
    const auto& w = scene.workspace;
    const auto& e = w.editor();
    const auto& doc = e.document();
    const auto& step = steps_[index_];
    const auto& active = step.rich ? preview : source;
    if (w.preview_active() != step.rich || w.composing() || w.search_open() ||
        !active.element_id || frame.input.keyboard_focus_element_owner != active.element_id)
      return fail("focus");
    const bool selected = step.view == range;
    const bool left = step.view == link;
    const bool typed = step.view == input;
    const auto applied = selected ? 0U : typed ? 2U : 1U;
    const auto history = step.depth ? cost + (step.depth == 2 ? addition.size() : 0) : 0;
    if (e.revision() != revision_ || e.can_undo() != !selected || e.can_redo() != (applied < step.depth) ||
        e.history_bytes() != history) return fail("history");

    const auto a = selected ? first : checked;
    const auto b = selected ? second : typed ? inserted : unchecked;
    const auto next = base_ + a.size() + 1;
    const auto bytes = doc.source();
    if (doc.line_count() != lines_ || doc.line_start(6) != base_ || doc.line_start(7) != next ||
        doc.line(6) != a || doc.line(7) != b || bytes[next - 1] != '\n' ||
        bytes.substr(0, base_) != original.substr(0, base_) ||
        bytes.substr(next + b.size()) != original.substr(base_ + first.size() + 1 + second.size()))
      return fail("splice or restoration");
    const auto one = doc.block_at(base_), two = doc.block_at(next);
    if (doc.blocks().size() != 10'000 || doc.blocks().back().id != tail_ || !one || !two ||
        one->kind != cgpui::markdown::BlockKind::list || two->kind != one->kind || one->id == two->id ||
        one->begin != base_ || one->end != next || two->begin != next || two->end != next + b.size() + 1)
      return fail("task boundaries");

    const bool top = selected || left;
    const auto raw = top ? a : b;
    const auto visible = selected ? "☑ Check the tide chart" : left ? "☑ Check the tide c" :
                         typed ? "☐ 海reef at low water" : "☐ reef at low water";
    const auto label = std::string(top ? "Line 7 of " : "Line 8 of ") + std::to_string(lines_) + ": ";
    if (source.value != label + std::string(raw) || preview.value != label + visible)
      return fail("projection");
    const auto offset = selected ? chart : left ? a.size() : caret + (typed ? addition.size() : 0);
    const auto head = (top ? base_ : next) + offset;
    if (e.table_range() || e.head() != head || e.anchor() != (selected ? next + reef : head) ||
        frame.statistics.text_selection_command_count != (selected ? 4 : 0)) return fail("selection");
    // Platform placement is clipped to the head line, unlike the model's anchor.
    const auto& ime = cx.platform_window.state().ime_text_input_placement;
    if (!ime || ime->surrounding_text != raw || ime->byte_offset != offset ||
        ime->selection_anchor != (selected ? a.size() : offset)) return fail("placement");

    if (++index_ < frames()) return inject(scene, cx, frame.key);
    std::cout << "markdown.visible_lines input=injected physical_input=0 present=verified focus=ok"
              << " direction=backward tasks=ok link=ok italic=ok projections=ok placement=ok"
              << " tail=stable undo=4 redo=2 restored=ok frames=" << index_ << std::endl;
    return true;
  }

  static constexpr std::size_t frames() { return std::size(steps_); }
  bool complete() const { return index_ == frames(); }

 private:
  static constexpr std::string_view first = "- [x] Check the [tide chart](charts/tide.md)";
  static constexpr std::string_view second = "- [ ] Photograph the *outer reef* at low water";
  static constexpr std::string_view checked = "- [x] Check the [tide c](charts/tide.md)";
  static constexpr std::string_view unchecked = "- [ ] *reef* at low water";
  static constexpr std::string_view addition = "海";
  static constexpr std::string_view inserted = "- [ ] *海reef* at low water";
  static constexpr auto chart = first.find("hart"), reef = second.find("reef"), caret = unchecked.find("reef");
  // The common suffix starts at "reef"; the common prefix ends after "tide c".
  static constexpr auto cost = first.size() - chart + 1 + reef + checked.size() - chart + 1 + caret;
  enum View { range, link, emphasis, input };
  struct Step { unsigned key; bool rich; View view; unsigned depth; };
  static constexpr Step steps_[] = {
      {117, true, range, 0}, {13, true, emphasis, 1}, {37, true, link, 1},
      {117, false, link, 1}, {'Z', false, range, 1}, {'Y', false, emphasis, 1},
      {117, true, emphasis, 1}, {0, true, input, 2}, {'Z', true, emphasis, 2},
      {'Z', true, range, 2}, {'Y', true, emphasis, 2}, {117, false, emphasis, 2}, {'Z', false, range, 2}};
  std::uint64_t revision_ = 0, tail_ = 0;
  std::size_t index_ = 0, lines_ = 0, base_ = 0;
  cgpui::FrameKey expected_{};

  bool inject(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto code = steps_[index_].key;
    const bool replay = code == 'Z' || code == 'Y';
    if (replay || code == 13 || !code) ++revision_;
    if (!code) {
      if (!scene.handle_event(cgpui::TextInput{.text = std::string(addition)}, cx).consumed) return fail("input");
    } else cx.test_context().dispatch_keystroke({.key_code = code, .modifiers = {.control = replay}});
    cx.request_render();
    return true;
  }

  bool fail(const char* why) const {
    std::cerr << "markdown.visible_lines failed step=" << index_ << " reason=" << why << '\n';
    return false;
  }
};
} // namespace markdown_probe

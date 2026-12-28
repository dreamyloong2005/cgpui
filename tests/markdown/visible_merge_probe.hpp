#pragma once

#include "../../examples/markdown/scene.hpp"
#include "cgpui/markdown/inline.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <cstdint>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace markdown_probe {

// Replace a backward selection spanning two tasks. Unlike Enter, both
// typing and deletion must leave a single item with the first checkbox.
class VisibleMergeProbe {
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
    if (e.revision() != revision_ || e.history_bytes() != step.history || e.can_undo() != merged() ||
        e.can_redo() != (!merged() && step.history)) return fail("history");
    if (doc.line_count() != lines_ - merged() || doc.line_start(6) != base_ ||
        doc.blocks().size() != 10'000U - merged() || doc.blocks().back().id != tail_ ||
        (index_ && (!doc.parsed_blocks() || doc.parsed_blocks() > 4))) return fail("count or tail");
    const bool typed = step.sample == inserted;
    const auto raw = !merged() ? first : typed ? with_text : without_text;
    const auto next = base_ + raw.size() + 1;
    const auto block = doc.block_at(base_);
    if (!block || block->kind != cgpui::markdown::BlockKind::list || block->begin != base_ ||
        block->end != next || doc.line(6) != raw || doc.line_start(7) != next) return fail("task");
    const auto bytes = doc.source();
    if (merged()) {
      if (bytes.substr(0, base_) != original.substr(0, base_) ||
          bytes.substr(next - 1) != original.substr(base_ + first.size() + 1 + second.size()) ||
          !styles(doc.line(6), typed)) return fail("splice or formatting");
    } else if (bytes != original || doc.line(7) != second) return fail("restore");

    const auto visible = !merged() ? "☑ Check the tide chart" : typed ? "☑ Check the tide c海reef at low water"
                                                                    : "☑ Check the tide creef at low water";
    const auto label = "Line 7 of " + std::to_string(doc.line_count()) + ": ";
    if (source.value != label + std::string(raw) || preview.value != label + visible) return fail("projection");
    const auto offset = merged() ? raw.find("*reef*") : chart;
    const auto head = base_ + offset;
    if (e.table_range() || e.head() != head || e.anchor() != (merged() ? head : next + reef) ||
        frame.statistics.text_selection_command_count != (merged() ? 0 : 4)) return fail("selection");
    const auto& ime = cx.platform_window.state().ime_text_input_placement;
    if (!ime || ime->surrounding_text != raw || ime->byte_offset != offset ||
        ime->selection_anchor != (merged() ? offset : first.size())) return fail("placement");
    if (++index_ < frames()) return inject(scene, cx, frame.key);
    std::cout << "markdown.visible_merge input=injected physical_input=0 present=verified focus=ok"
              << " direction=backward tasks=ok link=ok italic=ok projections=ok placement=ok"
              << " tail=stable text=1 backspace=1 delete=1 undo=5 redo=2 restored=ok frames=" << index_ << std::endl;
    return true;
  }

  static constexpr std::size_t frames() { return std::size(steps_); }
  bool complete() const { return index_ == frames(); }
  bool merged() const { return !complete() && steps_[index_].sample != selection; }

 private:
  static constexpr std::string_view first = "- [x] Check the [tide chart](charts/tide.md)";
  static constexpr std::string_view second = "- [ ] Photograph the *outer reef* at low water";
  static constexpr std::string_view with_text = "- [x] Check the [tide c](charts/tide.md)海*reef* at low water";
  static constexpr std::string_view without_text = "- [x] Check the [tide c](charts/tide.md)*reef* at low water";
  static constexpr auto chart = first.find("hart"), reef = second.find("reef");
  // Only the section from the end of "tide c" to the start of "reef" differs.
  static constexpr auto removed = first.size() - chart + 1 + reef;
  static constexpr auto write_cost = removed + with_text.find("reef") - chart;
  static constexpr auto erase_cost = removed + without_text.find("reef") - chart;
  enum Sample { selection, inserted, erased };
  struct Step { unsigned key; bool rich; Sample sample; std::size_t history; };
  static constexpr Step steps_[] = {
      {117, true, selection, 0}, {0, true, inserted, write_cost}, {117, false, inserted, write_cost},
      {'Z', false, selection, write_cost}, {'Y', false, inserted, write_cost}, {117, true, inserted, write_cost},
      {'Z', true, selection, write_cost}, {46, true, erased, erase_cost}, {'Z', true, selection, erase_cost},
      {'Y', true, erased, erase_cost}, {'Z', true, selection, erase_cost}, {8, true, erased, erase_cost},
      {117, false, erased, erase_cost}, {'Z', false, selection, erase_cost}};
  std::uint64_t revision_ = 0, tail_ = 0;
  std::size_t index_ = 0, lines_ = 0, base_ = 0;
  cgpui::FrameKey expected_{};

  static bool styles(std::string_view row, bool typed) {
    bool link = false, italic = false, plain = false;
    for (const auto& run : cgpui::markdown::parse_inline(row)) {
      const auto text = row.substr(run.begin, run.end - run.begin);
      if (text == "tide c") link = run.link && !run.italic &&
          row.substr(run.url_begin, run.url_end - run.url_begin) == "charts/tide.md";
      if (text == "reef") italic = run.italic && !run.link;
      if (text == "海") plain = !run.italic && !run.link && !run.bold && !run.strike && !run.code;
    }
    return link && italic && plain == typed;
  }

  bool inject(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto code = steps_[index_].key;
    if (code != 117) ++revision_;
    if (!code) {
      if (!scene.handle_event(cgpui::TextInput{.text = "海"}, cx).consumed) return fail("input");
    } else cx.test_context().dispatch_keystroke({.key_code = code, .modifiers = {.control = code == 'Z' || code == 'Y'}});
    cx.request_render();
    return true;
  }

  bool fail(const char* why) const {
    std::cerr << "markdown.visible_merge failed step=" << index_ << " reason=" << why << '\n';
    return false;
  }
};
} // namespace markdown_probe

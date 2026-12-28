#pragma once

#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace markdown_probe {

// A backwards selection spans two tasks with opposite states. The head
// stays inside the first body while its prefix changes in both views.
class BlockRangeProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame) {
    auto& editor = scene.workspace.editor();
    const auto& doc = editor.document();
    if (scene.workspace.preview_active() || editor.can_undo() || editor.can_redo() ||
        editor.history_bytes() || doc.line(6) != first || doc.line(7) != second)
      return fail("fixture");
    lines_ = doc.line_count();
    begin_ = doc.line_start(6);
    end_ = doc.line_start(7) + second.size();
    if (!editor.select(end_, begin_ + first.find("Check"))) return fail("selection");
    return inject(cx, frame.key);
  }

  bool observe(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
               const cgpui::FrameSample& frame, const cgpui::NodeSample& source,
               const cgpui::NodeSample& preview, std::string_view original) {
    if (frame.key != expected_ || frame.statistics.present_count != 1 ||
        frame.statistics.frame_index != cx.frame_index) return fail("unexpected present");
    const auto& workspace = scene.workspace;
    const auto& editor = workspace.editor();
    const auto& doc = editor.document();
    const auto& step = steps_[index_];
    const auto& active = step.preview ? preview : source;
    if (workspace.composing() || workspace.preview_active() != step.preview ||
        !active.element_id || active.element_id != frame.input.keyboard_focus_element_owner)
      return fail("focus");
    if (editor.can_undo() != !step.prefix.empty() || editor.can_redo() != (step.key == 'Z') ||
        editor.history_bytes() != step.history) return fail("history");
    auto a = std::string(first), b = std::string(second);
    if (step.flipped) {
      a[3] = ' ';
      b[3] = 'x';
    }
    a.insert(0, step.prefix);
    b.insert(0, step.prefix);
    const auto end = end_ + 2 * step.prefix.size();
    const auto bytes = doc.source();
    if (bytes.size() != original.size() + 2 * step.prefix.size() ||
        bytes.substr(0, begin_) != original.substr(0, begin_) ||
        bytes.substr(begin_, end - begin_) != a + "\n" + b ||
        bytes.substr(end) != original.substr(end_)) return fail("source splice");
    if (editor.head() != begin_ + a.find("Check") || editor.anchor() != end ||
        editor.table_range() || frame.statistics.text_selection_command_count != 4)
      return fail("directed selection");
    const auto label = "Line 7 of " + std::to_string(lines_) + ": ";
    if (doc.line_count() != lines_ || doc.line(6) != a || doc.line(7) != b ||
        source.value != label + a || preview.value != label + step.rich)
      return fail("projections");
    if (++index_ < std::size(steps_)) return inject(cx, frame.key);
    std::cout << "markdown.block.range input=injected physical_input=0 present=verified focus=ok"
              << " direction=backward projections=ok indent=ok quote=ok toggle=2 undo=3"
              << " restored=ok frames=" << index_ << std::endl;
    return true;
  }

  bool complete() const { return index_ == std::size(steps_); }

 private:
  static constexpr std::string_view first = "- [x] Check the [tide chart](charts/tide.md)";
  static constexpr std::string_view second = "- [ ] Photograph the *outer reef* at low water";
  // Each transaction retains only the span between the two edited
  // prefixes, including the intervening LF, on both history stacks.
  static constexpr auto indent = 2 * (first.size() + 1) + 4;
  static constexpr auto quote = indent + 2 * (first.size() + 3) + 4;
  static constexpr auto toggle = quote + 2 * (first.size() + 6);
  struct Step {
    unsigned key;
    bool preview, flipped;
    std::size_t history;
    std::string_view prefix;
    const char* rich;
  };
  static constexpr Step steps_[] = {
      {117, true, false, 0, "", "☑ Check the tide chart"},
      {'J', true, false, indent, "  ", "  ☑ Check the tide chart"},
      {'K', true, false, quote, ">   ", "│   ☑ Check the tide chart"},
      {'T', true, true, toggle, ">   ", "│   ☐ Check the tide chart"},
      {117, false, true, toggle, ">   ", "│   ☐ Check the tide chart"},
      {'Z', false, false, toggle, ">   ", "│   ☑ Check the tide chart"},
      {'Z', false, false, toggle, "  ", "  ☑ Check the tide chart"},
      {'Z', false, false, toggle, "", "☑ Check the tide chart"},
  };
  std::size_t index_ = 0, lines_ = 0, begin_ = 0, end_ = 0;
  cgpui::FrameKey expected_{};

  bool inject(const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto code = steps_[index_].key;
    cx.test_context().dispatch_keystroke({
        .key_code = code, .modifiers = {.shift = code == 'T', .control = code != 117}});
    cx.request_render();
    return true;
  }

  bool fail(const char* reason) const {
    std::cerr << "markdown.block.range failed step=" << index_ << " reason=" << reason << '\n';
    return false;
  }
};

} // namespace markdown_probe

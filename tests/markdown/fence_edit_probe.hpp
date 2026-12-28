#pragma once

#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <cstdint>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace markdown_probe {

// The same two lines are rich tasks outside the fence and literal text
// inside it. Toggle in preview, replay both transactions in source.
class FenceEditProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame) {
    auto& editor = scene.workspace.editor();
    const auto& doc = editor.document();
    if (scene.workspace.preview_active() || editor.can_undo() || editor.can_redo() ||
        editor.history_bytes() || doc.blocks().size() != 10'000 ||
        doc.line(6) != first || doc.line(7) != second) return fail("fixture");
    tail_ = doc.blocks().back().id;
    lines_ = doc.line_count();
    begin_ = doc.line_start(6);
    if (!editor.select(begin_ + body, begin_ + first.find("Check"))) return fail("selection");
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
    if (editor.can_undo() != (step.applied != 0) || editor.can_redo() != (step.applied < step.depth) ||
        editor.history_bytes() != step.depth * (2 * body + 8)) return fail("history");
    if (doc.blocks().size() != 10'000U - wrapped() || doc.blocks().back().id != tail_)
      return fail("block count or tail");
    const auto bytes = doc.source();
    const auto block = doc.block_at(begin_);
    if (!block || block->begin != begin_) return fail("block start");
    if (wrapped()) {
      if (block->kind != cgpui::markdown::BlockKind::fence || block->end != begin_ + body + 9 ||
          bytes.size() != original.size() + 8 || bytes.substr(0, begin_) != original.substr(0, begin_) ||
          bytes.substr(begin_, 4) != "```\n" || bytes.substr(begin_ + 4, body) != original.substr(begin_, body) ||
          bytes.substr(begin_ + 4 + body, 4) != "\n```" ||
          bytes.substr(begin_ + 8 + body) != original.substr(begin_ + body)) return fail("fence splice");
    } else if (block->kind != cgpui::markdown::BlockKind::list || bytes != original) {
      return fail("restore");
    }
    const auto at = begin_ + (wrapped() ? 4 : 0);
    if (editor.head() != at + first.find("Check") || editor.anchor() != at + body ||
        editor.table_range() || frame.statistics.text_selection_command_count != 4)
      return fail("directed selection");
    const auto line = wrapped() ? 8U : 7U;
    const auto count = lines_ + (wrapped() ? 2 : 0);
    const auto label = "Line " + std::to_string(line) + " of " + std::to_string(count) + ": ";
    if (doc.line_count() != count || doc.line(line - 1) != first || doc.line(line) != second ||
        source.value != label + first.data() ||
        preview.value != label + (wrapped() ? first.data() : "☑ Check the tide chart"))
      return fail("projections");
    if (++index_ < std::size(steps_)) return inject(cx, frame.key);
    std::cout << "markdown.fence_edit input=injected physical_input=0 present=verified focus=ok"
              << " direction=backward projections=ok tail=stable wrap=ok unwrap=ok undo=3 redo=1"
              << " restored=ok frames=" << index_ << std::endl;
    return true;
  }

  static constexpr std::size_t frames() { return std::size(steps_); }
  bool complete() const { return index_ == frames(); }
  bool wrapped() const { return !complete() && steps_[index_].applied == 1; }

 private:
  static constexpr std::string_view first = "- [x] Check the [tide chart](charts/tide.md)";
  static constexpr std::string_view second = "- [ ] Photograph the *outer reef* at low water";
  // Both splices keep the last LF in the common suffix, outside history.
  static constexpr auto body = first.size() + 1 + second.size();
  struct Step {
    unsigned key;
    bool preview;
    std::size_t applied, depth;
  };
  static constexpr Step steps_[] = {
      {117, true, 0, 0},
      {'G', true, 1, 1},
      {117, false, 1, 1},
      {'Z', false, 0, 1},
      {'Y', false, 1, 1},
      {117, true, 1, 1},
      {'G', true, 2, 2},
      {117, false, 2, 2},
      {'Z', false, 1, 2},
      {'Z', false, 0, 2},
  };
  std::uint64_t tail_ = 0;
  std::size_t index_ = 0, lines_ = 0, begin_ = 0;
  cgpui::FrameKey expected_{};

  bool inject(const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto code = steps_[index_].key;
    cx.test_context().dispatch_keystroke({
        .key_code = code, .modifiers = {.shift = code == 'G', .control = code != 117}});
    cx.request_render();
    return true;
  }

  bool fail(const char* reason) const {
    std::cerr << "markdown.fence_edit failed step=" << index_ << " reason=" << reason << '\n';
    return false;
  }
};

} // namespace markdown_probe

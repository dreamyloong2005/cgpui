#pragma once

#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace markdown_probe {

// Check the source caret after the link destination, not after the shorter
// visible link label. The two Enter presses are separate undo transactions.
class ListProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame) {
    auto& editor = scene.workspace.editor();
    if (scene.workspace.preview_active() || editor.can_undo() || editor.can_redo() ||
        editor.history_bytes() || !editor.find(task) || !editor.select(editor.head(), editor.head()))
      return fail("setup");
    const auto& doc = editor.document();
    caret_ = editor.head();
    lines_ = doc.line_count();
    if (doc.line(6) != task || caret_ != doc.line_start(6) + task.size()) return fail("fixture");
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
    const auto end = caret_ + step.splice.size();
    if (editor.head() != end || editor.anchor() != end || editor.can_undo() != extra_block() ||
        editor.can_redo() != step.redo || editor.history_bytes() != step.history)
      return fail("caret or history");
    const auto bytes = doc.source();
    if (bytes.size() != original.size() + step.splice.size() ||
        bytes.substr(0, caret_) != original.substr(0, caret_) ||
        bytes.substr(caret_, step.splice.size()) != step.splice ||
        bytes.substr(end) != original.substr(caret_)) return fail("source splice");
    const auto row = extra_block() ? 7U : 6U;
    const auto prefix = "Line " + std::to_string(row + 1) + " of " +
                        std::to_string(doc.line_count()) + ": ";
    if (doc.line_count() != lines_ + extra_block() || doc.line_at(end) != row ||
        doc.line(row) != step.raw || source.value != prefix + step.raw ||
        preview.value != prefix + step.rich) return fail("projections");
    if (++index_ < std::size(steps_)) return inject(cx, frame.key);
    std::cout << "markdown.list input=injected physical_input=0 present=verified focus=ok"
              << " projections=ok unchecked=ok exit=ok undo=2 restored=ok frames=" << index_ << std::endl;
    return true;
  }

  bool complete() const { return index_ == std::size(steps_); }
  bool extra_block() const { return !complete() && !steps_[index_].splice.empty(); }

 private:
  static constexpr std::string_view task = "- [x] Check the [tide chart](charts/tide.md)";
  static constexpr const char* label = "☑ Check the tide chart";
  struct Step {
    unsigned key;
    bool preview, redo;
    std::size_t history;
    std::string_view splice;
    const char* raw;
    const char* rich;
  };
  static constexpr Step steps_[] = {
      {117, true, false, 0, "", task.data(), label},
      {13, true, false, 7, "\n- [ ] ", "- [ ] ", "☐ "},
      {13, true, false, 13, "\n", "", ""},
      {'Z', true, true, 13, "\n- [ ] ", "- [ ] ", "☐ "},
      {'Z', true, true, 13, "", task.data(), label},
      {117, false, true, 13, "", task.data(), label},
  };
  std::size_t index_ = 0, caret_ = 0, lines_ = 0;
  cgpui::FrameKey expected_{};

  bool inject(const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto code = steps_[index_].key;
    cx.test_context().dispatch_keystroke({.key_code = code, .modifiers = {.control = code == 'Z'}});
    cx.request_render();
    return true;
  }

  bool fail(const char* reason) const {
    std::cerr << "markdown.list failed step=" << index_ << " reason=" << reason << '\n';
    return false;
  }
};

} // namespace markdown_probe

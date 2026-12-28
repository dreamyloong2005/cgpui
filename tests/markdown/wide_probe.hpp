#pragma once

#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <iostream>
#include <iterator>
#include <string>

namespace markdown_probe {

class WideProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame) {
    auto& editor = scene.workspace.editor();
    const auto& doc = editor.document();
    offset_ = doc.line_start(6);
    task_ = doc.line(6);
    const auto end = offset_ + task_.size();
    if (scene.workspace.preview_active() || editor.can_undo() || !editor.select(end, end))
      return fail("setup");
    return inject(scene, cx, frame.key);
  }

  bool observe(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
               const cgpui::FrameSample& frame, const cgpui::NodeSample& source,
               const cgpui::NodeSample& preview, std::string_view original) {
    if (frame.key != expected_ || frame.statistics.present_count != 1 ||
        frame.statistics.frame_index != cx.frame_index) return fail("unexpected present");
    const auto& w = scene.workspace;
    const auto& editor = w.editor();
    const auto& doc = editor.document();
    const auto& [code, rich, wide] = steps_[index_];
    const auto& owner = rich ? preview : source;
    if (w.preview_active() != rich || !owner.element_id ||
        frame.input.keyboard_focus_element_owner != owner.element_id) return fail("focus");
    const auto line = doc.line(6);
    const auto caret = code == 36 ? 0 : line.size();
    if (editor.head() != offset_ + caret || editor.anchor() != editor.head() ||
        editor.can_undo() != wide || editor.can_redo() == wide ||
        editor.history_bytes() != insertion_.size()) return fail("caret or history");
    auto label = "Line 7 of " + std::to_string(doc.line_count());
    const auto window = w.source_window();
    if (wide) {
      if (!window || line != task_ + insertion_ || window->line_bytes != line.size() ||
          window->end - window->begin != 3840 || caret < window->begin || caret > window->end)
        return fail("literal window");
      const auto slice = std::string(line.substr(window->begin, window->end - window->begin));
      label += " [source bytes " + std::to_string(window->begin) + ".." + std::to_string(window->end) + "]: ";
      if (source.value != label + slice || preview.value != label + slice) return fail("projection");
      const auto& ime = cx.platform_window.state().ime_text_input_placement;
      if (!ime || ime->surrounding_text != slice || ime->byte_offset != caret - window->begin ||
          ime->selection_anchor != ime->byte_offset) return fail("surrounding text");
    } else if (window || doc.source() != original || source.value != label + ": " + task_ ||
               preview.value != label + ": ☑ Check the tide chart") return fail("restore");
    if (++index_ < std::size(steps_)) return inject(scene, cx, frame.key);
    std::cout << "markdown.wide input=injected physical_input=0 present=verified inserted="
              << insertion_.size() << " window=3840 ime_context=ok projections=ok restored=ok frames="
              << index_ << std::endl;
    return true;
  }

  bool complete() const { return index_ == std::size(steps_); }

 private:
  struct Step { unsigned key; bool rich, wide; };
  static constexpr Step steps_[] = {
      {0, false, true}, {117, true, true}, {36, true, true}, {35, true, true},
      {'Z', true, false}, {117, false, false}};
  cgpui::FrameKey expected_{};
  std::size_t offset_ = 0, index_ = 0;
  std::string task_;
  const std::string insertion_ = std::string(32768, 'w') + "海";

  bool inject(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto code = steps_[index_].key;
    if (!code) {
      if (!scene.handle_event(cgpui::TextInput{.text = insertion_}, cx).consumed) return fail("insert");
    } else {
      cx.test_context().dispatch_keystroke({.key_code = code, .modifiers = {.control = code == 'Z'}});
    }
    cx.request_render();
    return true;
  }

  bool fail(const char* reason) const {
    std::cerr << "markdown.wide failed step=" << index_ << " reason=" << reason << '\n';
    return false;
  }
};

} // namespace markdown_probe

#pragma once

#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace markdown_probe {

// One injected action per presented frame. Check the actual two semantic
// projections against fixed sample text, not a second call to the renderer.
class TableProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame) {
    auto& editor = scene.workspace.editor();
    if (scene.workspace.preview_active() || editor.can_undo() || editor.can_redo() ||
        editor.history_bytes() || !editor.find("East pier") ||
        !editor.select(editor.anchor(), editor.anchor())) return fail("setup");
    lines_ = editor.document().line_count();
    return inject(scene, cx, frame.key);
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
    const auto& check = step.check;
    const auto cell = editor.table_cell();
    const auto line = check.row + 10;
    const auto offset = doc.line_start(line);
    if (!cell || cell->row != check.row || cell->column != check.column ||
        editor.anchor() != offset + check.anchor || editor.head() != offset + check.head)
      return fail("cell or selection");
    if (workspace.composing() || workspace.preview_active() != rich_ ||
        editor.can_undo() != (step.edits != 0) || editor.can_redo() != (step.key == 'Z'))
      return fail("focus or history");
    const auto prefix = "Line " + std::to_string(line + 1) + " of " +
                        std::to_string(doc.line_count()) + ": ";
    if (doc.line(line) != check.raw || source.value != prefix + check.raw ||
        preview.value != prefix + check.rich) return fail("source or preview");
    if (doc.line_count() != lines_ + (step.edits == 4)) return fail("row count");
    if (step.edits == 1 || step.edits == 2) {
      if (doc.line(9) != "Station |   | Depth | Visibility" ||
          doc.line(10) != ":--- | --- | ---: | ---:" ||
          doc.line(12) != "South buoy |   | 8.1 m | Haze") return fail("column splice");
    } else if (step.edits == 4) {
      if (doc.line(13) != south.raw) return fail("shifted row");
    } else if (doc.source() != original) return fail("source not restored");
    if (++index_ < std::size(steps_)) return inject(scene, cx, frame.key);
    std::cout << "markdown.table input=injected physical_input=0 present=verified"
              << " projections=ok selection=ok column=ok row=ok edit=ok undo=5 restored=ok"
              << " frames=" << index_ << std::endl;
    return true;
  }

  bool complete() const { return index_ == std::size(steps_); }

 private:
  struct Check {
    std::size_t row, column, anchor, head;
    const char* raw;
    const char* rich;
  };
  static constexpr Check east{1, 0, 0, 9, "East pier | 3.4 m | Clear", "East pier │ 3.4 m │ Clear"};
  static constexpr Check depth{1, 1, 12, 17, east.raw, east.rich};
  static constexpr Check added{1, 1, 12, 12, "East pier |   | 3.4 m | Clear", "East pier │  │ 3.4 m │ Clear"};
  static constexpr Check typed{1, 1, 15, 15, "East pier | 海  | 3.4 m | Clear", "East pier │ 海 │ 3.4 m │ Clear"};
  static constexpr Check blank{2, 0, 2, 2, "|   |   |   |", " │  │ "};
  static constexpr Check south{2, 0, 0, 10, "South buoy | 8.1 m | Haze", "South buoy │ 8.1 m │ Haze"};

  struct Step {
    const char* name;
    unsigned key; // F6 switches projection, zero injects text, otherwise Ctrl+key.
    bool shift;
    Check check;
    unsigned edits;
  };
  static constexpr Step steps_[] = {
    {"preview", 117, false, {1, 0, 0, 0, east.raw, east.rich}, 0},
    {"select", 'E', true, east, 0},
    {"next", 39, false, depth, 0},
    {"previous", 37, false, east, 0},
    {"insert column", 13, true, added, 1},
    {"input", 0, false, typed, 2},
    {"remove column", 46, true, depth, 3},
    {"insert row", 13, false, blank, 4},
    {"remove row", 8, true, south, 5},
    {"source", 117, false, south, 5},
    {"undo row removal", 'Z', false, blank, 4},
    {"undo row insertion", 'Z', false, depth, 3},
    {"undo column removal", 'Z', false, typed, 2},
    {"undo input", 'Z', false, added, 1},
    {"undo column insertion", 'Z', false, east, 0},
  };
  std::size_t index_ = 0, lines_ = 0;
  bool rich_ = false;
  cgpui::FrameKey expected_{};

  bool inject(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto& step = steps_[index_];
    if (step.key) {
      if (step.key == 117) rich_ = !rich_;
      cx.test_context().dispatch_keystroke({
          .key_code = step.key, .modifiers = {.shift = step.shift, .control = step.key != 117}});
    } else if (!scene.handle_event(cgpui::TextInput{.text = "海"}, cx).consumed) {
      return fail("text rejected");
    }
    cx.request_render();
    return true;
  }

  bool fail(const char* reason) const {
    std::cerr << "markdown.table failed action=" << steps_[index_].name << " reason=" << reason << '\n';
    return false;
  }
};

} // namespace markdown_probe

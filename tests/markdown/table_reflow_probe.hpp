#pragma once

#include "probe_view.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <iostream>
#include <string>
#include <string_view>

namespace markdown_probe {

// Run after the ordinary latency samples so the large edit and its
// undo history cannot change their working set. Each action must present.
class TableReflowProbe {
 public:
  static constexpr unsigned frames = 18;

  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame) {
    auto& w = scene.workspace;
    auto& editor = w.editor();
    const auto& doc = editor.document();
    lines_ = doc.line_count();
    if (w.preview_active() || editor.can_undo() || !editor.find("East pier") ||
        !editor.select(editor.anchor(), editor.anchor())) return fail("setup");
    w.set_table_sizing(cgpui::markdown::TableSizing::adaptive);
    std::string rows;
    for (unsigned i = 0; i < added; ++i) rows += "Buoy " + std::to_string(i) + " | 1 | Fog\n";
    if (!editor.replace(rows)) return fail("extend table");
    const auto at = doc.line_start(target + 4);
    return editor.select(at, at) && send(cx, frame.key, 117);
  }

  bool observe(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
               const cgpui::FrameSample& frame, const cgpui::NodeSample& source,
               const cgpui::NodeSample& preview, std::string_view original, ProbeView::Work work) {
    auto& w = scene.workspace;
    auto& editor = w.editor();
    const auto& doc = editor.document();
    const bool rich = step_ != frames - 1;
    const auto& owner = rich ? preview : source;
    if (frame.key != expected_ || frame.statistics.present_count != 1 ||
        frame.statistics.frame_index != cx.frame_index || w.preview_active() != rich ||
        !owner.element_id || frame.input.keyboard_focus_element_owner != owner.element_id)
      return fail("present or focus");

    const bool restored = step_ >= 16;
    const bool blank = step_ == 2 || step_ == 6;
    const bool typed = step_ == 3 || step_ == 5;
    const bool column = step_ >= 8 && !restored;
    const bool wider = column && step_ % 2 == 0;
    const bool removed = step_ == 9 || step_ == 13;
    const auto line = restored ? 11u : step_ == 0 ? target + 4 :
                      (blank || typed || step_ == 4) ? target + 1 : target;
    const auto prefix = "Line " + std::to_string(line + 1) + " of " + std::to_string(doc.line_count()) + ": ";
    const auto name = "Buoy " + std::to_string(line - 11);
    const std::string raw = restored ? "East pier | 3.4 m | Clear" : blank ? "|   |   |   |" :
                            typed ? "| 海  |   |   |" : name + (wider ? " |   | 1 | Fog" : " | 1 | Fog");
    const std::string label = restored ? "East pier │ 3.4 m │ Clear" : blank ? " │  │ " :
                              typed ? "海 │  │ " : name + (wider ? " │  │ 1 │ Fog" : " │ 1 │ Fog");
    const auto start = doc.line_start(line);
    const auto offset = wider || removed ? name.size() + 3 : typed ? 5u : blank ? 2u : 0u;
    const bool redo = step_ >= 5 && step_ != 8 && !removed;
    if (doc.line_count() != lines_ + (restored ? 0 : added) + (typed || blank) ||
        doc.line(line) != raw || source.value != prefix + raw || preview.value != prefix + label ||
        editor.anchor() != start + offset || editor.head() != start + (step_ == 4 ? name.size() : offset + removed) ||
        editor.can_undo() == restored || editor.can_redo() != redo ||
        (restored && doc.source() != original)) return fail("projection, selection or history");
    if (column && (doc.line(10) != (wider ? ":--- | --- | ---: | ---:" : ":--- | ---: | ---:") ||
                   doc.line(added + 12) != (wider ? "South buoy |   | 8.1 m | Haze" : "South buoy | 8.1 m | Haze")))
      return fail("column edges");

    if (!work.passes) return fail("no layout");
    passes_ += work.passes;
    if (work.passes > 1)
      std::cout << "markdown.layouts step=" << step_ << " passes=" << work.passes
                << " projected=" << work.projected << " measured=" << work.measured
                << " last_projected=" << w.projected_lines() << " last_measured=" << w.measured_table_cells() << '\n';
    if (!step_) top_ = w.first_line();
    if (!restored) {
      const auto projected = !step_ || column ? w.visible_lines() : step_ == 1 ? 0u : 1u;
      const auto cells = step_ == 1 ? 0u : (projected + 1) * (wider ? 4 : 3); // Plus the hidden header.
      if (step_ == 8) column_rows_ = projected;
      if (column && projected != column_rows_) return fail("visible column rows");
      if (top_ <= 10 || top_ != w.first_line() || doc.parsed_blocks() != 1 ||
          work.projected != projected || work.measured != cells) {
        std::cerr << "top=" << w.first_line() << " parsed=" << doc.parsed_blocks()
                  << " projected=" << work.projected << " measured=" << work.measured << '\n';
        return fail("non-local work");
      }
    }
    switch (++step_) {
      case 1: {
        const auto at = doc.line_start(target);
        return editor.select(at, at) && send(cx, frame.key, 0);
      }
      case 2: return send(cx, frame.key, 13); // Insert a row.
      case 3:
        if (!scene.handle_event(cgpui::TextInput{.text = "海"}, cx).consumed) return fail("input");
        return send(cx, frame.key, 0);
      case 4: return send(cx, frame.key, 8); // Remove the edited row.
      case 5: case 6: case 7: return send(cx, frame.key, 'Z');
      case 8: return send(cx, frame.key, 13, true); // Insert and remove a column.
      case 9: return send(cx, frame.key, 46, true);
      case 10: case 11: return send(cx, frame.key, 'Z');
      case 12: case 13: return send(cx, frame.key, 'Y');
      case 14: case 15: case 16: return send(cx, frame.key, 'Z');
      case 17:
        w.set_table_sizing(cgpui::markdown::TableSizing::full);
        return send(cx, frame.key, 117);
    }
    std::cout << "markdown.reflow input=injected physical_input=0 present=verified added=" << added
              << " row_projected=1 row_measured=6 column_projected=" << column_rows_
              << " column_frames=8 undo=8 redo=2 restored=ok frames=" << step_
              << " layouts=" << passes_ << std::endl;
    return true;
  }

  bool complete() const { return step_ == frames; }

 private:
  static constexpr unsigned added = 100'000, target = 11 + added / 2;
  unsigned step_ = 0;
  std::size_t lines_ = 0, top_ = 0, passes_ = 0, column_rows_ = 0;
  cgpui::FrameKey expected_{};

  bool send(const cgpui::ViewContext& cx, cgpui::FrameKey key, unsigned code, bool shift = false) {
    expected_ = key;
    ++expected_.present_sequence;
    if (code) cx.test_context().dispatch_keystroke({
        .key_code = code, .modifiers = {.shift = shift || code == 8, .control = code != 117}});
    cx.request_render();
    return true;
  }

  bool fail(const char* why) const {
    std::cerr << "markdown.reflow failed step=" << step_ << " reason=" << why << '\n';
    return false;
  }
};

} // namespace markdown_probe

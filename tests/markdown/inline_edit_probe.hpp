#pragma once

#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "inline_edit_pixels.hpp"

#include <cstdint>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace markdown_probe {

// Edit an existing pair in both directions, then share its closing
// delimiter with a shorter italic span. Replay every edit in source.
class InlineEditProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame, cgpui::FrameObserver& observer) {
    const auto& editor = scene.workspace.editor();
    const auto& doc = editor.document();
    if (scene.workspace.preview_active() || editor.can_undo() || editor.can_redo() ||
        editor.history_bytes() || doc.blocks().size() != 10'000 || doc.line(1) != original_line)
      return fail("fixture");
    base_ = doc.line_start(1);
    lines_ = doc.line_count();
    tail_ = doc.blocks().back().id;
    revision_ = editor.revision();
    pixels_.begin(observer, frame);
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
    const auto& active = step.preview ? preview : source;
    if (workspace.composing() || workspace.search_open() || workspace.preview_active() != step.preview ||
        !active.element_id || active.element_id != frame.input.keyboard_focus_element_owner)
      return fail("focus");
    if (editor.revision() != revision_ || editor.can_undo() != (step.applied != 0) ||
        editor.can_redo() != (step.applied < step.depth) || editor.history_bytes() != history[step.depth])
      return fail("history");
    const auto raw = std::string("Dawn watch at ") + forms[step.applied] + " · 06:40 local";
    const auto bytes = doc.source();
    if (doc.line_start(1) != base_ || doc.line_count() != lines_ || doc.line(1) != raw ||
        bytes.substr(0, base_) != original.substr(0, base_) ||
        bytes.substr(base_ + raw.size()) != original.substr(base_ + original_line.size()))
      return fail("source splice");
    if (doc.blocks().size() != 10'000 || doc.blocks().back().id != tail_ ||
        doc.blocks()[1].kind != cgpui::markdown::BlockKind::paragraph)
      return fail("blocks or tail");
    const auto selected = step.partial ? part : full;
    const auto at = base_ + raw.find(selected);
    if (editor.head() != at || editor.anchor() != at + selected.size() ||
        editor.table_range() || frame.statistics.text_selection_command_count != 2)
      return fail("directed selection");
    const auto label = "Line 2 of " + std::to_string(lines_) + ": ";
    if (source.value != label + raw || preview.value != label + "Dawn watch at Beacon Point · 06:40 local")
      return fail("projections");
    if (index_ < InlineEditPixels::captures &&
        (workspace.first_line() || workspace.visible_lines() < 2 || !preview.bounds ||
         !pixels_.check(cx, frame, *preview.bounds, index_))) return fail("preview pixels");
    if (++index_ < frames()) return inject(scene, cx, frame.key);
    std::cout << "markdown.inline_edit input=injected physical_input=0 present=verified focus=ok"
              << " direction=backward projections=ok tail=stable combined=ok shared_closer=ok"
              << " face_masks=4 strike=verified readback=7 undo=8 redo=1 restored=ok frames="
              << index_ << std::endl;
    return true;
  }

  static constexpr std::size_t frames() { return std::size(steps_); }
  bool complete() const { return index_ == frames(); }

 private:
  static constexpr std::string_view original_line = "Dawn watch at **Beacon Point** · 06:40 local";
  static constexpr std::string_view full = "Beacon Point", part = "Point";
  static constexpr const char* forms[] = {
      "**Beacon Point**", "***Beacon Point***", "*Beacon Point*", "Beacon Point",
      "**Beacon Point**", "**~~Beacon Point~~**", "**Beacon Point**", "**Beacon *Point***"};
  static constexpr auto italic = 2 * full.size() + 2;
  static constexpr auto bold = 2 * full.size() + 4;
  static constexpr auto cycle = 2 * (italic + bold);
  static constexpr std::size_t history[] = {
      0, italic, italic + bold, 2 * italic + bold, cycle, cycle + bold,
      cycle + 2 * bold, cycle + 2 * bold + 2 * part.size() + 2};
  struct Step {
    unsigned key;
    bool preview;
    std::size_t applied, depth;
    bool partial;
  };
  static constexpr Step steps_[] = {
      {117, true, 0, 0, false}, {'I', true, 1, 1, false}, {'B', true, 2, 2, false},
      {'I', true, 3, 3, false}, {'B', true, 4, 4, false},
      {'X', true, 5, 5, false}, {'X', true, 6, 6, false}, {'I', true, 7, 7, true},
      {117, false, 7, 7, true}, {'Z', false, 6, 7, true},
      {'Y', false, 7, 7, true}, {'Z', false, 6, 7, true},
      {'Z', false, 5, 7, false}, {'Z', false, 4, 7, false},
      {'Z', false, 3, 7, false}, {'Z', false, 2, 7, false},
      {'Z', false, 1, 7, false}, {'Z', false, 0, 7, false},
  };
  std::uint64_t tail_ = 0, revision_ = 0;
  std::size_t index_ = 0, base_ = 0, lines_ = 0;
  cgpui::FrameKey expected_{};
  InlineEditPixels pixels_;

  bool inject(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto& step = steps_[index_];
    if (!index_ || (step.partial && !steps_[index_ - 1].partial)) {
      const auto selected = step.partial ? part : full;
      const auto at = base_ + original_line.find(selected);
      if (!scene.workspace.editor().select(at + selected.size(), at)) return fail("select");
    }
    if (step.key != 117) ++revision_;
    cx.test_context().dispatch_keystroke({
        .key_code = step.key, .modifiers = {.shift = step.key == 'X', .control = step.key != 117}});
    if (index_ < InlineEditPixels::captures) return pixels_.request(cx) || fail("capture request");
    cx.request_render();
    return true;
  }

  bool fail(const char* reason) const {
    std::cerr << "markdown.inline_edit failed step=" << index_ << " reason=" << reason << '\n';
    return false;
  }
};

} // namespace markdown_probe

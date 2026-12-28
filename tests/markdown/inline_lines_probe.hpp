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

// Strike the end of the heading and the first word of the paragraph.
// Undo both in source, redo, then toggle off without reselecting.
class InlineLinesProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame) {
    auto& editor = scene.workspace.editor();
    const auto& doc = editor.document();
    if (scene.workspace.preview_active() || editor.can_undo() || editor.can_redo() ||
        editor.history_bytes() || doc.blocks().size() != 10'000 ||
        doc.line(0) != title || doc.line(1) != line) return fail("fixture");
    tail_ = doc.blocks().back().id;
    lines_ = doc.line_count();
    revision_ = editor.revision();
    if (!editor.select(doc.line_start(1) + dawn_end, sound)) return fail("selection");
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
    if (workspace.composing() || workspace.search_open() || workspace.preview_active() != step.preview ||
        !active.element_id || active.element_id != frame.input.keyboard_focus_element_owner)
      return fail("focus");
    if (editor.revision() != revision_ || editor.can_undo() != (step.applied != 0) ||
        editor.can_redo() != (step.applied < step.depth) || editor.history_bytes() != step.depth * cost)
      return fail("history");

    const bool struck = step.applied == 1;
    const auto first = struck ? marked_title : title;
    const auto second = struck ? marked_line : line;
    const auto start = first.size() + 1;
    const auto bytes = doc.source();
    if (doc.line_count() != lines_ || doc.line(0) != first || doc.line(1) != second ||
        bytes.substr(0, first.size()) != first || bytes.substr(first.size(), 1) != "\n" ||
        bytes.substr(start, second.size()) != second ||
        bytes.substr(start + second.size()) != original.substr(title.size() + 1 + line.size()))
      return fail("source splice");
    using cgpui::markdown::BlockKind;
    const auto blocks = doc.blocks();
    if (blocks.size() != 10'000 || blocks.back().id != tail_ ||
        blocks[0].kind != BlockKind::heading || blocks[0].begin || blocks[0].end != start ||
        blocks[1].kind != BlockKind::paragraph || blocks[1].begin != start ||
        blocks[1].end != start + second.size() + 1) return fail("block types, bounds or tail");
    const auto inset = struck ? 2U : 0U;
    if (editor.head() != sound + inset || editor.anchor() != start + inset + dawn_end ||
        editor.table_range() || frame.statistics.text_selection_command_count != 4)
      return fail("directed selection");
    const auto label = "Line 1 of " + std::to_string(lines_) + ": ";
    if (workspace.first_line() || workspace.visible_lines() < 2 ||
        source.value != label + first.data() || preview.value != label + "North Sound  /  Tide survey")
      return fail("projections");
    if (++index_ < frames()) return inject(cx, frame.key);
    std::cout << "markdown.inline_lines input=injected physical_input=0 present=verified focus=ok"
              << " direction=backward projections=ok tail=stable strike=ok toggle=ok"
              << " undo=3 redo=1 restored=ok frames=" << index_ << std::endl;
    return true;
  }

  static constexpr std::size_t frames() { return std::size(steps_); }
  bool complete() const { return index_ == frames(); }

 private:
  static constexpr std::string_view title = "# North Sound  /  Tide survey";
  static constexpr std::string_view line = "Dawn watch at **Beacon Point** · 06:40 local";
  static constexpr std::string_view marked_title = "# North ~~Sound  /  Tide survey~~";
  static constexpr std::string_view marked_line = "~~Dawn~~ watch at **Beacon Point** · 06:40 local";
  static constexpr auto sound = title.find("Sound");
  static constexpr auto dawn_end = line.find(' ');
  // Each operation retains one contiguous splice including the LF and
  // two independent pairs of strike markers, never the paragraph tail.
  static constexpr auto cost = 2 * (title.size() - sound + 1 + dawn_end) + 8;
  struct Step {
    unsigned key;
    bool preview;
    std::size_t applied, depth;
  };
  static constexpr Step steps_[] = {
      {117, true, 0, 0},
      {'X', true, 1, 1},
      {117, false, 1, 1},
      {'Z', false, 0, 1},
      {'Y', false, 1, 1},
      {'X', false, 2, 2},
      {'Z', false, 1, 2},
      {'Z', false, 0, 2},
  };
  std::uint64_t tail_ = 0, revision_ = 0;
  std::size_t index_ = 0, lines_ = 0;
  cgpui::FrameKey expected_{};

  bool inject(const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto code = steps_[index_].key;
    if (code != 117) ++revision_;
    cx.test_context().dispatch_keystroke({
        .key_code = code, .modifiers = {.shift = code == 'X', .control = code != 117}});
    cx.request_render();
    return true;
  }

  bool fail(const char* reason) const {
    std::cerr << "markdown.inline_lines failed step=" << index_ << " reason=" << reason << '\n';
    return false;
  }
};

} // namespace markdown_probe

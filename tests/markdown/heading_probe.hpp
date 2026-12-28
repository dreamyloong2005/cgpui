#pragma once

#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "heading_pixels.hpp"

#include <cstdint>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace markdown_probe {

// The leading H1 controls both rows, even though the selection starts
// in the bold phrase of the paragraph and runs backwards into the title.
class HeadingProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame, cgpui::FrameObserver& observer) {
    auto& editor = scene.workspace.editor();
    const auto& doc = editor.document();
    if (scene.workspace.preview_active() || editor.can_undo() || editor.can_redo() ||
        editor.history_bytes() || doc.blocks().size() != 10'000 ||
        doc.line(0) != first || doc.line(1) != second) return fail("fixture");
    tail_ = doc.blocks().back().id;
    lines_ = doc.line_count();
    revision_ = editor.revision();
    if (!editor.select(doc.line_start(1) + beacon, north))
      return fail("selection");
    pixels_.begin(observer, frame);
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
        editor.can_redo() != (step.applied < step.depth) || editor.history_bytes() != history[step.depth])
      return fail("history");

    const auto title = std::string(step.applied, '#') + first.data();
    const auto prefix = step.applied ? std::string(step.applied + 1, '#') + " " : std::string{};
    const auto line = prefix + second.data();
    const auto start = title.size() + 1;
    const auto bytes = doc.source();
    if (bytes.substr(0, start) != title + "\n" ||
        bytes.substr(start, prefix.size()) != prefix ||
        bytes.substr(start + prefix.size()) != original.substr(first.size() + 1))
      return fail("source splice");
    using cgpui::markdown::BlockKind;
    const auto blocks = doc.blocks();
    if (blocks.size() != 10'000 || blocks.back().id != tail_ ||
        blocks[0].kind != BlockKind::heading || blocks[0].begin || blocks[0].end != start ||
        blocks[1].kind != (step.applied ? BlockKind::heading : BlockKind::paragraph) ||
        blocks[1].begin != start || blocks[1].end != start + line.size() + 1)
      return fail("block types, bounds or tail");
    if (editor.head() != step.applied + north || editor.anchor() != start + prefix.size() + beacon ||
        editor.table_range() || frame.statistics.text_selection_command_count != 4)
      return fail("directed selection");
    const auto label = "Line 1 of " + std::to_string(lines_) + ": ";
    if (doc.line_count() != lines_ || doc.line(0) != title || doc.line(1) != line ||
        source.value != label + title || preview.value != label + "North Sound  /  Tide survey")
      return fail("projections");
    if (workspace.first_line() || workspace.visible_lines() < 6 || !preview.bounds ||
        doc.line(5) != "## Before departure" || !pixels_.check(frame, *preview.bounds, step.preview, step.applied))
      return fail("preview pixels");
    if (++index_ < frames()) return inject(cx, frame.key);
    std::cout << "markdown.heading input=injected physical_input=0 present=verified focus=ok"
              << " direction=backward levels=2,3 projections=ok tail=stable undo=3 redo=1"
              << " readback=verified restored=ok frames=" << index_ << std::endl;
    return true;
  }

  static constexpr std::size_t frames() { return std::size(steps_); }
  bool complete() const { return index_ == frames(); }

 private:
  static constexpr std::string_view first = "# North Sound  /  Tide survey";
  static constexpr std::string_view second = "Dawn watch at **Beacon Point** · 06:40 local";
  static constexpr auto north = first.find("North") + 2;
  static constexpr auto beacon = second.find("Beacon") + 2;
  // Each trimmed edit retains the bytes after the leading hashes up
  // through the first LF. The second edit shares the trailing "## ".
  static constexpr auto to_h2 = 2 * first.size() + 4;
  static constexpr auto to_h3 = 2 * first.size() + 2;
  static constexpr std::size_t history[] = {0, to_h2, to_h2 + to_h3};
  struct Step {
    unsigned key;
    bool preview;
    std::size_t applied, depth;
  };
  static constexpr Step steps_[] = {
      {117, true, 0, 0},
      {'H', true, 1, 1},
      {'H', true, 2, 2},
      {117, false, 2, 2},
      {'Z', false, 1, 2},
      {'Y', false, 2, 2},
      {'Z', false, 1, 2},
      {'Z', false, 0, 2},
  };
  std::uint64_t tail_ = 0, revision_ = 0;
  std::size_t index_ = 0, lines_ = 0;
  cgpui::FrameKey expected_{};
  HeadingPixels pixels_;

  bool inject(const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto code = steps_[index_].key;
    if (code != 117) ++revision_;
    cx.test_context().dispatch_keystroke({
        .key_code = code, .modifiers = {.shift = code == 'H', .control = code != 117}});
    return pixels_.request(cx) || fail("capture request");
  }

  bool fail(const char* reason) const {
    std::cerr << "markdown.heading failed step=" << index_ << " reason=" << reason << '\n';
    return false;
  }
};

} // namespace markdown_probe

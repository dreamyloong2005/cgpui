#pragma once

#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <cstdint>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace markdown_probe {

// The source and preview use different byte counts for each gesture.
// Verify the two projections independently of the editor's inline parser.
class VisibleEditProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, const cgpui::FrameSample& frame) {
    const auto& editor = scene.workspace.editor();
    const auto& doc = editor.document();
    if (scene.workspace.preview_active() || editor.can_undo() || editor.can_redo() ||
        editor.history_bytes() || doc.blocks().size() != 10'000) return fail("setup");
    for (auto id : {bold, link, image})
      if (doc.line(lines_[id].row) != lines_[id].raw) return fail("fixture");
    tail_ = doc.blocks().back().id;
    revision_ = editor.revision();
    count_ = doc.line_count();
    return inject(scene, cx, frame.key);
  }

  bool observe(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
               const cgpui::FrameSample& frame, const cgpui::NodeSample& source,
               const cgpui::NodeSample& preview, std::string_view original) {
    if (frame.key != expected_ || frame.statistics.present_count != 1 ||
        frame.statistics.frame_index != cx.frame_index) return fail("present");
    const auto& w = scene.workspace;
    const auto& editor = w.editor();
    const auto& doc = editor.document();
    const auto& step = steps_[index_];
    const auto& line = lines_[step.sample];
    const bool rich = index_ < frames() - 2;
    const auto& active = rich ? preview : source;
    if (w.preview_active() != rich || w.composing() || w.search_open() ||
        !active.element_id || frame.input.keyboard_focus_element_owner != active.element_id)
      return fail("focus");
    const bool edited = step.sample != line.original;
    if (editor.revision() != revision_ || editor.history_bytes() != step.bytes ||
        editor.can_undo() != edited || editor.can_redo() != (!edited && step.bytes))
      return fail("history");
    const auto base = doc.line_start(line.row);
    const auto bytes = doc.source();
    if (doc.line_count() != count_ || doc.blocks().size() != 10'000 || doc.blocks().back().id != tail_ ||
        doc.line(line.row) != line.raw || bytes.substr(0, base) != original.substr(0, base) ||
        bytes.substr(base + line.raw.size()) != original.substr(base + lines_[line.original].raw.size()) ||
        (!edited && bytes != original)) return fail("splice");
    const auto label = "Line " + std::to_string(line.row + 1) + " of " + std::to_string(count_) + ": ";
    if (source.value != label + std::string(line.raw) || preview.value != label + line.visible)
      return fail("projections");

    // Deleting the last bold glyph plus the following space leaves
    // one visible stop with two possible source affinities around **.
    const bool past = step.sample == shortened && editor.head() == base + step.head + 2;
    const auto head = step.head + (past ? 2 : 0), anchor = past ? head : step.anchor;
    if (editor.anchor() != base + anchor || editor.head() != base + head || editor.table_range() ||
        frame.statistics.text_selection_command_count != (anchor == head ? 0 : 2)) return fail("selection");
    const auto& ime = cx.platform_window.state().ime_text_input_placement;
    if (!ime || ime->surrounding_text != line.raw || ime->selection_anchor != anchor ||
        ime->byte_offset != head) return fail("input placement");
    if (!index_) before_ = ime->rect.origin.x;
    if ((index_ == 1 && !(ime->rect.origin.x > before_)) || (index_ == 2 && ime->rect.origin.x != before_))
      return fail("visible shift reversal");
    if (++index_ < frames()) return inject(scene, cx, frame.key);
    std::cout << "markdown.visible_edit input=injected physical_input=0 present=verified focus=ok"
              << " shift_reverse=ok projections=ok tail=stable placement=ok bold=ok link=ok image=ok"
              << " backspace=2 delete=3 undo=6 redo=1 restored=ok frames=" << index_ << std::endl;
    return true;
  }

  static constexpr std::size_t frames() { return std::size(steps_); }
  bool complete() const { return index_ == frames(); }

 private:
  enum Sample { bold, bacon, shortened, link, chat, bare, image, bay };
  struct Line {
    Sample original;
    std::size_t row;
    std::string_view raw;
    const char* visible;
  };
  static constexpr Line lines_[] = {
      {bold, 1, "Dawn watch at **Beacon Point** · 06:40 local", "Dawn watch at Beacon Point · 06:40 local"},
      {bold, 1, "Dawn watch at **Bacon Point** · 06:40 local", "Dawn watch at Bacon Point · 06:40 local"},
      {bold, 1, "Dawn watch at **Beacon Poin**· 06:40 local", "Dawn watch at Beacon Poin· 06:40 local"},
      {link, 6, "- [x] Check the [tide chart](charts/tide.md)", "☑ Check the tide chart"},
      {link, 6, "- [x] Check the [tide chat](charts/tide.md)", "☑ Check the tide chat"},
      {link, 6, "- [x] Check the ", "☑ Check the "},
      {image, 17, "![海湾 · North Sound](sketch.png)", "[img] 海湾 · North Sound"},
      {image, 17, "![海 · North Sound](sketch.png)", "[img] 海 · North Sound"}};
  struct Step {
    unsigned key;
    Sample sample;
    std::size_t anchor, head, bytes;
    bool shift;
    std::size_t seed;
  };
  static constexpr auto keep = std::string_view::npos;
  static constexpr auto atom = lines_[link].raw.size() - lines_[bare].raw.size();
  static constexpr Step steps_[] = {
      // Start before ** and move to just after B. Reverse to the exact anchor.
      {117, bold, 14, 14, 0, false, 14}, {39, bold, 14, 17, 0, true, keep}, {37, bold, 14, 14, 0, true, keep},
      {39, bold, 17, 17, 0, false, keep}, {39, bold, 18, 18, 0, false, keep},
      {8, bacon, 17, 17, 1, false, keep}, {'Z', bold, 18, 18, 1, false, keep},
      {'Y', bacon, 17, 17, 1, false, keep}, {'Z', bold, 18, 18, 1, false, keep},
      // Cross the closing delimiter twice; replace t**<space> by **.
      {37, bold, 27, 27, 1, false, 30}, {39, bold, 28, 28, 1, false, keep}, {39, bold, 31, 31, 1, false, keep},
      {37, bold, 31, 30, 1, true, keep}, {37, bold, 31, 27, 1, true, keep},
      {46, shortened, 27, 27, 6, false, keep}, {'Z', bold, 31, 27, 6, false, keep},
      // Move from after ')' into the label. Delete its r, then the full link.
      {37, link, 26, 26, 6, false, lines_[link].raw.size()}, {37, link, 25, 25, 6, false, keep},
      {46, chat, 25, 25, 1, false, keep}, {'Z', link, 25, 25, 1, false, keep},
      {'N', link, 17, 27, 1, true, keep}, {8, bare, 16, 16, atom, false, keep}, {'Z', link, 17, 27, atom, false, keep},
      // The synthetic [img] marker is not a typing stop. Undo the deleted 湾 in source.
      {39, image, 5, 5, atom, false, 0}, {46, bay, 5, 5, 3, false, keep},
      {117, bay, 5, 5, 3, false, keep}, {'Z', image, 5, 5, 3, false, keep}};
  std::uint64_t revision_ = 0, tail_ = 0;
  std::size_t index_ = 0, count_ = 0;
  cgpui::FrameKey expected_{};
  float before_ = 0;

  bool inject(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto& step = steps_[index_];
    if (step.seed != keep) {
      auto& editor = scene.workspace.editor();
      const auto pos = editor.document().line_start(lines_[step.sample].row) + step.seed;
      if (!editor.select(pos, pos)) return fail("seed");
    }
    const auto code = step.key;
    const bool replay = code == 'Z' || code == 'Y';
    if (replay || code == 8 || code == 46) ++revision_;
    cx.test_context().dispatch_keystroke({
        .key_code = code, .modifiers = {.shift = step.shift, .control = replay || code == 'N'}});
    cx.request_render();
    return true;
  }

  bool fail(const char* why) const {
    std::cerr << "markdown.visible_edit failed step=" << index_ << " reason=" << why << '\n';
    return false;
  }
};
} // namespace markdown_probe

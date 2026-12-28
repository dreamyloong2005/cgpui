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

class VisibleBreakProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, const cgpui::FrameSample& frame) {
    const auto& editor = scene.workspace.editor();
    const auto& doc = editor.document();
    if (scene.workspace.preview_active() || editor.can_undo() || editor.can_redo() ||
        editor.history_bytes() || doc.blocks().size() != 10'000 ||
        doc.line(1) != lines_[bold].raw || doc.line(6) != lines_[task].raw) return fail("fixture");
    tail_ = doc.blocks().back().id;
    count_ = doc.line_count();
    revision_ = editor.revision();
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
    const auto& active = rich_ ? preview : source;
    if (w.preview_active() != rich_) return fail("wrong pane");
    if (w.search_open()) return fail("search open");
    if (!active.element_id || frame.input.keyboard_focus_element_owner != active.element_id)
      return fail("keyboard focus");
    if (w.composing() != draft_) return fail(draft_ ? "preedit lost" : "unexpected preedit");
    const auto sample = step.sample;
    const auto first = sample >= task ? task : bold;
    const auto changed = sample != first;
    if (editor.revision() != revision_ || editor.history_bytes() != step.history ||
        editor.can_undo() != changed || editor.can_redo() != step.redo) return fail("history");
    const auto row = first == task ? 6U : 1U;
    const auto base = doc.line_start(row);
    const auto bytes = doc.source();
    if (doc.line_count() != count_ + changed || doc.blocks().back().id != tail_ ||
        doc.blocks().size() != 10'000U + extra_block()) return fail("count or tail");
    if (changed) {
      const auto& left = lines_[first + 1];
      const auto& right = lines_[sample == first + 3 ? sample : first + 2];
      const auto next = base + left.raw.size() + 1;
      if (doc.line(row) != left.raw || doc.line_start(row + 1) != next || bytes[next - 1] != '\n' ||
          doc.line(row + 1) != right.raw || bytes.substr(0, base) != original.substr(0, base) ||
          bytes.substr(next + right.raw.size()) != original.substr(base + lines_[first].raw.size()))
        return fail("splice");
      // Paragraph lines share a block. The fresh unchecked task does not.
      const auto a = doc.block_at(base), b = doc.block_at(next);
      using enum cgpui::markdown::BlockKind;
      if (!a || !b || a->kind != (first == task ? list : paragraph) || b->kind != a->kind ||
          (a->id != b->id) != extra_block() || !doc.parsed_blocks() || doc.parsed_blocks() > 4)
        return fail("block structure");
    } else if (bytes != original) return fail("restoration");

    const auto current = row + (sample >= first + 2);
    const auto label = "Line " + std::to_string(current + 1) + " of " + std::to_string(doc.line_count()) + ": ";
    const auto& line = lines_[sample];
    if (source.value != label + std::string(line.raw) || preview.value != label + line.visible)
      return fail("projections");
    const auto at = doc.line_start(current);
    if (editor.anchor() != at + step.anchor || editor.head() != at + step.head || editor.table_range() ||
        (!draft_ && frame.statistics.text_selection_command_count != (step.anchor == step.head ? 0 : 2)))
      return fail("directed selection");
    const auto& ime = cx.platform_window.state().ime_text_input_placement;
    if (!ime || ime->surrounding_text != line.raw || ime->byte_offset != step.head ||
        ime->selection_anchor != step.anchor) return fail("input placement");
    if (++index_ < frames()) return inject(scene, cx, frame.key);
    std::cout << "markdown.visible_break input=injected physical_input=0 present=verified focus=ok"
              << " bold=ok task_link=ok reverse=ok preedit=ok commit=ok projections=ok placement=ok"
              << " tail=stable undo=7 redo=3 restored=ok frames=" << index_ << std::endl;
    return true;
  }

  static constexpr std::size_t frames() { return std::size(steps_); }
  bool complete() const { return index_ == frames(); }
  bool extra_block() const { return !complete() && steps_[index_].sample > task; }

 private:
  enum Sample { bold, dawn, point, typed, task, checked, unchecked, committed };
  struct Line { std::string_view raw; const char* visible; };
  static constexpr Line lines_[] = {
      {"Dawn watch at **Beacon Point** · 06:40 local", "Dawn watch at Beacon Point · 06:40 local"},
      {"Dawn watch at **Bea**", "Dawn watch at Bea"},
      {"**con Point** · 06:40 local", "con Point · 06:40 local"},
      {"**海con Point** · 06:40 local", "海con Point · 06:40 local"},
      {"- [x] Check the [tide chart](charts/tide.md)", "☑ Check the tide chart"},
      {"- [x] Check the [tide c](charts/tide.md)", "☑ Check the tide c"},
      {"- [ ] [art](charts/tide.md)", "☐ art"},
      {"- [ ] [潮art](charts/tide.md)", "☐ 潮art"}};
  struct Step {
    unsigned key;
    Sample sample;
    std::size_t anchor, head, history;
    bool redo;
  };
  static constexpr unsigned text = 0, preedit = 1, commit = 2;
  static constexpr auto b = std::string_view("**\n**").size();
  static constexpr auto t = std::string_view("](charts/tide.md)\n- [ ] [").size() + 1; // removed h
  static constexpr auto d = lines_[dawn].raw.size(), c = lines_[checked].raw.size();
  static constexpr Step steps_[] = {
      // Split Bea|con, inspect the left projection, then type on the right.
      {117, bold, 19, 19, 0, false}, {13, point, 2, 2, b, false}, {37, dawn, d, d, b, false},
      {'Z', bold, 19, 19, b, true}, {'Y', point, 2, 2, b, false}, {text, typed, 5, 5, b + 3, false},
      {'Z', point, 2, 2, b + 3, true}, {117, point, 2, 2, b + 3, true}, {'Z', bold, 19, 19, b + 3, true},
      // Shift+Left selects h backwards inside chart. Both halves must retain the destination.
      {117, task, 24, 24, b + 3, true}, {37, task, 24, 23, b + 3, true},
      {13, unchecked, 7, 7, t, false}, {37, checked, c, c, t, false}, {'Z', task, 24, 23, t, true},
      {'Y', unchecked, 7, 7, t, false}, {preedit, unchecked, 7, 7, t, false}, {13, unchecked, 7, 7, t, false},
      {commit, committed, 10, 10, t + 3, false}, {117, committed, 10, 10, t + 3, false},
      {'Z', unchecked, 7, 7, t + 3, true}, {'Z', task, 24, 23, t + 3, true},
      {'Y', unchecked, 7, 7, t + 3, true}, {'Z', task, 24, 23, t + 3, true}};
  std::uint64_t revision_ = 0, tail_ = 0;
  std::size_t index_ = 0, count_ = 0;
  bool rich_ = false, draft_ = false;
  cgpui::FrameKey expected_{};

  bool inject(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto& step = steps_[index_];
    const auto code = step.key;
    if (code == 117) rich_ = !rich_;
    if (code == 117 && rich_) {
      auto& editor = scene.workspace.editor();
      const auto at = editor.document().line_start(step.sample == task ? 6 : 1) + step.head;
      if (!editor.select(at, at)) return fail("seed");
    }
    const bool replay = code == 'Z' || code == 'Y';
    if (replay || code == text || code == commit || (code == 13 && !draft_)) ++revision_;
    if (code == text) {
      if (!scene.handle_event(cgpui::TextInput{.text = "海"}, cx).consumed) return fail("text");
    } else if (code == preedit || code == commit) {
      draft_ = code == preedit;
      using Phase = cgpui::ImeCompositionPhase;
      if (!scene.handle_event(cgpui::ImeComposition{.phase = draft_ ? Phase::update : Phase::commit,
                              .text = draft_ ? "chao" : "潮"}, cx).consumed) return fail("ime");
    } else cx.test_context().dispatch_keystroke({
        .key_code = code, .modifiers = {.shift = code == 37 && step.sample == task, .control = replay}});
    cx.request_render();
    return true;
  }

  bool fail(const char* why) const {
    std::cerr << "markdown.visible_break failed step=" << index_ << " reason=" << why << '\n';
    return false;
  }
};
} // namespace markdown_probe

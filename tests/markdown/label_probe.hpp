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

// Expand a backward selection in preview, type over the label, then
// undo in source. The brackets and hidden destination must survive.
class LabelProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame) {
    const auto& editor = scene.workspace.editor();
    const auto& doc = editor.document();
    if (scene.workspace.preview_active() || editor.can_undo() || editor.can_redo() ||
        editor.history_bytes() || doc.blocks().size() != 10'000) return fail("setup");
    for (const auto& item : targets_)
      if (doc.line(item.row) != item.raw) return fail("fixture");
    revision_ = editor.revision();
    lines_ = doc.line_count();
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
    const auto& item = target();
    const auto& action = step();
    const auto& focus = action.preview ? preview : source;
    if (workspace.composing() || workspace.search_open() || workspace.preview_active() != action.preview ||
        !focus.element_id || frame.input.keyboard_focus_element_owner != focus.element_id)
      return fail("focus");
    if (editor.revision() != revision_ || editor.history_bytes() != history_ ||
        editor.can_undo() != action.edited || editor.can_redo() != (!action.edited && history_ != 0))
      return fail("history");

    const auto pos = item.raw.find(item.label);
    const auto base = doc.line_start(item.row);
    const auto at = base + pos;
    const auto label = action.edited ? item.replacement : item.label;
    const auto bytes = doc.source();
    if (bytes.substr(0, at) != original.substr(0, at) || bytes.substr(at, label.size()) != label ||
        bytes.substr(at + label.size()) != original.substr(at + item.label.size())) return fail("splice");
    const auto range = action.partial ? item.part : label;
    const auto left = at + label.find(range);
    const auto right = left + range.size();
    if (editor.anchor() != right || editor.head() != (action.edited ? right : left) ||
        editor.table_range() || frame.statistics.text_selection_command_count != (action.edited ? 0 : 2))
      return fail("directed selection");
    auto raw = std::string(item.raw);
    raw.replace(pos, item.label.size(), label);
    const auto prefix = "Line " + std::to_string(item.row + 1) + " of " + std::to_string(lines_) + ": ";
    if (doc.line_count() != lines_ || doc.line(item.row) != raw ||
        source.value != prefix + raw || preview.value != prefix + item.prefix + std::string(label))
      return fail("projections");
    if (++index_ < frames()) return inject(scene, cx, frame.key);
    std::cout << "markdown.label input=injected physical_input=0 present=verified focus=ok"
              << " direction=backward link=ok image=ok destinations=unchanged projections=ok"
              << " undo=2 restored=ok frames=" << index_ << std::endl;
    return true;
  }

  static constexpr std::size_t frames() { return std::size(targets_) * std::size(steps_); }
  bool complete() const { return index_ == frames(); }

 private:
  struct Target {
    std::size_t row;
    std::string_view raw, label, part, replacement;
    const char* prefix;
  };
  static constexpr Target targets_[] = {
      {6, "- [x] Check the [tide chart](charts/tide.md)", "tide chart", "chart", "潮汐图", "☑ Check the "},
      {17, "![海湾 · North Sound](sketch.png)", "海湾 · North Sound", "海湾", "Lagoon 🌊", "[img] "},
  };
  struct Step { unsigned key; bool preview, partial, edited; };
  static constexpr Step steps_[] = {
      {117, true, true, false}, {'N', true, false, false}, {0, true, false, true},
      {117, false, false, true}, {'Z', false, false, false},
  };
  std::size_t index_ = 0, lines_ = 0, history_ = 0;
  std::uint64_t revision_ = 0;
  cgpui::FrameKey expected_{};

  const Target& target() const { return targets_[index_ / std::size(steps_)]; }
  const Step& step() const { return steps_[index_ % std::size(steps_)]; }

  bool inject(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto& item = target();
    const auto code = step().key;
    if (step().partial) {
      auto& editor = scene.workspace.editor();
      const auto at = editor.document().line_start(item.row) + item.raw.find(item.part);
      if (!editor.select(at + item.part.size(), at)) return fail("selection");
    }
    if (!code) {
      if (!scene.handle_event(cgpui::TextInput{.text = std::string(item.replacement)}, cx).consumed)
        return fail("text rejected");
      history_ = item.label.size() + item.replacement.size();
      ++revision_;
    } else {
      cx.test_context().dispatch_keystroke({
          .key_code = code, .modifiers = {.shift = code == 'N', .control = code != 117}});
      if (code == 'Z') ++revision_;
    }
    cx.request_render();
    return true;
  }

  bool fail(const char* reason) const {
    std::cerr << "markdown.label failed step=" << index_ << " reason=" << reason << '\n';
    return false;
  }
};

} // namespace markdown_probe

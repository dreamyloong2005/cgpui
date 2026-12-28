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

// A caret inside the link and a UTF-8 range inside the image alt text.
// Keep the link's redo entry until the image destination is actually edited.
class DestinationProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame) {
    const auto& editor = scene.workspace.editor();
    const auto& doc = editor.document();
    if (scene.workspace.preview_active() || editor.can_undo() || editor.can_redo() ||
        editor.history_bytes() || doc.blocks().size() != 10'000) return fail("setup");
    for (const auto& item : targets_)
      if (doc.line(item.row) != item.raw) return fail("fixture");
    lines_ = doc.line_count();
    revision_ = editor.revision();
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
    const auto& active = action.preview ? preview : source;
    if (workspace.composing() || workspace.search_open() || workspace.preview_active() != action.preview ||
        !active.element_id || frame.input.keyboard_focus_element_owner != active.element_id)
      return fail("focus");
    const bool changed = action.position == Position::edited;
    if (editor.revision() != revision_ || editor.history_bytes() != history_ ||
        editor.can_undo() != changed || editor.can_redo() != (!changed && history_ != 0))
      return fail("history");

    const auto base = doc.line_start(item.row);
    const auto at = item.raw.find(item.url);
    const auto offset = base + at;
    const auto end = offset + (changed ? item.replacement.size() : item.url.size());
    const auto label = base + item.raw.find(item.label);
    const bool on_label = action.position == Position::label;
    const auto anchor = on_label ? label : changed ? end : offset;
    const auto head = on_label ? label + item.selection : end;
    if (editor.anchor() != anchor || editor.head() != head || editor.table_range())
      return fail("selection");
    if (action.key == 'P') {
      const auto& ime = cx.platform_window.state().ime_text_input_placement;
      if (!ime || ime->surrounding_text != item.raw || ime->selection_anchor != at ||
          ime->byte_offset != end - base) return fail("source input range");
    }

    const auto bytes = doc.source();
    auto raw = std::string(item.raw);
    if (changed) {
      raw.replace(at, item.url.size(), item.replacement);
      if (bytes.size() != original.size() - item.url.size() + item.replacement.size() ||
          bytes.substr(0, offset) != original.substr(0, offset) ||
          bytes.substr(offset, item.replacement.size()) != item.replacement ||
          bytes.substr(end) != original.substr(offset + item.url.size())) return fail("splice");
    } else if (bytes != original) return fail("original bytes");
    const auto prefix = "Line " + std::to_string(item.row + 1) + " of " + std::to_string(lines_) + ": ";
    if (doc.line_count() != lines_ || doc.line(item.row) != raw ||
        source.value != prefix + raw || preview.value != prefix + item.rich) return fail("projections");
    if (++index_ < frames()) return inject(scene, cx, frame.key);
    std::cout << "markdown.destination input=injected physical_input=0 present=verified focus=ok"
              << " link=ok image=ok projections=ok undo=2 restored=ok frames=" << index_ << std::endl;
    return true;
  }

  static constexpr std::size_t frames() { return std::size(targets_) * std::size(steps_); }
  bool complete() const { return index_ == frames(); }

 private:
  struct Target {
    std::size_t row;
    std::string_view raw;
    const char* rich;
    std::string_view label;
    std::size_t selection;
    std::string_view url, replacement;
  };
  static constexpr Target targets_[] = {
      {6, "- [x] Check the [tide chart](charts/tide.md)", "☑ Check the tide chart",
       "chart", 0, "charts/tide.md", "../maps/tide(v2).html"},
      {17, "![海湾 · North Sound](sketch.png)", "[img] 海湾 · North Sound",
       "海湾", std::string_view("海湾").size(), "sketch.png", "photos/海湾(2).webp"},
  };
  enum class Position { label, url, edited };
  struct Step { unsigned key; bool preview; Position position; };
  static constexpr Step steps_[] = {
      {117, true, Position::label}, {'P', false, Position::url},
      {0, false, Position::edited}, {117, true, Position::edited},
      {'Z', true, Position::url}, {117, false, Position::url},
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
    if (step().position == Position::label) {
      auto& editor = scene.workspace.editor();
      const auto at = editor.document().line_start(item.row) + item.raw.find(item.label);
      if (!editor.select(at, at + item.selection)) return fail("label");
    }
    if (!code) {
      if (!scene.handle_event(cgpui::TextInput{.text = std::string(item.replacement)}, cx).consumed)
        return fail("text rejected");
      // Neither replacement shares a prefix or suffix with its old path.
      history_ = item.url.size() + item.replacement.size();
      ++revision_;
    } else {
      cx.test_context().dispatch_keystroke({
          .key_code = code, .modifiers = {.shift = code == 'P', .control = code != 117}});
      if (code == 'Z') ++revision_;
    }
    cx.request_render();
    return true;
  }

  bool fail(const char* reason) const {
    std::cerr << "markdown.destination failed step=" << index_ << " reason=" << reason << '\n';
    return false;
  }
};

} // namespace markdown_probe

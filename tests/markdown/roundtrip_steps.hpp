#pragma once

#include "roundtrip_files.hpp"
#include "cgpui/ui/observation/frame.hpp"

#include <algorithm>
#include <iostream>

namespace markdown_probe {

// TestApp and the opt-in window runner use the same expectations. Initial
// and cross-block ranges are set on the model, not synthesized pointer drags.
class RoundTripSteps {
 public:
  explicit RoundTripSteps(const RoundTripFiles& files) : files_(files) {}
  bool complete() const { return index_ == std::size(steps_); }
  std::size_t count() const { return index_; }

  template<class Send>
  bool advance(lab::markdown::Scene& scene, const cgpui::FrameSample& frame, Send send) {
    if (complete() || !scene.ready || !scene.loaded()) return fail("not ready");
    auto& w = scene.workspace;
    auto& editor = w.editor();
    const auto& doc = editor.document();
    const auto& step = steps_[index_];
    const auto& expected = step.fence ? files_.fenced : step.edited ? files_.edited : files_.original;
    if (doc.source() != expected || doc.blocks().size() != 10'000U - step.fence ||
        !same_parse(doc)) return fail("bytes or parse");
    if (!index_) tail_ = doc.blocks().back().id;
    if (doc.blocks().back().id != tail_ || (index_ > 1 && doc.parsed_blocks() > 4))
      return fail("non-local parse");
    if (w.composing() || w.preview_active() != step.preview || editor.can_undo() != step.edited ||
        editor.can_redo() != (index_ >= 5)) return fail("pane or history");
    const auto phrase = step.edited ? files_.replacement : files_.phrase;
    const auto start = expected.find(phrase);
    const auto end = start + phrase.size();
    const auto other = expected.find(files_.second) + files_.second.size();
    if (index_) {
      const auto anchor = step.range ? other : end;
      const auto head = step.range || !step.edited ? start : end;
      if (editor.anchor() != anchor || editor.head() != head || editor.table_range())
        return fail("directed selection");
      const auto strips = step.range ? 4U : step.edited ? 0U : 2U;
      if (frame.statistics.text_selection_command_count != strips) return fail("selection paint");
      const auto source = std::ranges::find(frame.nodes, "Markdown source", &cgpui::NodeSample::name);
      const auto preview = std::ranges::find(frame.nodes, "Markdown preview", &cgpui::NodeSample::name);
      if (source == frame.nodes.end() || preview == frame.nodes.end()) return fail("nodes");
      const auto& focus = step.preview ? *preview : *source;
      if (!focus.element_id || focus.element_id != frame.input.keyboard_focus_element_owner)
        return fail("focus");
      const auto line = step.fence ? 7U : 6U;
      const auto label = "Line " + std::to_string(line + 1) + " of " + std::to_string(doc.line_count()) + ": ";
      const auto raw = label + std::string(doc.line(line));
      const auto rich = step.fence ? raw : label + "☑ " + std::string(phrase);
      if (source->value != raw || preview->value != rich) return fail("projections");
    }
    if (!files_.verify(index_ >= 8) || (index_ == 8 && !scene.status().contains("saved")) ||
        (index_ == 10 && !scene.status().contains("Cannot"))) return fail("save");
    if (!index_ && !editor.select(end, start)) return fail("phrase");
    if (index_ == 2 && !editor.select(other, start)) return fail("tasks");
    ++index_;
    if (complete()) return true;
    if (!step.key) return send(cgpui::TextInput{.text = std::string(files_.replacement)});
    return send(cgpui::KeyboardKey{.key_code = step.key,
        .modifiers = {.shift = step.key == 'G', .control = step.key != 117}});
  }

 private:
  struct Step {
    bool preview, edited, fence, range;
    unsigned key; // Sent after checking the frame. 0 = text input.
  };
  static constexpr Step steps_[] = {
      {false, false, false, false, 117},
      {true, false, false, false, 0},
      {true, true, false, false, 'G'},
      {true, true, true, true, 117},
      {false, true, true, true, 'Z'},
      {false, true, false, true, 'Z'},
      {false, false, false, false, 117},
      {true, false, false, false, 'S'},
      {true, false, false, false, 'Y'},
      {true, true, false, false, 'S'},
      {true, true, false, false, 0},
  };
  const RoundTripFiles& files_;
  std::uint64_t tail_ = 0;
  std::size_t index_ = 0;

  static bool same_parse(const cgpui::markdown::Document& doc) {
    cgpui::markdown::Document full;
    if (!full.reset(doc.source()) || full.line_count() != doc.line_count()) return false;
    for (std::size_t i = 0; i < doc.line_count(); ++i)
      if (doc.line_start(i) != full.line_start(i)) return false;
    return std::ranges::equal(doc.blocks(), full.blocks(), [](auto a, auto b) {
      return a.kind == b.kind && a.begin == b.begin && a.end == b.end;
    });
  }

  bool fail(const char* reason) const {
    std::cerr << "markdown.roundtrip step=" << index_ << " failed: " << reason << '\n';
    return false;
  }
};

} // namespace markdown_probe

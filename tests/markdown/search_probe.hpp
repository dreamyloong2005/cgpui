#pragma once

#include "../../examples/markdown/scene.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>

namespace markdown_probe {

// The two matches are in different block kinds: a heading and an image
// label. A replace-current implementation cannot satisfy this round trip.
class SearchProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame) {
    const auto& workspace = scene.workspace;
    const auto& editor = workspace.editor();
    if (workspace.search_open() || workspace.preview_active() || editor.head() || editor.anchor() ||
        editor.can_undo() || editor.can_redo() || editor.history_bytes()) return fail("setup");
    const auto original = editor.document().source();
    const auto first = original.find(needle), last = original.rfind(needle);
    if (first != 2 || last <= first || original.find(needle, first + needle.size()) != last ||
        editor.document().line_at(last) != 17) return fail("sample");
    edited_ = original;
    edited_.replace(last, needle.size(), replacement);
    edited_.replace(first, needle.size(), replacement);
    caret_ = last - needle.size() + 2 * replacement.size();
    device_ = frame.backend;
    return inject(scene, cx, frame.key);
  }

  bool observe(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
               const cgpui::FrameSample& frame, const cgpui::NodeSample& source,
               const cgpui::NodeSample& preview, std::string_view original) {
    if (frame.key != expected_ || frame.statistics.present_count != 1 ||
        frame.statistics.frame_index != cx.frame_index || !native_probe::same_device(device_, frame.backend) ||
        frame.backend.device_generation != device_.device_generation) return fail("unexpected present");
    const auto& workspace = scene.workspace;
    const auto& editor = workspace.editor();
    const auto& doc = editor.document();
    const bool open = step_ < 6, changed = step_ == 5 || step_ == 6;
    if (workspace.search_open() != open || workspace.preview_active() || workspace.composing() ||
        editor.can_undo() != changed || editor.can_redo() != (step_ == 7) ||
        doc.source() != (changed ? std::string_view(edited_) : original)) return fail("history or bytes");

    const auto find = std::ranges::find(frame.nodes, "Markdown find", &cgpui::NodeSample::name);
    const auto replace = std::ranges::find(frame.nodes, "Markdown replacement", &cgpui::NodeSample::name);
    if (open) {
      if (find == frame.nodes.end() || replace == frame.nodes.end() ||
          find->role != cgpui::AccessibilityRole::text_input ||
          replace->role != cgpui::AccessibilityRole::text_input ||
          find->value != (step_ >= 1 ? needle : "") ||
          replace->value != (step_ >= 4 ? replacement : "")) return fail("fields");
    } else if (find != frame.nodes.end() || replace != frame.nodes.end()) return fail("panel still visible");

    const auto anchor = changed ? caret_ : step_ >= 2 ? 2U : 0U;
    const auto head = changed ? caret_ : step_ >= 2 ? 2 + needle.size() : 0U;
    if (editor.anchor() != anchor || editor.head() != head) return fail("selection");
    const auto prefix = std::string(changed ? "Line 18 of " : "Line 1 of ") +
                        std::to_string(doc.line_count()) + ": ";
    const auto* raw = changed ? "![海湾 · 北湾](sketch.png)" : "# North Sound  /  Tide survey";
    const auto* rich = changed ? "[img] 海湾 · 北湾" : "North Sound  /  Tide survey";
    if (source.value != prefix + raw || preview.value != prefix + rich) return fail("projections");
    if (++step_ < 8) return inject(scene, cx, frame.key);
    std::cout << "markdown.search input=injected physical=unverified present=verified fields=ok"
              << " projections=ok replaced=2 undo=1 restored=ok frames=8" << std::endl;
    return true;
  }

  bool complete() const { return step_ == 8; }

 private:
  static constexpr std::string_view needle = "North Sound", replacement = "北湾";
  unsigned step_ = 0;
  std::size_t caret_ = 0;
  std::string edited_;
  cgpui::RendererBackendInfo device_;
  cgpui::FrameKey expected_{};

  bool inject(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto press = [&](unsigned code, bool control = false, bool shift = false) {
      cx.test_context().dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift, .control = control}});
    };
    switch (step_) {
      case 0: press('F', true); break;
      case 1:
      case 4: {
        const auto value = step_ == 1 ? needle : replacement;
        if (!scene.handle_event(cgpui::TextInput{.text = std::string(value)}, cx).consumed)
          return fail("text rejected");
        break;
      }
      case 2: press(13); break;
      case 3: press('H', true); break;
      case 5: press(13, true, true); break;
      case 6: press(27); break;
      case 7: press('Z', true); break;
      default: return fail("unexpected action");
    }
    cx.request_render();
    return true;
  }

  bool fail(std::string_view reason) const {
    std::cerr << "markdown.search failed: " << reason << " step=" << step_ << '\n';
    return false;
  }
};

} // namespace markdown_probe

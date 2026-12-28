#pragma once

#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "table_format_pixels.hpp"

#include <cstdint>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace markdown_probe {

// Expand from the bottom right through the rule to the header. Keep the
// reverse selection live for every edit, undo, redo and second toggle.
class TableFormatProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame, cgpui::FrameObserver& observer) {
    auto& editor = scene.workspace.editor();
    const auto& doc = editor.document();
    if (scene.workspace.preview_active() || editor.can_undo() || editor.can_redo() ||
        editor.history_bytes() || doc.blocks().size() != 10'000 || !editor.find("8.1 m"))
      return fail("fixture");
    revision_ = editor.revision();
    tail_ = doc.blocks().back().id;
    lines_ = doc.line_count();
    begin_ = doc.line_start(9);
    end_ = doc.line_start(13);
    pixels_.begin(observer, frame);
    return inject(cx, frame.key);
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
    const bool rich = index_ + 1 != frames();
    const auto& active = rich ? preview : source;
    if (w.composing() || w.search_open() || w.preview_active() != rich || w.first_line() ||
        w.visible_lines() < 13 || !active.element_id || active.element_id != frame.input.keyboard_focus_element_owner)
      return fail("focus or viewport");
    if (editor.revision() != revision_ || editor.can_undo() != (step.applied != 0) ||
        editor.can_redo() != (step.applied < step.depth) || editor.history_bytes() != step.bytes)
      return fail("history");

    const std::string mark(step.marker);
    const auto wrap = [&](const char* label) { return mark + label + mark; };
    const auto header = wrap("Station") + " | " + wrap("Depth") + " | Visibility";
    const auto east = wrap("East pier") + " | " + wrap("3.4 m") + " | Clear";
    const auto south = wrap("South buoy") + " | " + wrap("8.1 m") + " | Haze";
    const auto table = header + "\n:--- | ---: | ---:\n" + east + "\n" + south + "\n";
    const auto bytes = doc.source();
    const auto block = doc.block_at(begin_);
    if (doc.line_count() != lines_ || doc.blocks().size() != 10'000 || doc.blocks().back().id != tail_ ||
        !block || block->kind != cgpui::markdown::BlockKind::table || block->begin != begin_ ||
        doc.line_start(13) != begin_ + table.size() || bytes.substr(begin_, table.size()) != table ||
        bytes.substr(0, begin_) != original.substr(0, begin_) ||
        bytes.substr(begin_ + table.size()) != original.substr(end_) ||
        (mark.empty() && bytes != original)) return fail("table or splice");

    const bool range = index_ && rich;
    const std::size_t row = index_ < 2 ? 2 : index_ == 2 ? 1 : 0;
    const std::size_t line = row == 0 ? 9 : 10 + row;
    const auto a = doc.line_start(line) + (index_ ? 0 : 13);
    const auto b = a + (!index_ ? 5 : row == 2 ? 10 : row == 1 ? 9 : 7 + 2 * mark.size());
    const cgpui::markdown::TableRange rectangle{9, 2, 1, row, 0};
    if (editor.anchor() != a || editor.head() != b ||
        (range ? editor.table_range() != rectangle : editor.table_range().has_value()) ||
        frame.statistics.text_selection_command_count != (range ? (3 - row) * 3 : 2))
      return fail("selection");
    const auto label = "Line " + std::to_string(line + 1) + " of " + std::to_string(lines_) + ": ";
    const auto suffix = range ? "  [Cells 3:2 to " + std::to_string(row + 1) + ":1]" : "";
    const auto plain = row == 2 ? "South buoy │ 8.1 m │ Haze" :
                       row == 1 ? "East pier │ 3.4 m │ Clear" : "Station │ Depth │ Visibility";
    if (source.value != label + (row == 2 ? south : row == 1 ? east : header) + suffix ||
        preview.value != label + plain + suffix) return fail("projections");
    if (capture() && (!preview.bounds || !pixels_.check(cx, frame, *preview.bounds, index_ - 3, mark == "~~")))
      return fail("preview pixels");
    if (++index_ < frames()) return inject(cx, frame.key);
    std::cout << "markdown.table.format input=injected physical_input=0 present=verified focus=ok"
              << " direction=backward cells=6 rule=skipped projections=ok tail=stable"
              << " strike=ok toggle=ok bold=ok italic=ok undo=5 redo=1 restored=ok"
              << " readback=" << TableFormatPixels::captures << " frames=" << index_ << std::endl;
    return true;
  }

  static constexpr std::size_t frames() { return std::size(steps_); }
  bool complete() const { return index_ == frames(); }

 private:
  // A single history splice from Station through the last m, not Haze.
  static constexpr std::string_view span =
      "Station | Depth | Visibility\n:--- | ---: | ---:\nEast pier | 3.4 m | Clear\nSouth buoy | 8.1 m";
  static constexpr auto cost = 2 * span.size() + 24;
  struct Step {
    unsigned key;
    const char* marker;
    std::size_t applied, depth, bytes;
  };
  static constexpr Step steps_[] = {
      {117, "", 0, 0, 0}, {37, "", 0, 0, 0}, {38, "", 0, 0, 0}, {38, "", 0, 0, 0},
      {'X', "~~", 1, 1, cost}, {'Z', "", 0, 1, cost}, {'Y', "~~", 1, 1, cost},
      {'X', "", 2, 2, 2 * cost}, {'Z', "~~", 1, 2, 2 * cost}, {'Z', "", 0, 2, 2 * cost},
      {'B', "**", 1, 1, cost}, {'Z', "", 0, 1, cost},
      {'I', "*", 1, 1, cost - 12}, {'Z', "", 0, 1, cost - 12}, {117, "", 0, 1, cost - 12}};
  TableFormatPixels pixels_;
  cgpui::FrameKey expected_{};
  std::uint64_t revision_ = 0, tail_ = 0;
  std::size_t index_ = 0, lines_ = 0, begin_ = 0, end_ = 0;

  bool capture() const { return index_ >= 3 && index_ - 3 < TableFormatPixels::captures; }

  bool inject(const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    const auto code = steps_[index_].key;
    const bool arrow = code == 37 || code == 38;
    if (!arrow && code != 117) ++revision_;
    cx.test_context().dispatch_keystroke({
        .key_code = code, .modifiers = {.shift = arrow || code == 'X', .control = code != 117}});
    if (capture()) return pixels_.request(cx) || fail("capture request");
    cx.request_render();
    return true;
  }

  bool fail(const char* why) const {
    std::cerr << "markdown.table.format failed step=" << index_ << " reason=" << why << '\n';
    return false;
  }
};
} // namespace markdown_probe

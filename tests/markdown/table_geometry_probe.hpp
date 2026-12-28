#pragma once

#include "../../examples/markdown/scene.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <string_view>

namespace markdown_probe {

// Only the delimiter line changes. Sample the following, unchanged line
// in both panes, with a collapsed selection so no range highlight moves.
class TableGeometryProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame, cgpui::FrameObserver& observer) {
    auto& editor = scene.workspace.editor();
    if (scene.workspace.preview_active() || !editor.find("Clear") ||
        !editor.select(editor.head(), editor.head())) return fail("setup");
    device_ = frame.backend;
    scale_ = frame.scale.value;
    viewport_ = frame.viewport;
    observer_ = &observer;
    cx.test_context().dispatch_keystroke({.key_code = 117}); // F6: edit in preview.
    return capture(cx, frame.key);
  }

  bool observe(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
               const cgpui::FrameSample& frame, const cgpui::NodeSample& source,
               const cgpui::NodeSample& preview, std::string_view original) {
    const auto image = ticket_.pixels();
    if (frame.key != expected_ || frame.statistics.present_count != 1 ||
        frame.statistics.frame_index != cx.frame_index || !native_probe::same_device(device_, frame.backend) ||
        frame.backend.device_generation != device_.device_generation || frame.scale.value != scale_ ||
        frame.viewport.width != viewport_.width || frame.viewport.height != viewport_.height ||
        !(viewport_.width > 0 && viewport_.height > 0) || !source.bounds || !preview.bounds ||
        ticket_.status() != cgpui::CaptureStatus::ready || !ticket_.frame() ||
        ticket_.frame()->key != frame.key || !image || !image->valid()) return fail("capture");

    const auto& workspace = scene.workspace;
    const auto& editor = workspace.editor();
    const auto& doc = editor.document();
    const auto start = doc.line_start(11);
    const auto prefix = "Line 12 of " + std::to_string(doc.line_count()) + ": ";
    const bool changed = step_ == 1;
    using enum cgpui::markdown::TableAlignment;
    if (workspace.first_line() || workspace.visible_lines() < 13 || workspace.composing() ||
        !workspace.preview_active() || editor.can_undo() != changed || editor.can_redo() != (step_ == 2) ||
        editor.table_alignment() != (changed ? left : right) ||
        editor.table_cell() != cgpui::markdown::TableCell{1, 2, start + 20, start + 25} ||
        editor.anchor() != start + 25 || editor.head() != editor.anchor()) return fail("cell or history");
    if (source.value != prefix + "East pier | 3.4 m | Clear" ||
        preview.value != prefix + "East pier │ 3.4 m │ Clear" ||
        doc.line(10) != (changed ? ":--- | ---: | :---" : ":--- | ---: | ---:") ||
        doc.source().size() != original.size() || doc.source().substr(start) != original.substr(start) ||
        doc.source().substr(0, doc.line_start(10)) != original.substr(0, doc.line_start(10)) ||
        (!changed && doc.source() != original)) return fail("source or preview");

    if (!step_) {
      original_ = image;
      cx.test_context().dispatch_keystroke({.key_code = 'L', .modifiers = {.shift = true, .control = true}});
    } else {
      if (image->width != original_->width || image->height != original_->height ||
          image->encoding != original_->encoding) return fail("surface changed");
      if (!compare(*image, frame, cx, *source.bounds, *preview.bounds)) return fail("pixels");
      if (changed) cx.test_context().dispatch_keystroke({.key_code = 'Z', .modifiers = {.control = true}});
    }
    if (++step_ < 3) return capture(cx, frame.key);
    ticket_ = {};
    original_.reset();
    cx.test_context().dispatch_keystroke({.key_code = 117}); // Return to source for the next suite.
    std::cout << "markdown.table.geometry input=injected physical=unverified frames=3"
              << " alignment=right-left-right readback=verified restored=ok" << std::endl;
    return true;
  }

  bool complete() const { return step_ == 3; }

 private:
  unsigned step_ = 0;
  float scale_ = 0;
  cgpui::Size viewport_{};
  cgpui::FrameObserver* observer_ = nullptr;
  cgpui::CaptureTicket ticket_;
  cgpui::FrameKey expected_{};
  cgpui::RendererBackendInfo device_;
  std::shared_ptr<const cgpui::RendererFramePixels> original_;

  bool capture(const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    ticket_ = observer_->request_capture(cx.runtime, cx.window_runtime_id);
    return ticket_.status() == cgpui::CaptureStatus::pending || fail("request");
  }

  bool compare(const cgpui::RendererFramePixels& image, const cgpui::FrameSample& frame,
               const cgpui::ViewContext& cx, cgpui::Rect source, cgpui::Rect preview) const {
    const auto sx = image.width / viewport_.width, sy = image.height / viewport_.height;
    const auto diff = [&](cgpui::Rect pane, float from, float to) {
      const auto x0 = pane.origin.x + 12, y0 = pane.origin.y + 12 + 11 * 27;
      if (!(0 <= from && from < to && to <= pane.size.width - 24)) return -1;
      int changed = 0;
      for (auto y = std::ceil(y0 * sy); y < (y0 + 20) * sy; ++y) {
        for (auto x = std::ceil((x0 + from) * sx); x < (x0 + to) * sx; ++x) {
          const auto a = image.pixel_rgba8(static_cast<unsigned>(x), static_cast<unsigned>(y));
          const auto b = original_->pixel_rgba8(static_cast<unsigned>(x), static_cast<unsigned>(y));
          if (!a || !b) return -1;
          if (*a != *b) ++changed;
        }
      }
      return changed;
    };
    // Independent widths from the fixed sample, not the layout under test.
    const auto theme = cgpui::workbench_theme(cx.runtime.system_appearance());
    const auto width = [&](std::string_view s) {
      return cgpui::measure_text(s, theme.font, 14, frame.scale).logical_size.width;
    };
    const auto station = std::max({36.F, width("Station"), width("East pier"), width("South buoy")});
    const auto depth = std::max({36.F, width("Depth"), width("3.4 m"), width("8.1 m")});
    const auto start = station + depth + 40; // 10 logical pixels either side of each column.
    const auto clear = width("Clear");
    const auto inner = std::max({36.F, width("Visibility"), clear, width("Haze")});
    const auto raw = diff(source, 0, source.size.width - 24);
    const auto control = diff(preview, 0, start);
    const auto target = diff(preview, start, start + inner + 20);
    // Check the newly occupied left edge separately. The end caret moving
    // alone must not pass the probe when the glyphs are still right aligned.
    const auto leading = diff(preview, start + 8, start + 10 + std::min(clear - 4, inner - clear - 2));
    std::cout << "markdown.table.geometry step=" << step_ << " changed=" << target
              << " leading=" << leading << " control=" << control << " source=" << raw << '\n';
    return !raw && !control && (step_ == 1 ? target >= 24 && leading >= 8 : !target && !leading);
  }

  bool fail(std::string_view reason) const {
    std::cerr << "markdown.table.geometry failed: " << reason << " step=" << step_ << '\n';
    return false;
  }
};
} // namespace markdown_probe

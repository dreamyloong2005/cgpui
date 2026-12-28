#pragma once

#include "../../examples/markdown/scene.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <iostream>

namespace markdown_probe {

// Capture the *non-head* row. Its caret, text and layout do not change
// on Escape, so a linear highlight of just the head cannot pass.
class TableRangeProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame, cgpui::FrameObserver& observer) {
    auto& editor = scene.workspace.editor();
    if (scene.workspace.preview_active() || !editor.find("East pier")) return fail("setup");
    device_ = frame.backend;
    observer_ = &observer;
    return inject(cx, frame.key, 117); // F6
  }

  bool observe(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
               const cgpui::FrameSample& frame, const cgpui::NodeSample& source,
               const cgpui::NodeSample& preview, std::string_view original) {
    auto& editor = scene.workspace.editor();
    const auto& doc = editor.document();
    if (frame.key != expected_ || frame.statistics.present_count != 1 ||
        frame.statistics.frame_index != cx.frame_index || !native_probe::same_device(device_, frame.backend) ||
        device_.device_generation != frame.backend.device_generation || !scene.workspace.preview_active() ||
        scene.workspace.first_line() || !source.bounds || !preview.bounds) return fail("frame");
    if (step_ == 0) return inject(cx, frame.key, 39);
    if (step_ == 1) {
      if (editor.copy_table_range() != "East pier\t3.4 m") return fail("first row");
      return inject(cx, frame.key, 40);
    }
    const bool pasted = step_ == 3;
    const bool aligned = step_ == 5;
    const bool escaped = step_ == 7;
    const auto prefix = "Line 13 of " + std::to_string(doc.line_count()) + ": ";
    const auto suffix = escaped ? "" : "  [Cells 2:1 to 3:2]";
    if (source.value != prefix + (pasted ? "Bay | 7.5 m | Haze" : "South buoy | 8.1 m | Haze") + suffix ||
        preview.value != prefix + (pasted ? "Bay │ 7.5 m │ Haze" : "South buoy │ 8.1 m │ Haze") + suffix ||
        doc.line(10) != (aligned ? ":--- | :---: | ---:" : ":--- | ---: | ---:") || doc.line(11) !=
        (pasted ? "港 | 2.2 m | Clear" : "East pier | 3.4 m | Clear") ||
        (!pasted && !aligned && doc.source() != original) || editor.can_undo() != (pasted || aligned) ||
        editor.can_redo() != (step_ >= 4 && !aligned)) return fail("projections or history");
    if (!escaped && editor.table_range() != cgpui::markdown::TableRange{9, 1, 0, 2, 1})
      return fail("rectangle");
    if (aligned && (editor.copy_table_range() != "East pier\t3.4 m\nSouth buoy\t8.1 m" ||
                    frame.statistics.text_selection_command_count != 6)) return fail("alignment selection");
    if (pasted || aligned) return inject(cx, frame.key, 'Z');
    if (step_ == 4) return inject(cx, frame.key, 'C');
    if (step_ == 6) return inject(cx, frame.key, 27);
    const auto image = ticket_.pixels();
    if (ticket_.status() != cgpui::CaptureStatus::ready || !ticket_.frame() ||
        ticket_.frame()->key != frame.key || !image || !image->valid()) return fail("capture");
    if (frame.statistics.text_selection_command_count != (escaped ? 2u : 6u)) return fail("selection commands");
    if (step_ == 2) {
      selected_ = image;
      // Use the model's paste boundary, not the system clipboard.
      if (editor.copy_table_range() != "East pier\t3.4 m\nSouth buoy\t8.1 m" ||
          !editor.paste_table_range("港\t2.2 m\r\nBay\t7.5 m")) return fail("paste");
      return inject(cx, frame.key, 0);
    }
    if (editor.table_range() || image->width != selected_->width || image->height != selected_->height ||
        image->encoding != selected_->encoding) return fail("Escape");
    const auto changed = [&](cgpui::Rect pane, unsigned line, int from, int to) {
      const auto sx = image->width / frame.viewport.width, sy = image->height / frame.viewport.height;
      const auto x0 = pane.origin.x + 12, y0 = pane.origin.y + 12 + line * 27;
      int n = 0;
      for (int y = 1; y < 17; ++y)
        for (int x = from; x < to; ++x) {
          const auto u = static_cast<unsigned>((x0 + x) * sx), v = static_cast<unsigned>((y0 + y) * sy);
          const auto a = image->pixel_rgba8(u, v), b = selected_->pixel_rgba8(u, v);
          if (!a || !b) return -1;
          if (*a != *b) ++n;
        }
      return n;
    };
    const auto raw = changed(*source.bounds, 11, 3, 42);
    const auto rich = changed(*preview.bounds, 11, 3, 42);
    if (raw < 100 || rich < 100 || changed(*preview.bounds, 11, 220, 275) ||
        changed(*source.bounds, 10, 3, 120) || changed(*preview.bounds, 10, 3, 120))
      return fail("range pixels");
    ticket_ = {};
    selected_.reset();
    std::cout << "markdown.table.range input=injected cells=4 clipboard=not-used align=ok undo=2 restored=ok"
              << " changed_source=" << raw << " changed_preview=" << rich << " control=0" << std::endl;
    cx.test_context().dispatch_keystroke({.key_code = 117});
    ++step_;
    return true;
  }

  bool complete() const { return step_ == 8; }

 private:
  int step_ = -1;
  cgpui::FrameObserver* observer_ = nullptr;
  cgpui::CaptureTicket ticket_;
  cgpui::FrameKey expected_{};
  cgpui::RendererBackendInfo device_;
  std::shared_ptr<const cgpui::RendererFramePixels> selected_;

  bool inject(const cgpui::ViewContext& cx, cgpui::FrameKey key, unsigned code) {
    ++step_;
    expected_ = key;
    ++expected_.present_sequence;
    const bool shift = code == 39 || code == 40 || code == 'C';
    if (code) cx.test_context().dispatch_keystroke({
        .key_code = code, .modifiers = {.shift = shift, .control = shift || code == 'Z'}});
    if (step_ == 2 || step_ == 7) {
      ticket_ = observer_->request_capture(cx.runtime, cx.window_runtime_id);
      return ticket_.status() == cgpui::CaptureStatus::pending || fail("request");
    }
    cx.request_render();
    return true;
  }

  bool fail(std::string_view why) const {
    std::cerr << "markdown.table.range failed step=" << step_ << " reason=" << why << '\n';
    return false;
  }
};

} // namespace markdown_probe

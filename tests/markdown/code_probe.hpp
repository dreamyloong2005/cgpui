#pragma once

#include "../../examples/markdown/scene.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <cmath>
#include <iostream>

namespace markdown_probe {

// Read the unchanged body of a fence while changing only the info word.
// The adjacent identifier is a control for layout shifts and tint changes.
class CodeProbe {
 public:
  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame, cgpui::FrameObserver& observer) {
    auto& editor = scene.workspace.editor();
    if (!editor.find("cpp") || editor.document().line_at(editor.head()) != 14 ||
        scene.workspace.preview_active()) return fail("setup");
    device_ = frame.backend;
    observer_ = &observer;
    return capture(cx, frame.key);
  }

  bool observe(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
               const cgpui::FrameSample& frame, const cgpui::NodeSample& source,
               const cgpui::NodeSample& preview) {
    const auto image = ticket_.pixels();
    if (frame.key != expected_ || frame.statistics.present_count != 1 ||
        frame.statistics.frame_index != cx.frame_index || !native_probe::same_device(device_, frame.backend) ||
        frame.backend.device_generation != device_.device_generation ||
        ticket_.status() != cgpui::CaptureStatus::ready || !ticket_.frame() ||
        ticket_.frame()->key != frame.key || !image || !image->valid()) return fail("capture");
    const auto& workspace = scene.workspace;
    const auto& editor = workspace.editor();
    const auto& doc = editor.document();
    const auto tag = step_ == 1 ? "txt" : "cpp";
    const auto prefix = "Line 15 of " + std::to_string(doc.line_count()) + ": ";
    if (workspace.first_line() != 0 || workspace.visible_lines() < 16 ||
        doc.line(15) != "auto depth = sounding - tide;" ||
        editor.can_undo() != (step_ == 1) || editor.can_redo() != (step_ == 2) ||
        source.value != prefix + "```" + tag || preview.value != prefix + "</> " + tag)
      return fail("projection or history");
    if (step_ == 0) {
      original_ = image;
      if (!scene.handle_event(cgpui::TextInput{.text = "txt"}, cx).consumed) return fail("text");
    } else {
      if (image->width != original_->width || image->height != original_->height ||
          image->encoding != original_->encoding || !(frame.viewport.width > 0) ||
          !(frame.viewport.height > 0)) return fail("surface changed");
      for (const auto* pane : {&source, &preview}) {
        const auto origin = pane->bounds->origin;
        const auto changed = differences(*image, frame, origin, 0, 25);
        const auto control = differences(*image, frame, origin, 48, 95);
        std::cout << "markdown.code pane=" << (pane == &source ? "source" : "preview")
                  << " tag=" << tag << " changed=" << changed << " control=" << control << '\n';
        if (control != 0 || (step_ == 1 ? changed < 12 : changed != 0)) return fail("pixels");
      }
      if (step_ == 1) cx.test_context().dispatch_keystroke({.key_code = 'Z', .modifiers = {.control = true}});
    }
    if (++step_ != 3) return capture(cx, frame.key);
    ticket_ = {};
    original_.reset();
    std::cout << "markdown.code input=injected physical=unverified frames=3 readback=verified" << std::endl;
    return true;
  }

  bool complete() const { return step_ == 3; }

 private:
  unsigned step_ = 0;
  cgpui::FrameObserver* observer_ = nullptr;
  cgpui::CaptureTicket ticket_;
  cgpui::FrameKey expected_;
  cgpui::RendererBackendInfo device_;
  std::shared_ptr<const cgpui::RendererFramePixels> original_;

  bool capture(const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    ticket_ = observer_->request_capture(cx.runtime, cx.window_runtime_id);
    return ticket_.status() == cgpui::CaptureStatus::pending || fail("request");
  }

  int differences(const cgpui::RendererFramePixels& image, const cgpui::FrameSample& frame,
                  cgpui::Point pane, int from, int to) const {
    const auto sx = image.width / frame.viewport.width, sy = image.height / frame.viewport.height;
    const auto left = pane.x + 12, top = pane.y + 12 + 15 * 27;
    int changed = 0;
    for (auto y = std::ceil((top + 3) * sy); y < (top + 16) * sy; ++y) {
      for (auto x = std::ceil((left + from) * sx); x < (left + to) * sx; ++x) {
        const auto a = image.pixel_rgba8(static_cast<unsigned>(x), static_cast<unsigned>(y));
        const auto b = original_->pixel_rgba8(static_cast<unsigned>(x), static_cast<unsigned>(y));
        if (!a || !b) return -1;
        if (*a != *b) ++changed;
      }
    }
    return changed;
  }

  bool fail(std::string_view reason) const {
    std::cerr << "markdown.code failed: " << reason << " step=" << step_ << '\n';
    return false;
  }
};
} // namespace markdown_probe

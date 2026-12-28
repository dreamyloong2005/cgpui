#pragma once

#include "cgpui/dock/host.hpp"
#include "cgpui/renderer/native_pass.hpp"

namespace lab::external {

class DockScene {
 public:
  DockScene();
  [[nodiscard]] bool paint(cgpui::PaintList& list, const cgpui::NativePass::Handle& pass,
                           bool visible, bool expand);

  // Logical bounds are also framebuffer coordinates at the probe's 1:1 DPI.
  cgpui::Rect tile, overlay, marker;

 private:
  cgpui::DockSession session_;
  cgpui::DockHost host_;
};

} // namespace lab::external

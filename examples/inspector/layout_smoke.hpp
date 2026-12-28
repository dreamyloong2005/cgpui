#pragma once

#include "panel.hpp"

namespace inspector {

// Borrow just one ready ticket and its tool window for synchronous checks.
struct LayoutSmoke {
  const cgpui::FrameSample& frame;
  const cgpui::RendererFramePixels& pixels;
  Panel& panel;
  const cgpui::ViewContext& cx;

  bool matches(cgpui::Point logical, cgpui::Color expected, std::string_view diagnosis) const;
  bool controls(std::size_t parent, std::size_t child, cgpui::Rect pick,
                std::string_view next, std::string_view again) const;
  bool grid(bool rtl) const;
  bool flex(bool reverse) const;
};

} // namespace inspector

#pragma once

#include "shader_capture.hpp"

#include <iostream>

namespace edits_probe {
using namespace cgpui;

// Two still-independent progress values, a shared H1 fill and a shared H3 width.
// Capture channels follow the swapchain encoding, not necessarily the live RGB bytes.
inline bool verify(const CaptureTicket& ticket, WindowRuntimeId expected, const RendererBackendInfo& device,
                   bool primary, bool edited, float width) {
  const auto frame = ticket.frame();
  const auto pixels = ticket.pixels();
  if (!frame || !pixels || !native_probe::same_device(device, frame->backend) ||
      frame->key.window != expected || frame->nodes.size() != 3) return false;
  const auto& bar = frame->nodes[1];
  const auto& slider = frame->nodes[2];
  if (bar.key != "demo/bar" || !bar.bounds || slider.key != "demo/slider" || !slider.bounds ||
      slider.value != (primary ? "25%" : "75%") || slider.bounds->size.width != width ||
      slider.bounds->origin.x != (frame->viewport.width - width) / 2) return false;

  using shader_probe::Pixel;
  const auto orange = pixels->encoding == RendererFramePixelEncoding::srgb
      ? Pixel{255, 177, 140, 255} : Pixel{255, 112, 67, 255}; // #FF7043
  const auto fill = edited ? orange : shader_probe::green;
  const auto [x, y] = bar.bounds->origin;
  const auto matches = [&](float dx, Pixel color) {
    const Point point{x + dx, y + 10};
    if (shader_probe::matches(ticket, point, color)) return true;
    std::cerr << "pixel mismatch window=" << expected.value << " bar_x=" << dx
              << " encoding=" << int(pixels->encoding) << " actual=";
    if (const auto sample = shader_probe::pixel(ticket, point))
      for (auto channel : *sample) std::cerr << int(channel) << ' ';
    std::cerr << '\n';
    return false;
  };
  return matches(10, fill) && matches(60, primary ? shader_probe::blue : fill) && matches(90, shader_probe::blue);
}

} // namespace edits_probe

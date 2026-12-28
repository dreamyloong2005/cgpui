#pragma once

#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "../support/native_probe_surface.hpp"

#include <algorithm>
#include <array>

namespace shader_probe {
using namespace cgpui;
using native_probe::same_device;
using native_probe::system_of;

using Pixel = std::array<std::uint8_t, 4>;
inline constexpr Pixel green{0, 255, 0, 255}, blue{0, 0, 255, 255}, red{255, 0, 0, 255};
enum Step { initial, key, gap, changed, broken, fixed, isolated };

inline std::optional<Pixel> pixel(const CaptureTicket& ticket, Point p) {
  const auto image = ticket.pixels();
  const auto view = ticket.frame()->viewport;
  return image->pixel_rgba8(static_cast<unsigned>(p.x * image->width / view.width),
                            static_cast<unsigned>(p.y * image->height / view.height));
}

inline bool matches(const CaptureTicket& ticket, Point p, Pixel expected) {
  auto actual = pixel(ticket, p);
  if (!actual) return false;
  for (int i = 0; i < 4; ++i) if (std::abs((*actual)[i] - expected[i]) > 2) return false;
  return true;
}

inline bool verify(const CaptureTicket& ticket, WindowRuntimeId id, RendererBackend backend,
                   Step step, bool primary, std::uint64_t revision) {
  const auto frame = ticket.frame();
  if (!frame || !ticket.pixels() || frame->key.window != id || frame->backend.backend != backend ||
      frame->resource_revision != revision || frame->statistics.effect_command_count != 1 ||
      frame->nodes.size() != 3 || frame->paint_samples_incomplete) return false;
  const auto& bar = frame->nodes[1];
  const auto& slider = frame->nodes[2];
  const bool low = primary && step == initial;
  if (!bar.bounds || !slider.bounds || !slider.element_id || !bar.element_id ||
      slider.value != (low ? "25%" : "75%") || (primary && !low && !slider.focused) ||
      slider.bounds->origin.y != frame->viewport.height / 2 + 18 + (step < gap ? 10 : 20) ||
      bar.bounds->size.width != 100 || bar.bounds->size.height != 20) return false;
  const auto& samples = frame->paint_samples;
  if (std::ranges::count_if(samples, [&](const auto& s) {
        return s.owner == *bar.element_id && s.kind == PaintCommandKind::effect &&
               s.index == 4 && s.origin == PaintOrigin::parameter;
      }) != 1 || !std::ranges::any_of(samples, [&](const auto& s) {
        return s.owner == *slider.element_id &&
               s.origin == (step < gap ? PaintOrigin::scene : PaintOrigin::application_theme);
      })) return false;
  auto [x, y] = bar.bounds->origin;
  const Pixel color = (step == changed || step == broken) ? red : green;
  return matches(ticket, {x + 10, y + 10}, color) &&
         matches(ticket, {x + 60, y + 10}, low ? blue : color) &&
         matches(ticket, {x + 90, y + 10}, blue);
}

} // namespace shader_probe

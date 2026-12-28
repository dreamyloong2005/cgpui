#pragma once

#include "cgpui/charts/chart.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <string>

namespace charts_cost {

constexpr std::size_t initial = 1'000'000, batch_size = 4096;
constexpr cgpui::Rect bounds{{20, 84}, {1120, 502}};
constexpr cgpui::charts::Range history{125'000, 374'999};
constexpr cgpui::charts::Range shifted{141'384, 391'383};

// Inspect the borrowed CPU bitmap before clearing its paint list. A peak
// should survive extrema sampling even when it represents one raw sample
// among hundreds in the same column. This is not a renderer readback.
inline bool ink(const cgpui::charts::Chart& chart, const cgpui::PaintList& list,
                cgpui::charts::Sample peak) {
  using cgpui::charts::Scale;
  const auto& bitmap = list.image_uploads().front()->bitmap;
  if (bitmap.width != 1024 || bitmap.height != 422 ||
      bitmap.pixels.size() != 1024 * 422 * 4) return false;
  const auto x = static_cast<int>(Scale(chart.viewport().visible()).unit(peak.x) * bitmap.width);
  const auto y = static_cast<int>((1 - Scale(chart.y_range()).unit(peak.y)) * bitmap.height);
  for (int j = y - 2; j <= y + 2; ++j)
    for (int i = x - 2; i <= x + 2; ++i)
      if (i >= 0 && i < 1024 && j >= 0 && j < 422 && bitmap.pixels[j * bitmap.stride + 4 * i + 3])
        return true;
  return false;
}

inline bool rendered(const cgpui::charts::Chart& chart, const cgpui::PaintList& list,
                     cgpui::charts::Metrics before, cgpui::charts::Range expected,
                     std::size_t count, bool rebuild, cgpui::charts::Sample peak) {
  using namespace cgpui;
  const auto m = chart.metrics();
  const auto changes = static_cast<std::size_t>(rebuild);
  if (chart.viewport().domain() != charts::Range{0, static_cast<double>(count - 1)} ||
      chart.viewport().visible() != expected || m.width != 1024 || m.height != 422 ||
      m.visible != static_cast<std::size_t>(expected.high - expected.low + 1) ||
      !m.vertices || m.vertices > 4 * (m.width + 2) || !m.inspected ||
      m.queries != before.queries + changes || m.builds != before.builds + changes ||
      m.uploads != before.uploads + changes || m.bytes != before.bytes + changes * 1024 * 422 * 4)
    return false;
  if (std::ranges::count(list.commands(), PaintCommandKind::image, &PaintCommand::kind) != 1 ||
      list.image_invalidations().size() != changes || list.image_uploads().size() != changes)
    return false;
  if (rebuild) return ink(chart, list, peak);
  return m.vertices == before.vertices && m.inspected == before.inspected &&
         m.visible == before.visible;
}

inline bool tooltip(const cgpui::charts::Chart& chart, const cgpui::PaintList& list,
                    const cgpui::charts::Series& source, std::size_t index) {
  const auto hit = chart.hover();
  if (!hit || hit->series != 0 || hit->index != index || hit->point != source.at(index)) return false;
  const auto label = "#" + std::to_string(index);
  const auto commands = list.commands();
  for (std::size_t i = 1; i < commands.size(); ++i) {
    const auto& name = commands[i - 1];
    const auto& number = commands[i];
    if (name.kind != cgpui::PaintCommandKind::text || name.text.content != "Signal" ||
        number.kind != cgpui::PaintCommandKind::text || number.text.content != label) continue;
    return name.clip_rect && number.clip_rect && name.clip_rect->origin.y == number.clip_rect->origin.y &&
           name.clip_rect->origin.x + name.clip_rect->size.width < number.clip_rect->origin.x;
  }
  return false;
}

} // namespace charts_cost

#include "scene.hpp"

#include "cgpui/ui/paint.hpp"

#include <algorithm>

namespace lab::pdf {
using namespace cgpui;

void Scene::paint_thumbnails(PaintList& list) const {
  const auto& p = *thumbnails_;
  const auto& t = theme_;
  const auto s = reader.status();
  const auto& stats = s.thumbnails;
  const auto [x, y] = p.box.origin;
  list.fill_stroked_rounded_rect(p.box, t.surface, BorderRadii::all(12), t.border, 1);
  list.fill_text({{x + 14, y + 12}, {155, 24}}, t.text, "Thumbnails", t.font, 17);
  list.fill_text({{x + 174, y + 15}, {36, 20}}, t.text_muted, "Esc", t.font, 13);
  for (std::uint32_t i = 0; i < p.count; ++i) {
    const auto row = p.row(i);
    const auto page = p.first + i;
    const auto current = page == s.page;
    const Point center{row.origin.x + row.size.width / 2, row.origin.y + row.size.height / 2};
    list.fill_stroked_rounded_rect(row, current ? t.selection : t.surface_alt,
        BorderRadii::all(8), current ? t.accent : t.border, current ? 2 : 1);
    if (const auto image = reader.thumbnail(page)) {
      const auto scale = std::min(104.0F / image->pixel_width, (row.size.height - 16) / image->pixel_height);
      const Size size{image->pixel_width * scale, image->pixel_height * scale};
      list.draw_image({{center.x - size.width / 2, center.y - size.height / 2}, size}, *image);
    } else {
      const bool failed = stats.failures && stats.ready + stats.failures == stats.count;
      list.fill_text({{center.x - 38, center.y - 10}, {92, 22}}, t.text_muted,
                     failed ? "Unavailable" : "Loading…", t.font, 13);
    }
    list.fill_text({{center.x + 56, center.y - 9}, {44, 20}}, t.text, std::to_string(page + 1), t.font, 11);
  }
  const auto label = stats.failures ? "F5   Retry failed previews" :
      std::to_string(stats.entries) + " slots   ·   " + std::to_string(stats.resident / 1024) + " KiB";
  list.fill_text({{x + 14, y + p.box.size.height - 30}, {191, 22}}, t.text_muted, label, t.font, 13);
}

} // namespace lab::pdf

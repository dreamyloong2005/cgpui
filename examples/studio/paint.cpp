#include "panels.hpp"
#include "cgpui/renderer/image_cache_age.hpp"

namespace lab::studio {
using namespace cgpui;

void Panels::paint(PaintList& list, PanelId id, Rect bounds, const WorkbenchTheme& theme) {
  const auto it = mounts_.find(id);
  if (it == mounts_.end()) return;
  if ((id == islands || id == paper) && postponed_ && postponed_->runtime_id() == it->second.owner) {
    const auto window = *postponed_;
    postponed_.reset();
    turn_ = !turn_;
    ++deferred;
    window.request_render();
  }
  if (id == video) return movie.paint(list, bounds, theme);
  if (!it->second.ready) {
    const auto hint = id == paper && !configured_
        ? "Set CGPUI_PDF_FIXTURE and an absolute CGPUI_PDFIUM path"
        : "Enlarge this pane or double-click its tab";
    list.fill_text({{bounds.origin.x + 12, bounds.origin.y + 14}, {510, 24}},
                   theme.text_muted, hint, theme.font, 13);
    return;
  }
  switch (id) {
    case table: return data.grid.paint(list, theme);
    case plot:
      // Layout can run without paint. Only a painted plot touches the
      // renderer's image cache. DX12 and Vulkan may evict after 120 idle
      // frames; counting sibling windows too errs toward an early replay.
      if (plot_window_ != it->second.owner ||
          image_cache_replay_due(plot_paint_frame_, plot_layout_frame_)) signal.chart.request_upload();
      signal.chart.paint(list, theme);
      plot_window_ = it->second.owner;
      plot_paint_frame_ = plot_layout_frame_;
      return;
    case notes: return notebook.workspace.paint(list, theme);
    case paper: return book.reader.paint(list, theme);
    case islands: return atlas.map.paint(list, theme);
    case orbit: {
      if (!object.model.paint(list)) break;
      if (const auto selected = object.model.selected(); selected && bounds.size.width >= 128) {
        const Rect badge{{bounds.origin.x + 8, bounds.origin.y + 8}, {112, 24}};
        list.push_clip(bounds);
        list.fill_rounded_rect(badge, theme.tooltip, BorderRadii::all(5));
        list.fill_text({{badge.origin.x + 8, badge.origin.y + 3}, {96, 18}},
                       theme.tooltip_text, "Object " + std::to_string(*selected), theme.font, 13);
        list.pop_clip();
      }
      break;
    }
    case dates: return calendar.paint(list, theme);
  }
}

} // namespace lab::studio

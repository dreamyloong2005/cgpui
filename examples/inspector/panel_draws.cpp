#include "panel.hpp"
#include "paint_outline.hpp"

#include <algorithm>
#include <format>

namespace inspector {
using namespace cgpui;
namespace {
const char* origin(PaintOrigin value) {
  switch (value) {
    case PaintOrigin::window_theme: return "demo.gap: window";
    case PaintOrigin::application_theme: return "demo.gap: app";
    case PaintOrigin::scene: return "demo.gap: default";
    case PaintOrigin::parameter: return "fill / track parameters";
    default: return "origin unknown";
  }
}

const char* kind(PaintCommandKind value) {
  switch (value) {
    case PaintCommandKind::solid_rect: return "Solid rect";
    case PaintCommandKind::rounded_rect: return "Rounded rect";
    case PaintCommandKind::effect: return "S1 effect";
    case PaintCommandKind::text: return "Text";
    case PaintCommandKind::image: return "Image";
    case PaintCommandKind::box_shadow: return "Shadow";
    case PaintCommandKind::backdrop_blur: return "Blur";
    case PaintCommandKind::text_selection: return "Selection";
    case PaintCommandKind::text_caret: return "Caret";
  }
  return "Unknown";
}
} // namespace

void Panel::draw_details(PaintList& list) const {
  list.fill_rounded_rect({{16, 460}, {808, 82}}, rgb(28, 37, 54), BorderRadii::all(8));
  const auto line = [&](float y, const std::string& text) {
    list.fill_text({{32, y}, {778, 22}}, rgb(205, 220, 239), text, {}, 14);
  };
  if (!selected_) return line(472, "Select a node to inspect paint commands.");
  const auto& node = frame_->nodes[selected_->index];
  const auto belongs = [&](const PaintSample& s) { return node.element_id == s.owner; };
  const auto count = std::ranges::count_if(frame_->paint_samples, belongs);
  if (!count) return line(472, frame_->paint_samples_incomplete
      ? "Incomplete paint trace" : "No explicit paint attribution for this node.");
  const auto current = command_ % count;
  std::size_t pos = 0;
  for (const auto& draw : frame_->paint_samples) {
    if (!belongs(draw) || pos++ != current) continue;
    paint_outline(list, preview_, draw);
    line(470, std::format("Paint #{}   /   {}   /   z {}   /   {}      F6   {} of {}{}",
         draw.index, kind(draw.kind), node.z_order, origin(draw.origin), current + 1, count,
         frame_->paint_samples_incomplete ? "  (partial)" : ""));
    const auto& t = draw.metadata.transform;
    const auto clip = draw.clip ? std::format("{:g}, {:g}  {:g} x {:g}", draw.clip->origin.x,
        draw.clip->origin.y, draw.clip->size.width, draw.clip->size.height) : "none";
    line(504, std::format("Clip: {}    /    opacity {:g}    /    transform [{:g}, {:g}, {:g}, {:g}, {:g}, {:g}]",
        clip, draw.metadata.opacity, t.scale_x, t.skew_y, t.skew_x, t.scale_y, t.translate_x, t.translate_y));
    break;
  }
}
} // namespace inspector

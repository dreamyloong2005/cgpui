#include "viewer.hpp"

#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <algorithm>

namespace lab::model {
using namespace cgpui;

AnyElement Viewer::render(ViewContext& cx) {
  receive();
  const auto [w, h] = cx.viewport_size;
  const float height = std::min(w - 36, h - 112);
  ready = model.layout(height >= 96 ? Rect{{18, (h - height) / 2 + 5}, {w - 36, height}} : Rect{}, cx.scale);
  WidgetTreeBuilder tree(cx);
  if (ready) model.append_elements(tree, tree.root(), focus_);
  tree.install(cx);
  focus_ = !ready;
  return {};
}

EventResult Viewer::handle_event(const PlatformEvent& event, const ViewContext& cx) {
  if (!cx.input_state().pointer_captured && switch_event(event, cx)) return EventResult::consumed_event();
  return model.handle_event(event, cx);
}

void Viewer::paint(PaintList& list, Size size) {
  const auto [w, h] = size;
  const auto theme = workbench_theme({});
  const auto ink = rgb(236, 242, 251), muted = rgb(155, 178, 204), accent = rgb(107, 227, 198);
  list.fill_rect({{}, size}, rgb(22, 31, 44));
  list.fill_rounded_rect({{18, 15}, {78, 28}}, accent, BorderRadii::all(6));
  list.fill_text({{28, 20}, {69, 20}}, rgb(17, 38, 50), "glTF 2.0", theme.font, 14);
  if (w >= 285) list.fill_text({{110, 17}, {170, 26}}, ink, "Model viewer", theme.font, 18);
  if (w >= 590) list.fill_text({{w - 275, 20}, {260, 23}}, muted, stats_, theme.font, 14);
  if (!ready || !model.paint(list)) {
    list.fill_text({{18, 64}, {w - 36, 22}}, muted, "Resize to fit the model", theme.font, 14);
    return;
  }
  const auto selected = model.selected();
  const auto label = selected ? "Mesh  " + std::to_string(*selected) : "Perspective";
  const auto y = model.bounds().origin.y + 14;
  list.fill_rounded_rect({{32, y}, {110, 28}}, rgb(32, 48, 62), BorderRadii::all(7));
  list.fill_text({{45, y + 5}, {95, 20}}, selected ? accent : ink, label, theme.font, 14);
  const auto help = w > 690 ?
      "Drag / arrows   Orbit    PgUp / PgDn   Zoom    N / Shift+N   Mesh    Home   Reset    R   Reload    Drop model" :
      "Drop GLB or glTF + BIN    /    R to reload";
  if (w > 250) list.fill_text({{18, h - 35}, {w - 36, 22}}, failed_ ? rgb(255, 170, 145) : muted,
                             status_.empty() ? help : status_, theme.font, 14);
}

} // namespace lab::model

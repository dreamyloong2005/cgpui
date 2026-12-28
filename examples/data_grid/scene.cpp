#include "scene.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <chrono>

namespace lab::grid {
using namespace cgpui;

std::unique_ptr<Scene> make_billion(bool reuse_overlap) {
  return std::make_unique<Scene>(reuse_overlap);
}

Scene::Scene(bool reuse_overlap)
    : grid(data, {.row_height = 32, .frozen_rows = 1, .frozen_columns = 1,
                  .reuse_overlap = reuse_overlap}) {
  grid.select({0, 0});
}

AnyElement Scene::render(ViewContext& cx) {
  theme_ = workbench_theme(cx.runtime.system_appearance());
  const auto start = std::chrono::steady_clock::now();
  ready = grid.layout({{0, 56}, {cx.viewport_size.width, std::max(0.0F, cx.viewport_size.height - 90)}});
  layout_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
  WidgetTreeBuilder builder(cx);
  grid.append_elements(builder, builder.root(), first_);
  builder.install(cx);
  first_ = false;
  return {};
}

void Scene::paint(PaintList& list, Size size) {
  const auto& t = theme_;
  list.fill_rect({{}, size}, t.surface);
  list.fill_rounded_rect({{18, 16}, {5, 24}}, t.accent, BorderRadii::all(2));
  list.fill_text({{35, 14}, {260, 28}}, t.text, "Metrics explorer", t.font, 19);
  const auto& q = grid.query();
  const auto summary = std::string(q.filter.empty() ? "1,000,000" : "500,000") +
      " rows   /   1,000 columns" + (q.filter.empty() ? "" : "   /   Even IDs");
  list.fill_text({{235, 19}, {420, 22}}, t.text_muted, summary, t.font, 13);
  if (size.width > 900) {
    const auto badge = ready ? std::to_string(grid.metrics().resident_cells) + " visible cells" : "No data";
    list.fill_rounded_rect({{size.width - 165, 13}, {145, 30}}, t.selection, BorderRadii::all(6));
    list.fill_text({{size.width - 150, 19}, {132, 22}}, t.text, badge, t.font, 13);
  }
  grid.paint(list, t);
  const auto y = size.height - 34;
  list.fill_rect({{0, y}, {size.width, 34}}, t.surface_alt);
  list.fill_text({{16, y + 8}, {size.width, 22}}, t.text_muted,
      "S / Ctrl+Enter   Sort     W   Width +     H   Height +     M   Move right     Shift   Reverse W / H / M"
      "     F   Filter     P   Pin     Ctrl+Home / End   Jump     Shift+Wheel   Pan",
      t.font, 12);
}

EventResult Scene::handle_event(const PlatformEvent& e, const ViewContext& cx) {
  const auto* key = std::get_if<KeyboardKey>(&e);
  if (key && key->action == KeyAction::pressed && !key->modifiers.control && !key->repeated &&
      !cx.input_state().pointer_captured && (key->key_code == 'F' || key->key_code == 'P')) {
    if (key->key_code == 'F') {
      auto q = grid.query();
      ++q.version;
      q.filter = q.filter.empty() ? "even" : "";
      grid.set_query(std::move(q));
    } else {
      frozen_ = !frozen_;
      grid.freeze(frozen_, frozen_);
    }
    cx.request_render();
    return EventResult::consumed_event();
  }
  return grid.handle_event(e, cx);
}

} // namespace lab::grid

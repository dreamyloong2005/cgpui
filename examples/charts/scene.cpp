#include "scene.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <string>

namespace lab::charts {
using namespace cgpui;
using cgpui::charts::Kind;
namespace {

std::string number(std::size_t count) {
  auto text = std::to_string(count);
  for (auto end = text.size(); end > 3; end -= 3) text.insert(end - 3, 1, ',');
  return text;
}

struct Mode {
  char key;
  Kind kind;
  const char* label;
};

constexpr Mode modes[]{{'L', Kind::line, "Line"}, {'A', Kind::area, "Area"},
                       {'B', Kind::bars, "Bars"}, {'S', Kind::scatter, "Scatter"}};

} // namespace

std::unique_ptr<Scene> make_charts() { return std::make_unique<Scene>(); }

AnyElement Scene::render(ViewContext& cx) {
  theme_ = workbench_theme(cx.runtime.system_appearance());
  const auto [w, h] = cx.viewport_size;
  ready = chart.layout({{20, 84}, {w - 40, h - 158}}, cx.scale);
  WidgetTreeBuilder builder(cx);
  chart.append_elements(builder, builder.root(), first_);
  builder.install(cx);
  first_ = !ready;
  return {};
}

void Scene::paint(PaintList& list, Size size) {
  const auto& t = theme_;
  const auto [w, h] = size;
  list.fill_rect({{}, size}, t.surface_alt);
  if (!ready) {
    const auto hint = w < 380 || h < 358 ? "Resize to at least 380 × 358" : "Reduce the plot size";
    list.fill_text({{20, 20}, {320, 28}}, t.text, hint, t.font, 15);
    return;
  }
  chart.paint(list, t);

  // A compact waveform identifies the stream independently of the active mark.
  float x = 22;
  for (const auto height : {10, 22, 36, 18, 26, 12}) {
    list.fill_rounded_rect({{x, 42 - height / 2.0F}, {3, static_cast<float>(height)}},
                           t.accent, BorderRadii::all(1.5F));
    x += 6;
  }
  list.fill_text({{72, 15}, {170, 30}}, t.text, "Signal monitor", t.font, 20);
  list.fill_text({{73, 45}, {172, 23}}, t.text_muted,
                 number(signal.size()) + " samples", t.font, 13);

  // Read after paint so that the first transfer is included immediately.
  const auto m = chart.metrics();
  struct Metric { const char* name; std::size_t value; };
  const Metric metrics[]{{"Vertices", m.vertices}, {"Visible", m.visible},
                         {"Inspected", m.inspected}, {"Plot width (px)", m.width},
                         {"Queries", m.queries}, {"Builds", m.builds}, {"Uploads", m.uploads}};
  const auto columns = std::clamp(static_cast<int>((w - 260) / 120), 1, 7);
  const auto step = (w - 260) / columns;
  for (int i = 0; i < columns; ++i) {
    const float at = 240 + i * step;
    list.fill_rect({{at, 23}, {1, 38}}, t.divider);
    list.fill_text({{at + 15, 18}, {step - 16, 20}}, t.text_muted, metrics[i].name, t.font, 12);
    list.fill_text({{at + 15, 39}, {step - 16, 25}}, t.text, number(metrics[i].value), t.font, 17);
  }

  const float y = h - 54;
  x = 22;
  for (const auto& mode : modes) {
    const bool active = mode.kind == kind_;
    list.fill_stroked_rounded_rect({{x, y}, {23, 23}}, active ? t.accent : t.surface,
        BorderRadii::all(5), active ? t.accent : t.border, 1);
    list.fill_text({{x + 7, y + 3}, {16, 18}}, active ? t.accent_text : t.text,
                   std::string(1, mode.key), t.font, 12);
    list.fill_text({{x + 30, y + 3}, {55, 20}}, active ? t.text : t.text_muted, mode.label, t.font, 13);
    x += 81;
  }
  if (w >= 520)
    list.fill_text({{374, y + 3}, {140, 20}}, t.text, "Space   +4,096", t.font, 13);
  if (w >= 820) {
    list.fill_rect({{505, y + 1}, {1, 21}}, t.divider);
    const auto hint = w >= 1030
        ? "1 / 2  Traces     ↑ ↓  Zoom     ← →  Pan     Shift + arrows  Inspect     Home  Reset"
        : "Shift + arrows  Inspect     Drag  Pan";
    list.fill_text({{530, y + 3}, {w - 550, 21}}, t.text_muted, hint, t.font, 13);
  }
}

EventResult Scene::handle_event(const PlatformEvent& event, const ViewContext& cx) {
  const auto* key = std::get_if<KeyboardKey>(&event);
  if (ready && key && key->action == KeyAction::pressed && !key->repeated &&
      !key->modifiers.alt && !key->modifiers.control && !key->modifiers.super &&
      !cx.input_state().pointer_captured && chart.has_focus(cx)) {
    if (key->key_code == 32 && append_signal(4096)) {
      cx.request_render();
      return EventResult::consumed_event();
    }
    for (const auto& mode : modes) {
      if (key->key_code != static_cast<unsigned>(mode.key)) continue;
      if (chart.set_kind(0, mode.kind)) {
        kind_ = mode.kind;
        cx.request_render();
      }
      return EventResult::consumed_event();
    }
  }
  return chart.handle_event(event, cx);
}

} // namespace lab::charts

#include "progress.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace lab {
using namespace cgpui;

int Progress::percent() const { return percent_; }
std::uint64_t Progress::edit_revision() const { return edit_revision_; }
void Progress::set_percent(int value) {
  value = std::clamp(value, 0, 100);
  if (value != percent_) ++edit_revision_;
  percent_ = value;
}
void Progress::pause_input(bool paused) { paused_ = paused; }
void Progress::focus_slider_on_install() { focus_on_install_ = true; }
void Progress::set_colors(ProgressColors colors) { colors_ = colors; }
int Progress::key_step() const { return layout_.fine_adjust ? 5 : 50; }

namespace {
std::string_view tag(ProgressKey key) {
  return key == ProgressKey::slider ? "demo/slider" : "demo/value";
}
} // namespace

bool Progress::set_layout(ProgressLayout layout) {
  if (!std::isfinite(layout.slider_width) || layout.slider_width < 96 || layout.slider_width > 200 ||
      !std::isfinite(layout.gap) || layout.gap < 0 || layout.gap > 12 ||
      (layout.slider != ProgressKey::none && layout.slider == layout.number) ||
      (!layout.grouped && (layout.slider != ProgressKey::slider || layout.number != ProgressKey::none))) return false;

  // A redraw can be deferred. Disarm the old callbacks at commit, and
  // remember a removal even if its replacement arrives before that redraw.
  bool retired = false;
  if (layout_.slider != layout.slider && layout_.slider != ProgressKey::none) {
    retired = true;
    tree_.forget(tag(layout_.slider));
    slider_id_ = {};
    dragging_ = false;
  }
  if (layout_.number != layout.number && layout_.number != ProgressKey::none) {
    retired = true;
    tree_.forget(tag(layout_.number));
    number_id_ = {};
    number_text_.clear();
  }
  if (layout_.grouped && (!layout.grouped || layout.column != layout_.column))
    tree_.forget("demo/controls");
  layout_ = layout;
  return retired;
}

void Progress::retire_controls(const ViewContext& context) {
  tree_.retire_forgotten_leaves(context);
  if (!number_id_.value && editing_) sync_number(context);
}

AnyElement Progress::render(ViewContext& context) {
  const auto spacing = context.theme_spacing(theme_token("demo.gap"));
  const auto* local = context.runtime.window_theme(context.window_runtime_id);
  gap_origin_ = !spacing ? PaintOrigin::scene : local && local->spacing(theme_token("demo.gap"))
      ? PaintOrigin::window_theme : PaintOrigin::application_theme;
  arrange(context.viewport_size, spacing.value_or(10.f));
  surface_ = context.theme_color(theme_token("demo.surface")).value_or(rgb(20, 26, 40));

  const std::string value = std::to_string(percent_) + "%";
  std::array<KeyedWidget, 4> nodes;
  std::size_t count = 0;
  nodes[count++] = {"demo/bar", 0, {.role = AccessibilityRole::label,
      .name = "Progress", .value = value, .bounds = bar_}, &bar_id_};
  if (layout_.grouped)
    nodes[count++] = {"demo/controls", 0, {.name = "Controls", .bounds = controls_}};
  const std::size_t parent = layout_.grouped ? 2 : 0;
  const auto number = [&] {
    if (layout_.number == ProgressKey::none) return;
    nodes[count++] = {tag(layout_.number), parent, {.role = AccessibilityRole::text_input,
        .name = "Completion percent", .value = value, .bounds = number_,
        .focusable = true, .hit_testable = true, .cursor = CursorShape::text}, &number_id_};
  };
  if (layout_.number_first) number();
  if (layout_.slider != ProgressKey::none) {
    nodes[count++] = {tag(layout_.slider), parent, {.role = AccessibilityRole::slider,
        .name = "Completion", .value = value,
        .patterns = {.range = AccessibilityRangeValue{double(percent_), 0, 100, 1, double(key_step())}},
        .bounds = track_, .focusable = true, .hit_testable = true, .cursor = CursorShape::pointing_hand,
        .on_action = [this](const AccessibilityActionRequested& action) {
          if (paused_ || !slider_id_.value || action.element_id != slider_id_.value ||
              action.kind != AccessibilityActionKind::set_range_value ||
              !std::isfinite(action.numeric_value)) return EventResult::unhandled();
          set_percent(static_cast<int>(std::lround(std::clamp(action.numeric_value, 0., 100.))));
          return EventResult::consumed_event();
        }}, &slider_id_};
  }
  if (!layout_.number_first) number();
  if (!tree_.install(context, std::span(nodes).first(count))) return {};
  if (focus_on_install_) {
    focus_on_install_ = false;
    if (layout_.slider == ProgressKey::slider && slider_id_.value)
      context.request_keyboard_focus(slider_id_);
  }
  focused_ = slider_id_.value && context.input_state().keyboard_focus_element_owner == slider_id_;
  if (number_id_.value || editing_) sync_number(context);
  return {};
}

} // namespace lab

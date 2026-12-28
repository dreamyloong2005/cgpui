#include "scene.hpp"

#include "cgpui/app/window.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <utility>

namespace lab::pdf {
using namespace cgpui;
namespace {

std::string describe(const cgpui::pdf::ReaderStatus& status) {
  using enum cgpui::pdf::SearchPhase;
  const auto& result = status.search;
  switch (result.phase) {
    case searching:
      return "Searching " + std::to_string(result.scanned) + " / " + std::to_string(status.pages);
    case match:
      return "Page " + std::to_string(result.page + 1) + "  ·  Byte " + std::to_string(result.byte_offset);
    case not_found: return "No matches";
    case no_text: return "No text layer";
    case error: return result.error.empty() ? "Search failed" : result.error;
    case idle: return "Enter to find";
  }
  return {};
}

} // namespace

void Scene::cancel_draft() {
  if (field_.composing()) discard_commit_ = true;
  field_.cancel();
}

void Scene::close_search(const ViewContext& cx) {
  cancel_draft();
  searching_ = focus_field_ = false;
  if (std::exchange(selecting_, false)) cx.release_pointer(field_id_);
  reader.clear_search();
  first_ = true; // Return focus once the new tree has its reader ID.
}

void Scene::install_controls(WidgetTreeBuilder& builder, const ViewContext& cx) {
  const auto status = reader.status();
  const auto width = cx.viewport_size.width;
  const bool changed = generation_ != status.generation;
  if (outlining_ && (changed || searching_ || !ready || width < 320 || cx.viewport_size.height < 320 ||
                     status.outline.phase == cgpui::pdf::OutlinePhase::idle)) close_outline();
  if (searching_ && (changed || !ready || !status.pages || width < search_min_width))
    close_search(cx);
  if (changed) {
    // Do not expose the previous document's query or field undo history.
    generation_ = status.generation;
    field_.seed({});
  }
  reader.append_elements(builder, builder.root(), first_);
  first_ = !ready;
  if (outlining_) install_outline(builder, cx);
  if (thumbnails_) install_thumbnails(builder);
  if (searching_) {
    // Use the existing 65px title strip, never resize the page raster.
    field_box_ = {{20, 18}, {std::min(440.0F, width * 0.40F), 36}};
    const auto x = field_box_.origin.x + field_box_.size.width + 16;
    status_box_ = {{x, 26}, {width - x - 20, 24}};
    field_.layout(field_box_, cx.scale, theme_);
    status_ = describe(status);
    builder.add(builder.root(), WidgetNode{.role = AccessibilityRole::text_input,
        .name = "PDF find", .value = std::string(field_.text()), .bounds = field_box_,
        .focusable = true, .hit_testable = true, .cursor = CursorShape::text}, true, &field_id_);
    builder.add(builder.root(), WidgetNode{.role = AccessibilityRole::label,
        .name = "PDF search status", .value = status_, .bounds = status_box_});
    if (std::exchange(focus_field_, false)) builder.request_focus(&field_id_);
  }
  prompt_.layout(reader, builder, cx, theme_);
  builder.install(cx);
  if (std::exchange(focus_outline_, false)) cx.request_keyboard_focus(outline_tree_.element_id());
  // The dispatch context predates install()'s keyboard focus request.
  const auto owner = cx.current_window().input_state().keyboard_focus_element_owner;
  const bool active = searching_ && !blurred_ && owner == field_id_;
  if (active) field_.install_ime(cx);
  else if (field_focused_) {
    cancel_draft();
    cx.platform_window.set_ime_text_input_placement(std::nullopt);
  }
  field_focused_ = active;
}

void Scene::paint_search(PaintList& list) const {
  field_.paint(list, theme_, field_focused_, "Find in PDF");
  auto line = status_box_;
  const float font = line.size.width < 220 ? 12 : 14;
  const auto advance = measure_text(status_, theme_.font, font, list.scale()).logical_size.width;
  line.size.width = std::max(line.size.width, advance + 2);
  list.push_clip(status_box_);
  list.fill_text(line, theme_.text, status_, theme_.font, font);
  list.pop_clip();
}

} // namespace lab::pdf

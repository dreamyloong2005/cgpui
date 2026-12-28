#include "panel.hpp"

#include "cgpui/ui/style_values.hpp"

#include <algorithm>
#include <string>

namespace inspector {
using namespace cgpui;
namespace {
constexpr Color ink = rgb(230, 237, 249);
constexpr Color muted = rgb(147, 166, 195);
constexpr Color mint = rgb(99, 224, 190);
constexpr Color panel = rgb(28, 37, 54);
constexpr Color field = rgb(43, 55, 77);
constexpr Color dark = rgb(14, 20, 31);

std::string status(CaptureStatus state) {
  switch (state) {
    case CaptureStatus::pending: return "Waiting for presentation...";
    case CaptureStatus::unavailable: return "Window unavailable. Switch target.";
    case CaptureStatus::busy: return "Another readback is pending.";
    case CaptureStatus::invalidated: return "Surface changed. Refresh to retry.";
    case CaptureStatus::unsupported: return "This renderer cannot capture pixels.";
    case CaptureStatus::cancelled: return "Capture cancelled.";
    case CaptureStatus::limit_exceeded: return "Frame exceeds the capture budget.";
    default: return "Capture failed. Refresh to retry.";
  }
}

std::string backend(RendererBackend value) {
  switch (value) {
    case RendererBackend::dx12: return "DX12";
    case RendererBackend::vulkan: return "Vulkan";
    case RendererBackend::metal: return "Metal";
    default: return "Unknown";
  }
}

std::string dimensions(Size size) {
  return std::to_string(int(size.width)) + " x " + std::to_string(int(size.height));
}

void button(PaintList& list, Rect bounds, std::string_view text, bool primary = false) {
  list.fill_rounded_rect(bounds, primary ? mint : field, BorderRadii::all(6));
  list.fill_text({{bounds.origin.x + 10, bounds.origin.y + 6}, {bounds.size.width - 14, 22}},
                 primary ? dark : ink, text, {}, 13);
}
} // namespace

void Panel::paint(PaintList& list, Size viewport) {
  list.fill_rect({{}, viewport}, dark);
  if (session_.timeline.active()) return paint_timeline(list);
  if (session_.editing_enabled && session_.editing) return paint_edits(list);
  list.fill_text({{20, 17}, {190, 32}}, ink, "Frame inspector", {}, 21);
  list.fill_text({{209, 23}, {180, 22}}, mint,
                 session_.scene_title(session_.target != session_.root) +
                     (session_.watch_effect ? "  /  Live shader" : session_.effect ? "  /  S1" : ""), {}, 14);
  button(list, layout::timeline, "Trace   F7");
  button(list, layout::refresh, "Refresh   F5", true);
  button(list, layout::change, "Switch   Tab");
  button(list, layout::up, "Parent   Up");
  if (session_.editing_enabled) {
    const bool dirty = session_.live_progress() && session_.edits().dirty();
    button(list, layout::edit, dirty ? "Edited   F4" : "Edit   F4", dirty);
  }
  list.fill_rounded_rect({{16, 68}, {504, 348}}, panel, BorderRadii::all(9));
  list.fill_rounded_rect({{532, 68}, {292, 384}}, panel, BorderRadii::all(9));
  if (const auto status = session_.live_status(); !status.empty()) {
    list.fill_text({{24, 76}, {486, 20}}, muted, status.substr(0, 62), {}, 13);
  }
  if (!frame_ || !image_) {
    list.fill_text({{44, 220}, {440, 30}}, muted, status(session_.ticket.status()));
    return;
  }

  if (upload_) {
    list.invalidate_image(image_->id);
    list.upload_image(*image_);
    upload_ = false;
  }
  list.draw_image(preview_.image, describe_image_asset(*image_));
  if (selected_ && !session_.layout_mode()) {
    const auto& bounds = frame_->nodes[selected_->index].bounds;
    if (bounds) {
      if (auto box = preview_.outline(*bounds)) list.stroke_rounded_rect(*box, mint, {}, 2);
    }
  }
  const auto& bitmap = image_->bitmap;
  list.fill_text({{20, 430}, {505, 24}}, ink,
      backend(frame_->backend.backend) + "    /    Frame " +
      std::to_string(frame_->key.present_sequence) + "    /    " +
      std::to_string(bitmap.width) + " x " + std::to_string(bitmap.height) +
      " px    /    " + std::to_string(frame_->statistics.paint_command_count) + " commands", {}, 14);
  if (session_.grid_mode) paint_grid(list);
  else if (session_.flex_mode) paint_flex(list);
  else draw_details(list);
  list.fill_text({{20, 552}, {680, 24}}, live_ ? mint : muted,
      !live_ ? "Historical frame   /   Bounds only. Refresh to inspect the current frame."
      : session_.grid_mode ? "Current frame   /   Click a grid or type a key. Esc clears. F6 cycles tracks."
      : session_.flex_mode ? "Current frame   /   Click a flex item or type a key. Esc clears. F6 cycles items."
                           : "Current frame   /   Click a control to inspect. Type to filter keys. Esc clears.", {}, 14);
  details(list);
}

void Panel::details(PaintList& list) const {
  const auto line = [&](float y, std::string_view text, Color color = ink) {
    list.fill_text({{558, y}, {248, 24}}, color, text, {}, 14);
  };
  list.fill_rounded_rect({{548, 84}, {260, 34}}, dark, BorderRadii::all(6));
  line(91, query_.empty() ? "Type to find a key path..." : query_, query_.empty() ? muted : mint);
  for (std::size_t i = 0; i < std::min<std::size_t>(3, rows_.size()); ++i) {
    const auto& node = frame_->nodes[rows_[i].index];
    const float top = layout::rows.origin.y + i * layout::row_height;
    if (rows_[i] == selected_)
      list.fill_rounded_rect({{548, top}, {260, 32}}, field, BorderRadii::all(5));
    line(top + 6, session_.layout_mode() ? devtools::display_path(*frame_, rows_[i].index)
                  : node.parent ? "    " + node.name + "   " + node.value : "Window root",
         rows_[i] == selected_ ? mint : ink);
  }
  list.fill_rect({{548, 250}, {260, 1}}, field);
  if (!selected_) return line(268, "No matching node", muted);
  const auto& node = frame_->nodes[selected_->index];
  line(266, !live_ && method_ == "Live hit" ? "Previous hit" : method_, mint);
  line(296, node.key.empty() ? "(no explicit key)" : devtools::display_path(*frame_, selected_->index));
  if (session_.grid_mode) line(326, "Grid layout   /   Logical px");
  else if (session_.flex_mode) line(326, "Flex layout   /   Logical px");
  else line(326, node.name.empty() ? "Window root" : node.name + "    " + node.value);
  if (node.bounds) {
    const auto p = node.bounds->origin;
    line(356, "x " + std::to_string(int(p.x)) + "   y " + std::to_string(int(p.y)) +
              "    /    " + dimensions(node.bounds->size), muted);
  }
  if (session_.layout_mode()) return;
  line(386, node.focused ? "Focused" : node.focusable ? "Focusable" : "Not focusable", muted);
  line(416, node.enabled ? "Enabled" : "Disabled", muted);
}

} // namespace inspector

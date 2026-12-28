#include "panel.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/style_values.hpp"

#include <array>

namespace inspector {
using namespace cgpui;
namespace {
constexpr Color ink = rgb(230, 237, 249), muted = rgb(147, 166, 195), mint = rgb(99, 224, 190);
constexpr Color panel = rgb(28, 37, 54), field = rgb(43, 55, 77), highlight = rgb(32, 66, 76);
constexpr Rect back{{682, 16}, {138, 32}}, undo{{32, 452}, {130, 36}}, reset{{172, 452}, {130, 36}};
constexpr Rect send{{576, 452}, {232, 36}};

struct FieldLabel { const char* title; const char* binding; };
constexpr std::array<FieldLabel, 6> labels{{
    {"Fill", "parameters.fill"}, {"Track", "parameters.track"}, {"Surface", "demo.surface"},
    {"Gap", "demo.gap"}, {"Slider width", "demo/slider"}, {"Hint visible", "demo/hint"},
}};

Rect row(std::size_t i) { return {{24, 112 + 53.f * i}, {792, 48}}; }
Rect step(std::size_t i, bool next) { return {{next ? 744.f : 673.f, row(i).origin.y + 7}, {60, 34}}; }

void button(PaintList& list, Rect rect, std::string_view text, bool enabled = true) {
  list.fill_rounded_rect(rect, enabled ? field : panel, BorderRadii::all(6));
  const float inset = text.size() == 1 ? 25.f : 16.f;
  list.fill_text({{rect.origin.x + inset, rect.origin.y + 6}, {rect.size.width - inset, 23}},
                 enabled ? ink : muted, text, {}, 14);
}
} // namespace

EventResult Panel::edit_event(const PlatformEvent& event, const ViewContext& cx) {
  auto& index = session_.edit_row;
  const auto adjust = [&](bool next) {
    if (session_.edits().available(index))
      session_.edit(cx.runtime, next ? EditAction::next : EditAction::previous);
  };
  if (const auto* key = std::get_if<KeyboardKey>(&event)) {
    if (key->action != KeyAction::pressed || key->modifiers.control || key->modifiers.alt ||
        key->modifiers.super || key->system) return EventResult::unhandled();
    if (!session_.live_progress() && key->key_code != 115 && key->key_code != 27)
      return EventResult::unhandled();
    switch (key->key_code) {
      case 115: if (!key->repeated) session_.editing = !session_.editing; break; // F4
      case 27: session_.editing = false; break;
      case 38: index = (index + labels.size() - 1) % labels.size(); break;
      case 40: index = (index + 1) % labels.size(); break;
      case 37: adjust(false); break;
      case 39: adjust(true); break;
      case 'Z': session_.edit(cx.runtime, EditAction::undo); break;
      case 'R': session_.edit(cx.runtime, EditAction::reset); break;
      case 'E': if (!key->repeated) session_.edit(cx.runtime, EditAction::export_diff); break;
      default: return EventResult::unhandled();
    }
  } else if (const auto* click = std::get_if<PointerButton>(&event);
             click && click->pressed && click->button == MouseButton::left) {
    const auto p = click->position;
    if (contains(back, p)) session_.editing = false;
    else if (!session_.live_progress()) return EventResult::unhandled();
    else if (contains(undo, p)) session_.edit(cx.runtime, EditAction::undo);
    else if (contains(reset, p)) session_.edit(cx.runtime, EditAction::reset);
    else if (contains(send, p)) session_.edit(cx.runtime, EditAction::export_diff);
    else {
      for (std::size_t i = 0; i < labels.size(); ++i) {
        if (!contains(row(i), p)) continue;
        index = i;
        if (contains(step(i, false), p)) adjust(false);
        if (contains(step(i, true), p)) adjust(true);
        break;
      }
    }
  } else return EventResult::unhandled();
  cx.request_render();
  return EventResult::consumed_event();
}

void Panel::paint_edits(PaintList& list) const {
  list.fill_text({{20, 16}, {198, 32}}, ink, "Live parameters", {}, 21);
  list.fill_text({{222, 22}, {146, 22}}, mint, "Progress A / B", {}, 14);
  button(list, back, "Back    Esc");
  const auto* live = session_.live_progress();
  if (!live) {
    list.fill_text({{32, 130}, {770, 24}}, muted, "Waiting for live configuration...", {}, 15);
    return;
  }
  const auto& edits = session_.edits();
  list.fill_text({{371, 22}, {298, 22}}, edits.dirty() ? mint : muted,
                 edits.dirty() ? "Temporary overrides" : "No overrides", {}, 14);
  list.push_clip({{24, 56}, {792, 24}});
  list.fill_text({{24, 56}, {1800, 24}}, live->error() ? rgb(255, 147, 151) : muted, session_.live_status(), {}, 14);
  list.pop_clip();
  list.fill_rounded_rect({{16, 102}, {808, 334}}, panel, BorderRadii::all(9));
  for (std::size_t i = 0; i < labels.size(); ++i) {
    const float y = row(i).origin.y + 13;
    const bool active = session_.edit_row == i, enabled = edits.available(i);
    if (active) {
      list.fill_rounded_rect(row(i), highlight, BorderRadii::all(6));
      list.fill_rounded_rect({{25, y - 1}, {3, 24}}, mint, BorderRadii::all(1));
    }
    list.fill_text({{43, y}, {141, 24}}, active ? mint : ink, labels[i].title, {}, 15);
    list.fill_text({{196, y}, {198, 24}}, muted, labels[i].binding, {}, 14);
    if (auto color = edits.swatch(i)) {
      const Rect sample{{410, y}, {22, 22}};
      list.fill_rounded_rect(sample, *color, BorderRadii::all(5));
      list.stroke_rounded_rect(sample, muted, BorderRadii::all(5), 1);
    }
    list.fill_text({{448, y}, {130, 24}}, enabled ? ink : muted, enabled ? edits.value(i) : "No slider", {}, 15);
    if (edits.changed(i)) list.fill_text({{580, y}, {82, 24}}, mint, "Edited", {}, 14);
    button(list, step(i, false), "-", enabled);
    button(list, step(i, true), "+", enabled);
  }
  button(list, undo, "Undo   Z", edits.can_undo());
  button(list, reset, "Reset   R", edits.dirty());
  button(list, send, "Export diff to stdout   E");
  list.fill_text({{24, 506}, {792, 22}}, ink,
                 "Up / Down: select     Left / Right or click - / +: change     Esc / F4: back to inspector, keep edits", {}, 14);
  list.fill_text({{24, 532}, {792, 22}}, muted,
                 "Applies to open Progress windows. Closing the inspector clears overrides. No files are written.", {}, 14);
  const char* snapshot = !frame_ ? "No snapshot" : live_ ? "Current snapshot" : "Historical snapshot";
  list.fill_text({{24, 558}, {792, 22}}, muted, std::string(snapshot) +
                 "   /   Edits do not refresh snapshots. Return to the inspector and press F5 to capture.", {}, 13);
}
} // namespace inspector

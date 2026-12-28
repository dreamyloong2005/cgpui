#include "output_picker.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <utility>

namespace lab::media {
using namespace cgpui;

using cgpui::media::OutputDevice;

OutputPicker::OutputPicker(cgpui::media::MediaSession& session, cgpui::media::OpenOutput system, NamedOutput open)
    : session_(session), system_(std::move(system)), open_(std::move(open)) {}

std::optional<bool> OutputPicker::available() const {
  if (!revision_) return std::nullopt;
  return choices_ && !choices_->empty();
}

bool OutputPicker::update(DeviceList list) {
  const auto same = [](const auto& a, const auto& b) { return a.id == b.id && a.label == b.label; };
  if (revision_ && (list ? choices_ && std::ranges::equal(*choices_, *list, same) : !choices_)) return false;
  choices_ = std::move(list);
  ++revision_;
  enabled_ = false; // Disarm actions until layout installs the new snapshot.
  refresh_label();
  return true;
}

void OutputPicker::refresh_label() {
  if (!choices_) display_ = "List unavailable  /  " + selected_.label;
  else if (selected_.id.empty()) display_ = choices_->empty() ? "No audio outputs" : selected_.label;
  else {
    const auto match = std::ranges::find(*choices_, selected_.id, &OutputDevice::id);
    if (match != choices_->end()) selected_.label = match->label;
    display_ = (match == choices_->end() ? "Missing  /  " : "") + selected_.label;
  }
}

bool OutputPicker::advance(std::uint64_t generation) {
  if (!enabled_ || generation_ != generation || session_.status().generation != generation) return false;
  OutputDevice next{"", "System default"};
  if (choices_) {
    const auto& list = *choices_;
    auto it = std::ranges::find(list, selected_.id, &OutputDevice::id);
    if (selected_.id.empty()) it = list.begin();
    else if (it != list.end()) ++it;
    if (it != list.end()) next = *it;
  }
  auto output = system_;
  if (!next.id.empty()) output = [open = open_, id = next.id](auto f) { return open(f, id); };
  if (!session_.select_output(std::move(output))) return false;
  selected_ = std::move(next); // Only an explicit action changes the requested ID.
  refresh_label();
  enabled_ = false;
  return true;
}

void OutputPicker::layout(WidgetTreeBuilder& builder, Size size,
                          const cgpui::media::Playback& p, bool visible) {
  using cgpui::media::Phase;
  generation_ = p.generation;
  enabled_ = false;
  bounds_ = {};
  if (!visible || !p.format.channels) return;
  enabled_ = (!selected_.id.empty() || available().value_or(false)) &&
             (p.phase == Phase::playing || p.phase == Phase::paused || (p.phase == Phase::failed && p.output_lost));
  bounds_ = {{20, size.height - 40}, {size.width - 40, 32}};
  WidgetNode node{.role = AccessibilityRole::button, .name = "Next audio output",
      .value = display_, .patterns = {.invokable = true},
      .bounds = bounds_, .hit_testable = true, .enabled = enabled_};
  if (enabled_) node.cursor = CursorShape::pointing_hand;
  node.on_action = [weak = weak_from_this(), generation = generation_, revision = revision_]
      (const AccessibilityActionRequested& e) {
    const auto self = weak.lock();
    if (self && revision == self->revision_ && e.kind == AccessibilityActionKind::invoke && self->advance(generation))
      return EventResult::consumed_event();
    return EventResult::unhandled();
  };
  builder.add(builder.root(), std::move(node));
}

bool OutputPicker::handle(const PlatformEvent& event, const ViewContext& cx) {
  if (!enabled_ || cx.input_state().pointer_captured) return false;
  if (const auto* key = std::get_if<KeyboardKey>(&event)) {
    if (key->action != KeyAction::pressed || key->key_code != 'D' || key->repeated ||
        key->modifiers.alt || key->modifiers.control || key->modifiers.super || key->modifiers.shift) return false;
  } else if (const auto* button = std::get_if<PointerButton>(&event)) {
    if (!button->pressed || button->button != MouseButton::left || !contains(bounds_, button->position))
      return false;
  } else return false;
  if (!advance(generation_)) return false;
  cx.request_render();
  return true;
}

void OutputPicker::paint(PaintList& list, const WorkbenchTheme& t) const {
  if (!bounds_.size.width) return;
  list.fill_rounded_rect(bounds_, t.surface, BorderRadii::all(5));
  list.push_clip(bounds_);
  const auto y = bounds_.origin.y + 5;
  list.fill_text({{32, y}, {124, 22}}, enabled_ ? t.accent : t.text_muted, "D   Next output", t.font, 13);
  list.fill_text({{158, y}, {bounds_.size.width - 146, 22}}, enabled_ ? t.text : t.text_muted,
                 display_, t.font, 13);
  list.pop_clip();
}

} // namespace lab::media

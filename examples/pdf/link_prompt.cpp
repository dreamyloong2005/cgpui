#include "link_prompt.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <utility>

namespace lab::pdf {
using namespace cgpui;
namespace {

bool fits(Size viewport) { return viewport.width >= 320 && viewport.height >= 320; }

bool plain_press(const KeyboardKey* key) {
  if (!key || key->action != KeyAction::pressed || key->repeated ||
      key->repeat_count != 1 || key->system) return false;
  const auto m = key->modifiers;
  return !m.shift && !m.control && !m.alt && !m.super;
}

} // namespace

bool LinkPrompt::active() const { return mode_ != Mode::closed; }

bool LinkPrompt::current(const cgpui::pdf::ReaderStatus& s, const ViewContext& cx) const {
  const auto input = cx.input_state();
  return s.pages && s.generation == generation_ && fits(cx.viewport_size) &&
         input.keyboard_focus_element_owner == owner_ && !input.pointer_captured &&
         (mode_ != Mode::inspected || s.links.phase != cgpui::pdf::LinkPhase::idle);
}

void LinkPrompt::dismiss(cgpui::pdf::Reader& reader) {
  if (mode_ == Mode::inspected && generation_ == reader.status().generation) reader.clear_link();
  mode_ = Mode::closed;
  pressed_ = Press::none;
  painted_ = false;
  url_.clear();
}

void LinkPrompt::confirm(cgpui::pdf::Reader& reader, const ViewContext& cx) {
  // Do not act on a newly completed request before the user can see it.
  if (!painted_ || mode_ != Mode::inspected || url_.empty() ||
      reader.status().links.phase != cgpui::pdf::LinkPhase::confirm ||
      reader.pending_link() != url_) return;
  // Disarm before calling the platform, which may re-enter the window.
  auto url = std::move(url_);
  dismiss(reader);
  const auto result = cx.runtime.try_open_url(std::move(url));
  if ((!result || !result->opened) && !active() && current(reader.status(), cx))
    mode_ = Mode::failed;
}

void LinkPrompt::click(cgpui::pdf::Reader& reader, const PointerButton& button, const ViewContext& cx) {
  const auto p = button.position;
  if (button.pressed) {
    pressed_ = Press::none;
    if (button.click_count != 1 || !painted_) return;
    if (contains(cancel_, p)) pressed_ = Press::cancel;
    else if (mode_ == Mode::picking) {
      painted_ = false;
      mode_ = reader.inspect_link(p) ? Mode::inspected : Mode::missed;
    } else if (!url_.empty() && contains(open_, p)) pressed_ = Press::open;
    return;
  }
  // The release of the click on the PDF must never confirm its own link.
  const auto press = std::exchange(pressed_, Press::none);
  if (press == Press::cancel && contains(cancel_, p)) dismiss(reader);
  else if (press == Press::open && contains(open_, p)) confirm(reader, cx);
}

bool LinkPrompt::input(cgpui::pdf::Reader& reader, const PlatformEvent& event, const ViewContext& cx) {
  const auto* key = std::get_if<KeyboardKey>(&event);
  if (!active()) {
    if (!plain_press(key) || key->key_code != 'L' || !fits(cx.viewport_size)) return false;
    const auto input = cx.input_state();
    const auto status = reader.status();
    if (!status.ready || input.pointer_captured || !input.keyboard_focus_element_owner) return false;
    generation_ = status.generation;
    owner_ = *input.keyboard_focus_element_owner;
    mode_ = Mode::picking;
    return true;
  }
  const auto* focus = std::get_if<WindowFocused>(&event);
  const auto* activation = std::get_if<WindowActivated>(&event);
  const auto* minimized = std::get_if<WindowMinimized>(&event);
  if ((focus && !focus->focused) || (activation && !activation->active) ||
      (minimized && minimized->minimized) || !current(reader.status(), cx)) {
    dismiss(reader);
    cx.request_render();
    return false; // Let the host observe focus and capture changes too.
  }
  if (std::holds_alternative<WindowResized>(event)) {
    pressed_ = Press::none;
    painted_ = false;
    return false;
  }
  if (key) {
    if (key->action == KeyAction::pressed && key->key_code == 27) dismiss(reader);
    else if (plain_press(key) && key->key_code == 'O' && pressed_ == Press::none) confirm(reader, cx);
    return true;
  }
  if (const auto* button = std::get_if<PointerButton>(&event)) {
    if (button->button == MouseButton::left) click(reader, *button, cx);
    return true;
  }
  if (std::holds_alternative<PointerExited>(event) || std::holds_alternative<PointerCaptureChanged>(event))
    pressed_ = Press::none;
  return std::holds_alternative<PointerScrolled>(event) || std::holds_alternative<PointerMoved>(event) ||
         std::holds_alternative<TextInput>(event) || std::holds_alternative<ImeComposition>(event) ||
         std::holds_alternative<ImeDeleteSurroundingText>(event);
}

} // namespace lab::pdf

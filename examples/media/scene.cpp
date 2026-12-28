#include "scene.hpp"

#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <utility>

namespace lab::media {
using namespace cgpui;

Scene::Scene(std::filesystem::path file, cgpui::media::OpenDecoder decoder, cgpui::media::OpenOutput audio,
             OutputSource outputs)
    : session(std::move(decoder), audio), player({0x4d454401}, session) {
  if (outputs.open && outputs.enumerate && outputs.subscribe) {
    picker_ = std::make_shared<OutputPicker>(session, std::move(audio), std::move(outputs.open));
    monitor_ = std::make_shared<OutputMonitor>(std::move(outputs), [weak = picker_->weak_from_this()](DeviceList list) {
      auto picker = weak.lock();
      return picker && picker->update(std::move(list));
    });
  }
  const auto name = file.filename().u8string();
  name_.assign(name.begin(), name.end());
  session.set_volume(0.15F);
  session.open(std::move(file), false);
}

bool Scene::ticking() const { return player.refresh_scheduled(); }

std::optional<bool> Scene::outputs_ready() const {
  if (picker_ && player.playback().format.channels) return picker_->available();
  return true;
}

AnyElement Scene::render(ViewContext& cx) {
  theme_ = workbench_theme(cx.runtime.system_appearance());
  const auto [w, h] = cx.viewport_size;
  fullscreen_ = cx.platform_window.lifecycle_state().display_state == PlatformWindowDisplayState::fullscreen;
  player.set_immersive(fullscreen_);
  ready = player.layout(fullscreen_ ? Rect{{}, {w, h}} : Rect{{20, 60}, {w - 40, h - 108}}, cx);
  WidgetTreeBuilder builder(cx);
  player.append_elements(builder, builder.root(), first_);
  if (picker_) {
    if (player.playback().format.channels) monitor_->start(cx);
    picker_->layout(builder, cx.viewport_size, player.playback(), ready && !fullscreen_);
  }
  builder.install(cx);
  first_ = !ready;

  player.update_refresh(cx);
  return {};
}

void Scene::paint(PaintList& list, Size size) {
  const auto [w, h] = size;
  const auto& t = theme_;
  list.fill_rect({{}, size}, t.surface_alt);
  if (!ready) {
    list.fill_text({{16, 18}, {304, 24}}, t.text, "Enlarge the window to 470 × 348", t.font, 15);
    return;
  }
  player.paint(list, t);
  if (fullscreen_) return;
  const auto& p = player.playback();
  list.fill_rounded_rect({{20, 18}, {4, 23}}, t.accent, BorderRadii::all(2));
  list.fill_text({{36, 16}, {w - 232, 30}}, t.text, name_, t.font, 19);
  list.fill_text({{w - 178, 21}, {163, 24}}, p.error ? t.dirty : t.text_muted, player.state_label(), t.font, 14);
  if (picker_ && p.format.channels) return picker_->paint(list, t);
  const auto hint = w >= 980 ?
      "Space  Play / Pause    ← →  Seek 1 s    Home  Start    ↑ ↓  Volume    M  Mute    R  Speed    "
      "C  Subtitles    B  Suspend / Resume    F  Fullscreen    Esc  Cancel"
      : w >= 700 ? "Space  Play / Pause    ← →  Seek    R  Speed    C  Subtitles    B  Suspend / Resume    F  Fullscreen"
                 : "Space  Play / Pause    B  Suspend / Resume    F  Fullscreen";
  list.fill_text({{22, h - 34}, {w - 44, 22}}, t.text_muted, hint, t.font, 13);
}

EventResult Scene::handle_event(const PlatformEvent& event, const ViewContext& cx) {
  if (picker_ && picker_->handle(event, cx)) return EventResult::consumed_event();
  // Backgrounding is explicit; minimizing the window still allows playback.
  if (const auto* key = std::get_if<KeyboardKey>(&event);
      key && key->key_code == 'B' && key->action == KeyAction::pressed && !key->repeated &&
      !key->modifiers.shift && !key->modifiers.control && !key->modifiers.alt && !key->modifiers.super &&
      !cx.input_state().pointer_captured) {
    using cgpui::media::Phase;
    const auto phase = session.status().phase;
    const bool resume = phase == Phase::suspending || phase == Phase::suspended;
    if (!(resume ? session.resume() : session.suspend())) return EventResult::unhandled();
    cx.request_render();
    return EventResult::consumed_event();
  }
  const auto result = player.handle_event(event, cx);
  return result.consumed ? result : display_key(event, cx);
}

} // namespace lab::media

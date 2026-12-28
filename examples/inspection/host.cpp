#include "host.hpp"
#include "panel.hpp"
#include "cgpui/prelude.hpp"

namespace inspection {
using namespace cgpui;
using namespace cgpui::devtools;

class Host::ConsentView final : public View {
 public:
  explicit ConsentView(Host& host) : host_(host) {}
  AnyElement render(ViewContext&) override { return {}; }

  void paint(PaintList& list, Size size) override {
    // Never cache a projection across paints or retain a source frame.
    const auto snapshot = host_.read();
    host_.painted_ = host_.grant_.status();
    host_.waiting_ = host_.painted_ == Status::idle && !host_.target_ready();
    paint_panel(list, size, host_.painted_, snapshot ? &*snapshot : nullptr, host_.request_.scope, host_.waiting_);
  }

  EventResult handle_event(const PlatformEvent& event, const ViewContext& cx) override {
    const auto* key = std::get_if<KeyboardKey>(&event);
    return key && host_.key(*key, cx) ? EventResult::consumed_event() : EventResult::unhandled();
  }

 private:
  Host& host_;
};

WindowRuntimeId Host::tool() const { return tool_; }
Host::Status Host::presented() const { return presented_; }

bool Host::target_ready() const {
  return observer_ && observer_->status(request_.window) == ObservationStatus::ready;
}

std::optional<InspectionSnapshot> Host::read() {
  if (!observer_) return {};
  auto snapshot = grant_.read(*observer_);
  const auto status = grant_.status();
  if (status != Status::idle && status != Status::pending && status != Status::active) {
    observer_.reset();
    return {};
  }
  return snapshot;
}

void Host::attach(AppContext& cx) {
  request_.window = cx.runtime.root_window_runtime_id();
  request_.duration = std::chrono::seconds(30);
  tool_ = cx.open_window(WindowOptions{}.title("Local inspection").size(560, 360).resizable(false),
                         std::make_unique<ConsentView>(*this)).runtime_id;
  observer_ = std::make_unique<FrameObserver>(cx.runtime, ObservationLimits{.max_nodes = 64, .max_capture_bytes = 0});
  observer_->exclude_window(tool_);
  cx.runtime.set_after_frame_callback([this](const ViewContext& frame) {
    if (frame.window_runtime_id == tool_) {
      presented_ = painted_;
      prompt_visible_ = presented_ == Status::pending && fits_consent(frame.viewport_size);
    } else if (frame.window_runtime_id == request_.window &&
               (waiting_ || presented_ == Status::active)) {
      // Wayland need not deliver an unsolicited expose for an auxiliary window.
      refresh(frame.runtime);
    }
  });
  cx.runtime.set_after_event_callback([this](const ViewContext& context, const EventDispatchRecord& event) {
    if (event.event_kind != EventKind::window_close_requested) return;
    if (context.window_runtime_id != tool_ && context.window_runtime_id != request_.window) return;
    grant_.disconnect();
    refresh(context.runtime);
  });
}

void Host::refresh(WindowRuntime& runtime) {
  Window panel(runtime, tool_);
  if (!panel.active()) grant_.disconnect();
  const auto status = grant_.status();
  if (status != Status::idle && status != Status::pending && status != Status::active) {
    if (timer_.value) (void)runtime.cancel_timer(timer_);
    timer_ = {};
    observer_.reset();
  }
  if (panel.active()) panel.request_render();
}

void Host::expire(const ViewContext& tick) {
  timer_ = {};
  const auto status = grant_.status();
  if (status == Status::pending || status == Status::active) {
    // Timer ticks may be rounded; the session's steady clock is definitive.
    timer_ = tick.runtime.schedule_timer(16, [this](const ViewContext& cx) { expire(cx); });
    return;
  }
  refresh(tick.runtime);
}

bool Host::key(const KeyboardKey& key, const ViewContext& cx) {
  const auto mod = key.modifiers;
  if (!observer_ || key.action != KeyAction::pressed || key.repeated || key.repeat_count != 1 ||
      key.system || mod.control || mod.alt || mod.super || mod.shift) return false;
  const auto status = grant_.status();
  if (status == Status::idle && (key.key_code == 'S' || key.key_code == 'T')) {
    if (!target_ready()) {
      refresh(cx.runtime);
      return false;
    }
    request_.scope = key.key_code == 'S' ? InspectionScope::statistics : InspectionScope::tree_and_statistics;
    if (!grant_.request(*observer_, request_)) return false;
    timer_ = cx.runtime.schedule_timer(request_.duration.count(), [this](const ViewContext& tick) { expire(tick); });
    if (!timer_.value) grant_.deny();
  } else if (status == Status::pending && key.key_code == 13 && prompt_visible_ && fits_consent(cx.viewport_size)) {
    (void)grant_.approve(*observer_, request_);
  } else if (status == Status::pending && key.key_code == 27) {
    grant_.deny();
  } else if (status == Status::active && key.key_code == 27) {
    grant_.revoke();
  } else return false;
  refresh(cx.runtime);
  return true;
}

} // namespace inspection

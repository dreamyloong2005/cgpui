#include "preview_host.hpp"
#include "preview_controls.hpp"

#include "cgpui/prelude.hpp"

#include <algorithm>

namespace inspector {
using namespace cgpui;
using std::to_string;

std::optional<Reply> PreviewHost::act(const FrameSample& frame, int percent) {
  if (frame.resource_revision != live_.revision()) return {};
  const auto* node = progress_controls(frame)->slider;
  if (!node) return finish("action");
  std::string_view action = request_.argument;
  const bool trace = action.ends_with(" trace");
  if (trace) action.remove_suffix(6);
  std::uint32_t key = 0;
  if (action == node->key + " right") key = 39;
  else if (action == node->key + " left") key = 37;
  else return finish("action");
  if (!started_) {
    before_ = frame.key.present_sequence;
    dispatch_ = 0;
    Window(runtime_, frame.key.window).with_context([&](const ViewContext& cx) {
      // Use the step advertised by this window's live slider, not a cached default.
      const auto tree = cx.accessibility_snapshot();
      const auto* slider = tree.node(*node->element_id);
      if (!slider || slider->role != AccessibilityRole::slider || !slider->patterns.range) return;
      const auto step = slider->patterns.range->large_change;
      if (step != 5 && step != 50) return;
      expected_ = std::clamp(percent + static_cast<int>(key == 39 ? step : -step), 0, 100);
      started_ = true;
      const auto test = cx.test_context();
      test.focus(*node->element_id);
      test.dispatch_keystroke(KeyboardKey{.key_code = key});
      if (!trace) return;
      // The context is a pre-dispatch snapshot. Confirm a new event on this
      // same live window, never a later timer's "most recent" input.
      const auto* record = runtime_.window_runtime_record(frame.key.window);
      if (!record || !record->active || !record->last_event_dispatch) return;
      const auto& event = *record->last_event_dispatch;
      if (cx.last_event_dispatch && event.sequence <= cx.last_event_dispatch->sequence) return;
      if (event.event_kind == EventKind::keyboard_key && event.route.target_element_id == node->element_id &&
          event.result.consumed && !event.result.cancelled) dispatch_ = event.sequence;
    });
    if (!started_) return finish("schema");
    return {};
  }
  if (frame.key.present_sequence <= before_) return {};
  if (percent != expected_ || !node->focused) return finish("unhandled");
  if (trace && !dispatch_) return finish("unhandled");
  return finish("ok", progress_fields(frame, percent) + (trace ? " dispatch=" + to_string(dispatch_) : ""));
}

std::optional<Reply> PreviewHost::reload(const FrameSample& frame) {
  // H1 is application scoped. The registered primary window owns this action.
  if (frame.key.window != a_) return finish("denied");
  if (!Window(runtime_, b_).active()) return finish("missing");
  if (!started_) {
    auto patch = devtools::parse_live_config(request_.argument, LiveProgress::schema());
    const auto result = live_.apply(runtime_, observer_, {request_.id, std::move(patch)});
    const auto revision = "revision=" + to_string(live_.revision());
    if (result == Commit::rejected) {
      const auto& e = *live_.error();
      return finish("rejected", revision + " line=" + to_string(e.line) + " column=" + to_string(e.column));
    }
    if (result == Commit::stale) return finish("stale");
    started_ = true;
    if (result == Commit::applied) return {};
  }
  const auto other = sample(b_);
  if (!other || frame.resource_revision != live_.revision() || other->resource_revision != live_.revision()) return {};
  if (!progress_percent(*other)) return finish("schema");
  return finish("ok", "revision=" + to_string(live_.revision()) + " frame=" + to_string(frame.key.present_sequence)
                + " other=" + to_string(other->key.present_sequence));
}

std::optional<Reply> PreviewHost::capture() {
  if (!started_) {
    started_ = true;
    ticket_ = observer_.request_capture(runtime_, WindowRuntimeId{request_.window});
  }
  switch (ticket_.status()) {
    case CaptureStatus::pending: return {};
    case CaptureStatus::ready: break;
    case CaptureStatus::unsupported: return finish("unsupported");
    case CaptureStatus::busy: return finish("busy");
    case CaptureStatus::limit_exceeded: return finish("limit");
    case CaptureStatus::invalidated: return finish("stale");
    default: return finish("readback");
  }
  const auto sample = ticket_.frame();
  const auto earliest = ticket_.id().earliest;
  if (!sample || sample->key.session != earliest.session ||
      sample->key.window.value != request_.window || sample->key.generation != request_.generation ||
      sample->key.window != earliest.window || sample->key.generation != earliest.generation ||
      sample->key.present_sequence < earliest.present_sequence) return finish("stale");
  const auto percent = progress_percent(*sample);
  if (!percent) return finish("schema");
  if (progress_controls(*sample)->number) return finish("denied");
  const auto image = ticket_.pixels();
  if (!image || !image->valid()) return finish("readback");
  auto reply = finish("ok", progress_fields(*sample, *percent) + " width=" + to_string(image->width) +
                      " height=" + to_string(image->height) + " encoding=" +
                      (image->encoding == RendererFramePixelEncoding::linear ? "linear" : "srgb"));
  reply.pixels = image->rgba8;
  return reply;
}
} // namespace inspector

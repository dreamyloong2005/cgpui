#include "panel.hpp"

#include "cgpui/prelude.hpp"

#include <cstdlib>
#include <iostream>
#include <string_view>

namespace inspector {
using namespace cgpui;

bool Session::verify_target(const ViewContext& cx) {
  const auto frame = ticket.frame();
  const auto last = cx.runtime.last_render_record();
  if (!frame || !last || !last->statistics || last->statistics->image_command_count != 1 ||
      observer->latest(tool) || frame->key.window != target ||
      frame != observer->latest(target)) return false;
  const auto backend = frame->backend.backend;
  if (backend == RendererBackend::unknown || backend != cx.renderer.backend_info().backend)
    return false;
  const std::string_view name = backend == RendererBackend::dx12 ? "dx12" :
      backend == RendererBackend::vulkan ? "vulkan" : "metal";
  const auto* request = std::getenv("CGPUI_RENDERER");
  if (request && (*request != '\0') && request != name && std::string_view(request) != "auto")
    return false;
  if (layout_mode()) return last->view_id == cx.view_id && last->statistics->present_count == 1 &&
                            verify_layout(cx, name);

  const auto handle = devtools::search_keys(*frame, "demo/slider");
  if (handle.size() != 1) return false;
  const auto& slider = frame->nodes[handle.front().index];
  if (!slider.bounds || slider.value != (target == root ? "25%" : "75%"))
    return false;
  const auto preview = devtools::fit_preview(layout::canvas, frame->viewport, *ticket.pixels());
  const auto box = preview.outline(*slider.bounds);
  if (!box) return false;
  const Point center{box->origin.x + box->size.width / 2, box->origin.y + box->size.height / 2};
  const auto point = preview.logical_point(center);
  if (!point || devtools::pick(*frame, *point, *observer, cx.runtime).exact != handle.front())
    return false;

  // Exercise inspector-side controls without dispatching a click to the captured window.
  auto* panel = dynamic_cast<Panel*>(cx.runtime.find_view(cx.view_id));
  if (!panel) return false;
  panel->handle_event(PointerButton{.button = MouseButton::left, .pressed = true, .position = center}, cx);
  if (panel->selected() != handle.front()) return false;
  panel->handle_event(KeyboardKey{.key_code = 38}, cx);
  if (!panel->selected() || panel->selected() != devtools::parent(*frame, handle.front())) return false;
  panel->handle_event(TextInput{.text = "demo/bar"}, cx);
  if (!panel->selected() || frame->nodes[panel->selected()->index].key != "demo/bar") return false;
  panel->handle_event(KeyboardKey{.key_code = 27}, cx);
  const auto key = [&](std::uint32_t code) { panel->handle_event(KeyboardKey{.key_code = code}, cx); };
  const auto selected = panel->selected();
  key(118); // F7, no scene capture or changes to selection
  if (!timeline.active() || timeline.paused()) return false;
  key(40);
  if (!timeline.paused()) return false;
  key(119);
  if (!timeline.cpu_detail() || !timeline.paused()) return false;
  key(32);
  if (timeline.paused() || !timeline.cpu_detail()) return false;
  key(120);
  if (timeline.cpu_detail() || !timeline.cpu_detail(CpuView::ui)) return false;
  key(118);
  if (timeline.active() || !timeline.cpu_detail(CpuView::summary) ||
      panel->selected() != selected || ticket.frame() != frame)
    return false;
  std::cout << name << " inspector target=" << frame->key.window.value << " slider=" << slider.value
            << " image=1 pick=live parent=ok search=ok trace_controls=ok cpu_toggle=ok ui_toggle=ok\n";
  return true;
}

void Session::verify_panel(const ViewContext& cx) {
  // Some systems deliver another redraw while quit is being serviced.
  if (smoke_ == Smoke::done || smoke_ == Smoke::dispatching) return;
  if (smoke_ == Smoke::timeline) {
    smoke_ = Smoke::done;
    const auto last = cx.runtime.last_render_record();
    verified = timeline.active() && target == other && last && last->statistics && last->statistics->present_count == 1 &&
               last->statistics->image_command_count == 0 && last->statistics->text_command_count >= 18 &&
               ticket.frame() && ticket.frame()->key.window == other && !observer->latest(tool);
    if (verified) std::cout << "inspector timeline presented=1 image=0 focus=ok capture=acquired/released\n";
    cx.application.quit();
    return;
  }
  // Native expose events can advance the target before the panel paints.
  // Never use historical geometry as a live hit; request a fresh ticket for
  // the very same window generation, with a strict per-target retry limit.
  const auto frame = ticket.frame(), latest = observer->latest(target);
  if (ticket.status() == CaptureStatus::ready && frame && latest && frame->key.window == target &&
      frame->key.session == latest->key.session && frame->key.generation == latest->key.generation &&
      frame->key.present_sequence < latest->key.present_sequence && stale_captures_ < 3) {
    ++stale_captures_;
    capture(cx.runtime, false);
    return;
  }
  if (!verify_target(cx)) {
    smoke_ = Smoke::done;
    const auto last = cx.runtime.last_render_record();
    std::cerr << "Inspector verification failed for window " << target.value
              << " ticket=" << int(ticket.status()) << " snapshot=" << (frame ? frame->key.present_sequence : 0)
              << " latest=" << (latest ? latest->key.present_sequence : 0)
              << " images=" << (last && last->statistics ? int(last->statistics->image_command_count) : -1)
              << " timeline=" << timeline.active() << '\n';
    cx.application.quit();
    return;
  }
  if (smoke_ == Smoke::first) {
    smoke_ = Smoke::second;
    stale_captures_ = 0;
    capture(cx.runtime, true);
    return;
  }
  if (layout_mode()) {
    verified = true;
    smoke_ = Smoke::done;
    cx.application.quit();
    return;
  }
  // Do not infer a presented timeline from key handling; wait for its own tool frame.
  smoke_ = Smoke::dispatching;
  trace_control(TraceControl::open);
  if (!verify_input_trace(cx.runtime)) {
    std::cerr << "Inspector timeline input transitions missing\n";
    smoke_ = Smoke::done;
    cx.application.quit();
    return;
  }
  smoke_ = Smoke::timeline;
  Window(cx.runtime, tool).request_render();
}

} // namespace inspector

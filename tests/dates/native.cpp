// Opt-in desktop readback. All key and pointer events below are injected.
#include "../../examples/dates/scene.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <string_view>

namespace {
using namespace cgpui;
constexpr CivilDate today{2024, 2, 28}, leap{2024, 2, 29}, disabled{2024, 3, 3};
constexpr CivilDate start{2024, 2, 22}, end{2024, 2, 26};

Point center(Rect r) {
  return {r.origin.x + r.size.width * 0.5F, r.origin.y + r.size.height * 0.5F};
}

struct Probe {
  lab::dates::Scene scene;
  std::unique_ptr<FrameObserver> observer;
  RendererBackend backend{};
  CaptureTicket ticket;
  std::optional<std::array<std::uint8_t, 4>> baseline;
  std::string_view phase = "initial";
  unsigned frames = 0;

  auto sample(CivilDate day) const -> decltype(baseline) {
    const auto rect = scene.range.day_rect(day);
    const auto frame = ticket.frame();
    const auto image = ticket.pixels();
    if (!rect || !image || !frame || frame->viewport.width <= 0 || frame->viewport.height <= 0) return {};
    // Avoid numerals, hairline borders and corner radii. Convert logical to backing pixels.
    const auto x = rect->origin.x + rect->size.width * 0.22F;
    const auto y = center(*rect).y;
    return image->pixel_rgba8(static_cast<unsigned>(x * image->width / frame->viewport.width),
                              static_cast<unsigned>(y * image->height / frame->viewport.height));
  }

  bool step(const ViewContext& cx) {
    if (++frames == 1)
      (void)cx.schedule_timer(30'000, [](const ViewContext& frame) { frame.application.quit(); });
    const auto frame = observer->latest(cx.window_runtime_id);
    if (!frame || frame->backend.backend != backend || frames > 200) return false;
    const auto& picker = scene.range;
    const auto semantic = [&](CivilDate day, std::string_view label, bool enabled) {
      const auto rect = picker.day_rect(day);
      return rect && std::ranges::any_of(frame->nodes, [&](const NodeSample& node) {
        return node.role == AccessibilityRole::button && node.enabled == enabled &&
               node.bounds && contains(*node.bounds, center(*rect)) && node.name.contains(label);
      });
    };
    auto input = cx.test_context();
    const auto press = [&](unsigned key, std::string_view next) {
      phase = next;
      input.dispatch_keystroke({.key_code = key});
      return true;
    };
    const auto click = [&](CivilDate day, std::string_view next) {
      const auto rect = picker.day_rect(day);
      if (!rect) return false;
      phase = next;
      input.dispatch_pointer_button(MouseButton::left, true, center(*rect));
      input.dispatch_pointer_button(MouseButton::left, false, center(*rect));
      return true;
    };
    if (phase == "initial") {
      if (picker.value() || picker.anchor() || picker.cursor() != today ||
          !semantic(today, "2024年2月28日，今天", true) || !semantic(leap, "2024年2月29日", true)) return false;
      std::cout << frame->backend.adapter_name << " software=" << frame->backend.software_adapter
                << " scale=" << frame->scale.value << " viewport=" << frame->viewport.width << "x"
                << frame->viewport.height << " nodes=" << frame->nodes.size() << '\n';
      phase = "baseline";
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
      return true;
    }
    if (phase == "baseline") {
      if (ticket.status() == CaptureStatus::pending) return true;
      baseline = sample(start);
      return baseline && press(13, "anchor");
    }
    if (phase == "anchor") return picker.anchor() == today && press(40, "next-week");
    if (phase == "next-week")
      return picker.cursor() == CivilDate{2024, 3, 6} &&
             semantic(disabled, "2024年3月3日，不可选", false) && press(13, "rejected");
    if (phase == "rejected")
      return !picker.value() && picker.anchor() == today &&
             picker.error() == DateError::crosses_disabled && press(27, "cancelled");
    if (phase == "cancelled")
      return !picker.anchor() && !picker.value() && picker.cursor() == today &&
             picker.error() == DateError::none && press(13, "restart");
    if (phase == "restart") return picker.anchor() == today && press(39, "leap");
    if (phase == "leap") return picker.cursor() == leap && press(32, "selected");
    if (phase == "selected") return picker.value() == DateRange{today, leap} && press('L', "week");
    if (phase == "week") return picker.value() == DateRange{start, today} && press('T', "today");
    if (phase == "today") return picker.value() == DateRange{today, today} && press(46, "clear");
    if (phase == "clear") return !picker.value() && click(start, "pointer");
    if (phase == "pointer") {
      const auto rect = picker.day_rect(end);
      if (!rect || picker.anchor() != start) return false;
      phase = "hover";
      input.dispatch_pointer_move(center(*rect));
      return true;
    }
    if (phase == "hover")
      return !picker.value() && picker.preview() == DateRange{start, end} && click(end, "range");
    if (picker.value() != DateRange{start, end} || picker.anchor()) return false;
    if (phase == "range") {
      phase = "capture";
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
      return true;
    }
    if (phase != "capture") return false;
    if (ticket.status() == CaptureStatus::pending) return true;
    const auto active = sample(start);
    const auto neighbor = sample({2024, 2, 21});
    if (!active || !neighbor || active == neighbor || active == baseline) return false;
    std::cout << "dates.range input=injected keyboard=ok escape=ok crossing=blocked shortcuts=ok"
              << " pointer=ok hover=ok semantics=ok pixels=ok frames=" << frames << std::endl;
    phase = "done";
    return false;
  }
};
} // namespace

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  Probe probe;
  const std::string_view backend = argv[1];
  if (backend == "dx12") probe.backend = RendererBackend::dx12;
  else if (backend == "vulkan") probe.backend = RendererBackend::vulkan;
  else if (backend == "metal") probe.backend = RendererBackend::metal;
  else return 2;
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("dates.range").size(940, 640).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!probe.step(frame)) frame.application.quit();
    });
  };
  const auto result = app->run(probe.scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  if (!result && probe.phase == "done") return 0;
  std::cerr << "dates.range failed backend=" << backend << " phase=" << probe.phase
            << " frames=" << probe.frames << " capture=" << static_cast<int>(probe.ticket.status()) << '\n';
  return 4;
}

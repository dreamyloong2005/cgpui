#include "inspector_structure.hpp"

int main() try {
  using inspector_guard::check;
  check("include/cgpui/ui/paint.hpp", 280, {"friend struct RuntimePaintReservation;", "commands() const;"},
        {"commands_.reserve(", "paint_reservation_internal.hpp"});
  check("include/cgpui/ui/detail/window_runtime_opaque_declarations.hpp", 55,
        {"friend struct RuntimePaintReservation;"}, {"paint_reservation_internal.hpp"});
  check("include/cgpui/ui/runtime_rendering.hpp", 80, {"render_view("}, {"paint_hint", "RuntimePaintReservation"});
  check("src/ui/runtime_window_store_internal.hpp", 40, {"RuntimePaintReservation paint_reservation;"},
        {"PaintList ", "PaintCommand>"});
  check("src/ui/paint_reservation_internal.hpp", 50, {"struct Ticket", "std::array<Ticket, 8>",
        "std::unique_ptr<History>", "WindowRuntimeId window"}, {"std::vector", "thread_local", "PaintCommand>"});
  check("src/ui/paint_reservation.cpp", 80, {"sizeof(PaintCommand)", "slot.window == window",
        "ticket.revision != slot.revision", "list.commands_.reserve(", "std::bad_alloc", "std::length_error"},
        {"request_render(", "thread_local", "FrameObserver", "push_back(", "std::unordered_map"});
  check("src/ui/runtime_run.cpp", 141, {"paint_reservation.reset()"});
  check("src/ui/observation/render_internal.hpp", 25, {"std::size_t paint_hint = 0"});
  const auto render = check("src/ui/render_view.cpp", 110,
      {"renderer.begin_frame()", "sample->timing.begin()", "RuntimePaintReservation::apply(", "view.paint("},
      {"commands_.reserve(", "catch ("});
  if (!(render.find("renderer.begin_frame()") < render.find("sample->timing.begin()") &&
        render.find("sample->timing.begin()") < render.find("RuntimePaintReservation::apply(") &&
        render.find("RuntimePaintReservation::apply(") < render.find("view.paint(")))
    throw std::runtime_error("reserve only on acquired frames, inside paint timing");
  for (bool child : {false, true}) {
    const auto frame = check(child ? "src/ui/runtime_window_frame_results.cpp" : "src/ui/runtime_renderer_frame_results.cpp",
        child ? 120 : 160, {"hints.begin(", "render_view(", "hint.commands", "if (!result)", "hints.publish(",
        "frame_statistics.paint_command_count", "sample->publish("}, {"commands_.reserve(", "sizeof(PaintCommand)"});
    if (!(frame.find("hints.begin(") < frame.find("render_view(") && frame.find("render_view(") < frame.find("if (!result)") &&
          frame.find("if (!result)") < frame.find("hints.publish(") && frame.find("hints.publish(") < frame.find("sample->publish(")))
      throw std::runtime_error("paint history must follow completed frames");
  }
  check("tests/ui/mcpp.toml", 220, {"paint_reservation_runtime_test.cpp", "paint_reservation_storage_test.cpp",
        "paint_reservation_history_test.cpp", "paint_reservation_peak_test.cpp"});
  check("tests/ui/paint_reservation_runtime_test.cpp", 145,
        {"frame_not_ready", "on_present", "renderer_recovery_pending", "try_open_window(", "restarted()"});
  check("tests/ui/paint_reservation_storage_test.cpp", 130,
        {"std::bad_alloc", "PAINT_RESERVATION", "identical(", "operator new("});
  check("tests/ui/paint_reservation_peak_test.cpp", 175,
        {"PAINT_PEAK", "operator new(", "operator delete(", "Scope pause(nullptr)", "meter.blocks.empty()",
         "hints.begin(", "hints.publish(", "RuntimePaintReservation::apply(", "fill_rounded_rect(",
         "fresh.peak", "reserved.peak", "after_empty", "capped_drop"},
        {"steady_clock", "request_pixel_capture("});
  check("tests/ui/paint_reservation_history_test.cpp", 60, {"alias", "stale", "hints.reset()"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

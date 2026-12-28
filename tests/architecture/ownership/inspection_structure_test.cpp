#include "inspector_structure.hpp"
#include "../support/architecture_test_discovery_test_support.hpp"

using inspector_guard::check;

int main() try {
  const auto private_data = {"PreviewProtocol", "preview_protocol.hpp", "PreviewHost", "CaptureTicket",
                             "request_capture(", "dispatch_keystroke(", "test_context(", "std::filesystem",
                             "socket(", "listen(", "getenv(", "std::cout", "std::cin", "parse_live_config("};
  const auto api = check("include/cgpui/devtools/inspection.hpp", 75,
        {"class InspectionSession", "InspectionRequest", "InspectionScope", "InspectionSnapshot",
         "InspectionStatus", "bool enabled = false", "read(const FrameObserver&)", "disconnect()"}, private_data);
  for (const auto* raw : {"std::string", "FrameSample", "FrameKey", "NodeSample", "FrameStatistics",
                          "ElementId", "Renderer", "WindowRuntime&", "PaintList", "std::function", "void*"})
    if (api.contains(raw)) throw std::runtime_error("Raw data in inspection interface");
  const auto leaf = check("src/devtools/inspect/inspection.cpp", 110,
        {"InspectionSession::approve(", "InspectionSession::read(", "steady_clock", "request_ != confirmed",
         "frame->key.session", "frame->key.generation", "frame->key.window", "ObservationStatus::ready",
         "InspectionScope::tree_and_statistics", "node.parent, node.role", "Status::expired"}, private_data);
  for (const auto* raw : {"node.key", "node.text", "node.name", "node.value", "frame->input", "frame->backend",
                          "frame->paint_samples", "WindowRuntime&", "WindowRuntime*", "WindowRuntime::",
                          "window_runtime.hpp", "request_render(", "examples/"})
    if (leaf.contains(raw)) throw std::runtime_error(std::string("Unexpected inspection dependency: ") + raw);
  check("packages/devtools/mcpp.toml", 35, {"src/devtools/inspect/*.cpp"}, {"examples/"});
  for (const auto* file : {"packages/ui/mcpp.toml", "packages/app/mcpp.toml", "examples/component_lab/mcpp.toml",
                           "include/cgpui/prelude.hpp"})
    check(file, 310, {}, {"devtools/inspection.hpp", "cgpui.devtools", "examples/inspection"});
  check("mcpp.toml", 155, {"examples/inspection"});
  check("examples/inspection/mcpp.toml", 35, {"cgpui.devtools", "lab_inspection", "host.cpp", "panel.cpp"},
        {"cgpui.inspector", "ui-testing", "tests/"});
  check("examples/inspection/main.cpp", 35, {"--enable-inspection", "if (enabled)", "host.attach("}, private_data);
  check("examples/inspection/host.hpp", 55, {"class Host", "InspectionSession", "ConsentView"}, private_data);
  check("examples/inspection/host.cpp", 145,
        {"exclude_window(", "max_capture_bytes = 0", "grant_.approve(", "grant_.deny()", "grant_.revoke()",
         "grant_.disconnect()", "grant_.read(", "schedule_timer(", "prompt_visible_", "observer_.reset()",
         "fits_consent(frame.viewport_size)", "fits_consent(cx.viewport_size)"},
        private_data);
  for (const auto* name : {"panel.hpp", "panel.cpp"}) {
    const auto panel = check("examples/inspection/" + std::string(name), 145,
                            {"paint_panel(", "InspectionSnapshot", "fits_consent("}, private_data);
    for (const auto* forbidden : {"FrameObserver", "WindowRuntime", "FrameSample", "InspectionSession", "host.hpp"})
      if (panel.contains(forbidden)) throw std::runtime_error("Viewer must not own observation or consent");
  }
  const std::string probe = "tests/header_cleanliness/inspection_header_cleanliness.cpp";
  if (!cgpui_test::architecture_registered_sources(CGPUI_SOURCE_ROOT).contains(probe))
    throw std::runtime_error("missing registration: " + probe);
  check(probe, 12, {"#include \"cgpui/devtools/inspection.hpp\"", "devtools::InspectionSession"});
  check("tests/devtools/mcpp.toml", 60,
        {"inspection_session_test.cpp", "inspection_panel_test.cpp", "inspection_generation_test.cpp", "lab_inspection_probe"});
  check("tests/devtools/inspection_panel_test.cpp", 85, {"Status::pending", "PaintCommandKind::text", "previous"});
  check("tests/devtools/inspection_session_test.cpp", 160,
        {"TestApp", "Status::denied", "Status::expired", "Status::disconnected", "simulate_resize("});
  check("tests/devtools/inspection_generation_test.cpp", 110,
        {"RuntimeFixture", "runtime.run(", "different_observer()", "generation"});
  check("tests/devtools/native_inspection.cpp", 150,
        {"dispatch_keystroke(", "physical=unverified", "cancel_timer(poll)", "Status::expired"});
  check("examples/sdk_consumer/tools.cpp", 85, {"devtools::InspectionSession", "local.revoke()"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

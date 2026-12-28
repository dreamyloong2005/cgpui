#include "inspector_structure.hpp"

using inspector_guard::check;

int main() try {
  check("examples/inspector/mcpp.toml", 40,
        {"progress_edits.cpp", "edit_diff.cpp", "panel_edits.cpp", "session_edits.cpp", "-Wl,--gc-sections"});
  check("examples/inspector/main.cpp", 70, {"--edit", "session.editing_enabled", "session.live_path.empty()"});
  check("examples/inspector/progress_edits.hpp", 55, {"class ProgressEdits", "enum class EditAction"},
        {"#include \"session.hpp\"", "filesystem", "PaintList"});
  check("examples/inspector/progress_edits.cpp", 130,
        {"ProgressEdits::bind(", "undo_.size() == 32", "live.install(", "revision_ != live.revision()",
         "child.key ==", "patch.layout["},
        {"std::cout", "filesystem", "set_percent(", "set_app_theme(", "set_window_theme(", "request_capture"});
  check("examples/inspector/edit_diff.cpp", 85, {"ProgressEdits::diff()", "changed(0)", "std::to_chars"},
        {"std::cout", "filesystem", "LiveProgress", "WindowRuntime", "fstream"});
  check("examples/inspector/panel_edits.cpp", 145,
        {"Panel::edit_event(", "Panel::paint_edits(", "key->modifiers.alt", "EditAction::export_diff",
         "edits.swatch(", "edits.available(", "Historical snapshot"},
        {"request_capture", "iostream", "live_path", "set_app_theme", "set_percent("});
  const auto edits = check("examples/inspector/session_edits.cpp", 45,
      {"!editing_enabled", "controls_locked", "timeline.active()", "EditAction::export_diff", "std::cout", "edits_.publish("},
      {"live_path", "fstream", "request_capture", "set_resource_revision("});
  if (edits.find("EditAction::export_diff") > edits.find("std::cout")) return 2;
  check("examples/inspector/live_session.cpp", 100, {"edits_.bind(", "edits_.publish(", "std::move(observer)"});
  check("examples/inspector/live_progress.cpp", 120, {"LiveProgress::install(", "active_ = std::move("},
        {"ProgressEdits", "EditAction", "std::cout"});
  check("examples/inspector/preview_commands.cpp", 150, {"PreviewHost::"}, {"EditAction", "ProgressEdits", "export_diff"});
  check("tests/devtools/mcpp.toml", 60,
        {"lab_edits_probe", "native_edits.cpp", "panel_edits_test.cpp", "progress_edits_test.cpp"});
  check("tests/devtools/native_edits.cpp", 190,
        {"dispatch_keystroke(", "request_close()", "input=injected", "edits_probe::verify("},
        {"session.edit(", "sleep_for("});
  check("scripts/ci/check_preview_experiments.py", 75,
        {"lab_preview", "lab_inspection", "lab_inspector", "lab_progress_v2.dll", "cgpui_progress_next", "marker in data"},
        {"subprocess", "os.system", "write_bytes("});
  check("tests/ci/preview_experiments_fixture_test.py", 90,
        {"test_leaks(", "test_missing_positive_control(", "test_staged_but_not_linked("});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

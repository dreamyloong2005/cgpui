#include "scene_structure.hpp"

int main() try {
  using scene_guard::check;
  const std::string root = "tests/performance/static_theme/";
  check("mcpp.toml", {"\"tests/performance/static_theme\""});
  check(root + "mcpp.toml", {"sources=[\"scene.cpp\",\"trace.cpp\",\"reservation.cpp\"]", "[targets.lab_static_theme]",
        "main=\"native.cpp\"", "discover=[\"scene_test.cpp\",\"trace_test.cpp\",\"paint_storage_test.cpp\"]"},
        {"devtools", "component-lab"}, 45);
  for (auto path : {"examples/component_lab/mcpp.toml", "packages/ui/mcpp.toml",
                    "packages/renderer/mcpp.toml", "tests/performance/mcpp.toml"})
    check(path, {"[package]"}, {"static_theme", "static-theme"});
  check(root + "scene.hpp", {"classScenefinal:publiccgpui::View", "render_static(", "valid_frame("},
        {"operatornew(", "FrameObserver", "trace.hpp"}, 55);
  check(root + "scene.cpp", {"workbench_theme(", "SystemAppearanceMode::dark", "SystemAppearanceMode::light",
        "Scene::render_static(", "Scene::paint(", "Scene::valid_frame(", "check_reservation(", "list.fill_rect("},
        {"operatornew(", "FrameObserver", "request_render(", "src/ui/"}, 100);
  check(root + "trace.hpp", {"warmup=120", "samples=1200", "classTrace"}, {"operatornew("}, 65);
  check(root + "trace.cpp", {"RenderTreeKind::static_element_tree", "static_node_count!=1001",
        "observation->ui_timings", "r.submitted_draws", "same_device(", "theme.begin", "theme.frame", "theme.end"},
        {"operatornew(", "request_render(", "request_capture("}, 120);
  check(root + "native.cpp", {"operatornew(", "thread_local", "observer->set_ui_timing(true)",
        "scene.advance(", "frame.request_render(", "trace.append(", "trace.write(", "theme.reserve", "enable_reservation("},
        {"request_capture(", "last_frame_pixels(", "Sleep(", "src/ui/"}, 125);
  check(root + "reservation.hpp", {"enumclassReservation", "reserve_bytes", "check_reservation("},
        {"src/ui/", "internal.hpp"}, 25);
  check(root + "reservation.cpp", {"RuntimePaintReservation::configure(", "RuntimePaintReservation::capacity(",
        "list.commands().empty()", "capacity>=count", "capacity==0"}, {"operatornew(", "request_render("}, 30);
  check(root + "scene_test.cpp", {"TestApp", "NodeSource::static_node", "hit_test(", "cmd.solid_rect.color",
        "Reservation::baseline", "Reservation::reserved", "enable_reservation("},
        {"operatornew("}, 125);
  check(root + "trace_test.cpp", {"trace.append(", "trace.write(", "dynamic_element_tree"},
        {"operatornew("}, 115);
  check(root + "paint_storage_test.cpp", {"operatornew(", "thread_local", "scene->paint(",
        "sizeof(PaintCommand)", "retained.clear(", "replay(", "matches(", "PAINT_STORAGE"},
        {"src/ui/", "steady_clock", "request_render(", "request_capture("}, 125);
  check("scripts/dev/static_theme_samples.py", {"ORDER=", "_validate(", "first_frame_ns", "long_interval_ratio",
        "summarize(", "median_change_pct", "observed", "theme.reservebytes={reserve_bytes}"}, {"subprocess", "gpu_ns"}, 155);
  check("scripts/dev/measure_static_theme.py", {"host.admit(", "identity(probe)", "samples.ORDER",
        "exist_ok=False", "samples.summarize(", "timeout=240", "--observed", "files.check_saved(",
        "reservation.cpp", "reserve_bytes=reserve"}, {"shell=True"}, 145);
  check("scripts/dev/benchmark_evidence.py", {"object_pairs_hook=_unique", "allow_nan=False", "check_saved(",
        "completed_log(", "byte_identity(path,data)", "exit=0"}, {"subprocess", "host.sample("}, 75);
  check("scripts/dev/compare_static_theme.py", {"files.completed_log(", "driver.samples.parse(",
        "driver.samples.summarize(", "driver.release_commands(", "driver.host.admit(", "report.json",
        "--admission", "static_theme_admission.describe("},
        {"subprocess", "driver.record(", "host.sample("}, 100);
  check("scripts/dev/static_theme_admission.py", {"steady_rows(", "two_minus_one", "work_variation",
        "len(work)==1", "median("}, {"subprocess", "report.json", "host.sample(", "driver."}, 75);
  check("scripts/dev/static_theme_version_samples.py", {"launches(", "samples.ORDER", "samples.summarize(",
        "validate_run(", "samples.paired(", "admission.describe(", "matched_pairs", "pair_indices"},
        {"subprocess", "report.json", "host.sample(", "driver."}, 120);
  check("scripts/dev/static_theme_version_evidence.py", {"versions.launches(", "driver.release_commands(",
        "driver.host.admit(", "files.completed_log(", "driver.samples.parse(", "versions.summarize(",
        "check_builds(", "report.json", "reserve_bytes", "files.same(selected['baseline'],selected['candidate']"},
        {"subprocess", "host.sample(", "driver.run_process("}, 85);
  check("scripts/dev/measure_static_theme_versions.py", {"--verify", "evidence.verify(", "exist_ok=False",
        "evidence.check_builds(", "driver.run_process(", "versions.validate_run(", "files.check_saved(", "--reserve"},
        {"subprocess.run(", "shell=True"}, 90);
  check("scripts/dev/verify_benchmark_lease.py", {"--reserve", "cases(exe.name,reserve=reserve"}, {"shell=True"}, 95);
  check("scripts/dev/probe_refusals.py", {"lab_static_theme.exe", "(*args,'reserve')", "ifreserveelse"},
        {"subprocess", "ctypes", "os.system("}, 65);
  check("tests/ci/static_theme_reserve_fixture_test.py", {"reserve=True", "verify=True",
        "test_offline_rejects_rehashed_candidate_without_marker", "self.child.assert_not_called("},
        {"subprocess.run("}, 150);
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

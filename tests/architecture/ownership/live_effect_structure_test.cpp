#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
std::string read(const std::string& name) {
  std::ifstream stream(std::filesystem::path(CGPUI_SOURCE_ROOT) / name);
  if (!stream) throw std::runtime_error(name);
  return {std::istreambuf_iterator<char>(stream), {}};
}

void check(const std::string& name, int limit, std::initializer_list<const char*> required,
           std::initializer_list<const char*> forbidden = {}) {
  const auto text = read(name);
  if (std::ranges::count(text, '\n') + !text.ends_with('\n') > limit)
    throw std::runtime_error(name + " exceeds its module size limit");
  for (const auto* token : required)
    if (!text.contains(token)) throw std::runtime_error(name + " missing " + token);
  for (const auto* token : forbidden)
    if (text.contains(token)) throw std::runtime_error(name + " must not contain " + token);
}

void timeline() {
  check("examples/inspector/mcpp.toml", 40, {"timeline.cpp", "panel_timeline.cpp", "timeline_input.cpp", "smoke_input.cpp"});
  check("examples/inspector/timeline.hpp", 85, {"class Timeline", "capacity = 128", "std::variant<"},
        {"std::string", "shared_ptr", "CaptureTicket", "EffectHandle", "PaintList", "PlatformEvent"});
  check("examples/inspector/timeline.cpp", 110,
        {"Timeline::record(", "pop_back()", "renderer_frame", "saturated", "Timeline::scroll("},
        {"set_after_", "PaintList", "request_capture", "nodes[", "std::string", "PlatformEvent"});
  check("examples/inspector/timeline_input.hpp", 40, {"struct InputChange", "struct InputOwners", "observed_at"},
        {"std::string", "FrameSample", "PlatformEvent", "ViewInputState", "PaintList"});
  check("examples/inspector/timeline_input.cpp", 50, {"Timeline::observe_input(", "InputChange{", "previous.reset()"},
        {"pointer_position", "std::string", "PaintList", "request_capture", "PlatformEvent"});
  check("examples/inspector/smoke_input.cpp", 60, {"dispatch_pointer_button", "InputChange", "observed_at"},
        {"timeline.record(", "request_capture("});
  check("examples/inspector/panel_timeline.cpp", 155, {"Panel::paint_timeline(", "GPU time: N/A", "Input changed"},
        {"request_capture", "request_render", "set_after_", "observer->", "timeline.record"});
  check("examples/inspector/session.cpp", 100, {"exclude_window(", "timeline.record("});
  check("examples/inspector/live_session.cpp", 100, {"timeline.record(Reload", "timeline.close()"});
  check("tests/devtools/mcpp.toml", 60, {"timeline_test.cpp", "timeline_input_test.cpp"});
  check("tests/devtools/timeline_test.cpp", 160, {"is_trivially_copyable_v<Entry>", "scroll(", "record("});
  check("tests/devtools/shader_timeline.hpp", 65, {"trace_matches(", "Commit::rejected", "EventKind::keyboard_key"});
}

void native_probes() {
  check("tests/support/native_probe_surface.hpp", 42,
        {"system_of(", "native_surface()", "X11SurfaceHandle", "WaylandSurfaceHandle", "Win32SurfaceHandle",
         "MetalSurfaceHandle", "same_device(", "adapter_luid", "fallback_reason"},
        {"CGPUI_LINUX_BACKEND", "getenv(", "examples/", "src/"});
  check("tests/support/native_probe_frames.hpp", 35, {"class Frames", "finished_now(", "Result::pending"},
        {"#include", "CaptureTicket", "quit("});
  check("tests/ui-testing/mcpp.toml", 40,
        {"native_probe_test.cpp", "native_probe_loop.cpp", "native_probe_loop_macos.mm"});
  for (auto path : {"tests/ui-testing/native.cpp", "tests/ui-testing/capture.cpp", "tests/devtools/native_effect.cpp"})
    check(path, 170, {"native_probe_frames.hpp", "finished_now(", "native_probe_surface.hpp", "system_of(",
          "same_device(", ".passed()", "native_probe::configure_probe_loop(options)",
          "native_probe::stop_platform_probe("}, {"native_surface()", "getenv(", "application.quit("});
  check("tests/devtools/native_live.cpp", 210, {"native_probe_surface.hpp", "system_of(", "same_device(",
        "session.timeline.active()", "controls_locked = true", "baseline revision=", "other_frame=",
        "save(live_test::narrow)", "slider.bounds->size.width", "live_test::fixed : live_test::edited",
        "native_probe::configure_probe_loop(options)", "native_probe::stop_platform_probe("},
        {"native_surface()", "getenv("});
  check("tests/devtools/live_saves.hpp", 25, {"demo/slider", "fine-adjust", "demo/hint", "constexpr auto edited"},
        {"#include", "WindowRuntime", "std::filesystem"});
  check("scripts/dev/probe_progress.py", 145,
        {"scripts/dev/build.sh", "scripts/dev/build.ps1", "parse_build(", "select_artifacts(", "sha256(",
         "from progress_report import audit", "audit(", "TemporaryDirectory(", "CGPUI_LINUX_BACKEND", "--measure-live",
         "['--target', selected]", "args.system == 'cocoa'", "args.target not in backends", "requested_target"},
        {"shell=True", "print(result.stdout", "def checkpoints(", "time.sleep("});
  check("tests/ci/progress_report.py", 100,
        {"def audit(", "def checkpoints(", "REJECT", "physical='unverified'", "audit_timings("},
        {"subprocess", "os.environ", "CGPUI_LINUX_BACKEND", "def audit_timings("});
  check("tests/ci/progress_timings.py", 55, {"def audit_timings(", "trace=off", "other_frame=", "sorted("},
        {"subprocess", "os.environ", "time.sleep("});
  check("tests/ci/progress_timings_fixture_test.py", 90, {"audit_timings(", "assertRaises("});
  check("tests/ci/progress_report_fixture_test.py", 135, {"audit(", "capture 0 status=0", "assertRaises("});
  check("tests/ci/probe_progress_fixture_test.py", 145, {"probe.main(", "subprocess", "capture 0 status=0"});
  check("tests/ci/progress_metal_fixture_test.py", 85,
        {"probe.main(", "probe.audit(", "test_one_metal_package_for_both_effect_runs(", "physical"});
  check("scripts/dev/preview_effect.ps1", 70,
        {"$EffectTarget", "ToLowerInvariant()", "--target", "foreach ($backend in $backends)", "watch_effect.py"});
  check("tests/ci/progress_target_fixture_test.py", 90, {"probe.main(", "requested_target", "preview_effect.ps1"});
}

void package_targets() {
  check("scripts/dev/pack_effect.py", 85,
        {"--target", "single_target=ident", "effect_metal.compile_stage(", "check_spirv(", "check_dxil("},
        {"metal_stdlib", "import subprocess"});
  check("scripts/dev/effect_metal.py", 100,
        {"rectangle_metal.slang", "CGPUI_EFFECT_VERTEX", "shared.compile_one(", "validate_reflection(",
         "source_bytes(", "metal_stdlib", "MAX_STAGE + 1", "'params', 32, 128"},
        {"spirv-val", "DXC", "import subprocess", "newLibraryWithSource:"});
  check("scripts/dev/shader_package.py", 150,
        {"single_target", "magic != b'CGEF'", "first_tag", "checksum(data)", "package_sha256",
         "publish(output, meta, destination)"},
        {"rectangle_metal.slang", "metal_stdlib", ".replace(destination"});
  check("scripts/dev/shader_publication.py", 60,
        {"reservation.mkdir()", "meta.replace(receipt)", "output.replace(destination)",
         "previous.replace(receipt)", "reservation.rmdir()"},
        {"slangc", "subprocess", "rmtree("});
  check("tests/ci/shader_publication_fixture_test.py", 115,
        {"test_package_replace_failure_and_retry(", "test_windows_reader_holds_old_package(",
         "test_failed_rollback_preserves_recovery_and_blocks_next_writer("});
  check("tests/ci/effect_target_fixture_test.py", 155,
        {"test_compile_only_the_requested_backend(", "test_msl_transport_and_extra_bindings(",
         "test_reserved_transport_in_include_keeps_last_good(", "test_real_single_backend_compilers("});
}

void shader_probe() {
  check("tests/devtools/mcpp.toml", 60,
        {"targets.lab_shader_probe]", "native_shader.cpp", "targets.lab_effect_probe]", "native_effect.cpp",
         "native_probe_loop.cpp", "native_probe_loop_macos.mm", "targets.cgpui_devtools_probe_support]"});
  for (auto path : {"tests/devtools/native_effect.cpp", "tests/devtools/native_shader.cpp"})
    check(path, 200, {"native_probe_loop.hpp", "native_probe::configure_probe_loop(options)",
          "native_probe::stop_platform_probe(", "RendererBackend::metal", "\"cocoa\""},
          {"application.quit(", "NSApp", "getenv("});
  check("tests/devtools/native_effect.cpp", 170,
        {"effect_support().supported", "submitted_draws.effect_count", "pixel(ticket,", "captures == 2"});
  check("tests/devtools/shader_capture.hpp", 95,
        {"native_probe_surface.hpp", "native_probe::system_of", "native_probe::same_device",
         "pixel_rgba8(", "verify(", "paint_samples", "PaintOrigin::parameter"},
        {"native_surface()", "CGPUI_LINUX_BACKEND", "getenv(", "examples/", "src/"});
  check("tests/devtools/native_shader.cpp", 200,
        {"shader_capture.hpp", "system_of(", "request_capture(", "verify(", "test_context()", "software_adapter"},
        {"native_surface()", "pixel_rgba8(", "CGPUI_LINUX_BACKEND"});
  check("tests/ci/live_effect_report.py", 95,
        {"def audit(", "def diff_report(", "def write_png(", "physical=", "unverified", "intentional-mismatch",
         "'cocoa': ('metal',)", "requested_target"},
        {"subprocess", "EffectWatch", "os.environ"});
  check("tests/ci/live_effect_probe.py", 155,
        {"EffectWatch(", "from live_effect_report import diff_report", "diff_report(", "CGPUI_LINUX_BACKEND",
         "--system", "--measure", "--target", "watch.poll(", "watch.target", "cocoa", "metal"},
        {"def diff_report(", "def write_png(", "def audit(", "time.sleep("});
  check("scripts/dev/watch_effect.py", 155,
        {"class EffectWatch", "--target", "build_snapshot(", "target=self.target", "os.replace(",
         "SourceTracker()", "self._sources.snapshot"},
        {"shell=True", "def compile_stage(", "slangc", "def snapshot("});
  check("scripts/dev/effect_sources.py", 105,
        {"class SourceTracker", "limit + 1", "stream.read(requested)", "old[0] == data",
         "path.is_relative_to(self.root)", "self.remaining -= len(data)"},
        {"st_mtime", "read_bytes(", "subprocess", "offscreen_reader", "lru_cache"});
  check("tests/ci/effect_sources_fixture_test.py", 155,
        {"test_short_reads_and_overflow_sentinel(", "test_prior_success_never_skips_path_resolution(",
         "test_unchanged_includes_still_observe_same_stamp_edits(", "test_late_edit_of_reused_include_discards_result("});
  check("scripts/dev/preview_effect.py", 130,
        {"scripts/dev/build.sh", "parse_build(", "select_artifacts(", "live_effect_probe.py", "watch_effect.py",
         "CGPUI_LINUX_BACKEND", "CGPUI_RENDERER", "--target", "cocoa", "metal"},
        {"shell=True", "EffectWatch(", "def diff_report(", "print(result.stdout"});
  check("tests/ci/watch_effect_test.py", 130, {"EffectWatch(", "build_snapshot", "metal", "include.write_bytes("});
  check("tests/ci/live_effect_report_fixture_test.py", 130,
        {"audit(", "diff_report(", "assertRaises(", "requested_target", "unverified"});
  check("tests/ci/live_effect_metal_fixture_test.py", 130,
        {"preview.main(", "probe.main(", "cocoa", "--target", "assertRaises(", "patch.object(subprocess,"});
  check("tests/ci/preview_effect_fixture_test.py", 130, {"preview.main(", "subprocess", "assertRaises("});
  const auto workflow = read(".github/workflows/phase-g-windows-linux.yml");
  for (const auto* runner : {"runs-on: windows-latest", "runs-on: ubuntu-latest"}) {
    const auto job = workflow.find(runner);
    if (job == std::string::npos || workflow.find("*_fixture_test.py", job) >= workflow.find("runs-on:", job + 1))
      throw std::runtime_error("Discover live effect fixtures on both Windows and Linux");
  }
}
} // namespace

int main() try {
  const auto feed = read("src/devtools/reload/effect_feed.cpp");
  const auto header = read("include/cgpui/devtools/effect_feed.hpp");
  if (header.contains("jthread")) return 1;
  for (const char* name : {"WindowRuntime", "slangc", "WindowRuntimeRecord", "examples/", "prepare_effect("})
    if (feed.contains(name) || header.contains(name)) return 2;
  const auto live = read("examples/inspector/live_progress.cpp");
  if (!feed.contains("EffectProgram::load(") ||
      !read("scripts/dev/watch_effect.py").contains("build_snapshot(") ||
      !read("examples/inspector/prepare_progress.cpp").contains("prepare_effect(") ||
      !live.contains("view->set_effect(") || live.find("prepare_progress(") > live.find("view->set_effect("))
    return 3;
  for (auto name : {"src/renderer/dx12/dx12_effect.cpp", "src/renderer/vulkan/vulkan_custom_effects.cpp",
                    "src/renderer/renderer_selection_metadata.cpp"}) {
    const auto text = read(name);
    if (!text.contains("prepare_effect(") || text.contains("devtools/") || text.contains("slangc")) return 4;
  }
  if (!read("src/ui/observation/paint_trace.cpp").contains("FrameObserver::mark_paint(") ||
      read("src/ui/render_view.cpp").contains("PaintSample") ||
      !read("examples/inspector/panel_draws.cpp").contains("paint_samples") ||
      read("include/cgpui/ui/paint_sample.hpp").contains("EffectHandle")) return 5;
  check("include/cgpui/ui/paint_sample.hpp", 32, {"Rect local_bounds"}, {"PaintCommand ", "shared_ptr", "string_view"});
  check("src/ui/observation/paint_trace.cpp", 65, {"local_bounds(command)", "command.solid_rect.rect",
        "command.image.bounds", "command.text.bounds"}, {"preview.hpp", "paint_outline(", "draw_image("});
  check("examples/inspector/paint_outline.hpp", 20, {"void paint_outline("}, {"PaintCommand", "WindowRuntime"});
  check("examples/inspector/paint_outline.cpp", 70, {"compose(mapping, sample.metadata.transform)",
        "preview.outline(", "list.push_clip(", "list.push_metadata(", "sample.local_bounds"},
        {"latest(", "request_capture(", "FrameObserver", "WindowRuntime", "read_pixels("});
  check("examples/inspector/panel_draws.cpp", 80, {"paint_outline(list, preview_, draw)"}, {"transform_point("});
  check("examples/inspector/mcpp.toml", 40, {"paint_outline.cpp"});
  check("tests/devtools/mcpp.toml", 60, {"panel_paint_outline_test.cpp"});
  check("tests/devtools/panel_paint_outline_test.cpp", 110, {"run_layout_panel(", "key(117)", "Historical frame"});
  timeline();
  native_probes();
  package_targets();
  shader_probe();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

#include "scene_structure.hpp"

namespace {
using namespace scene_guard;

void probe() {
  const std::string dir = "tests/external_image/";
  check(dir + "mcpp.toml", {"[targets.lab_external_pressure]", "pressure_main.cpp", "pressure_cycle.cpp",
        "pressure_run.cpp", "queue_channel.cpp", "../scene3d/process_sample.cpp", "../scene3d/video_memory.cpp"},
        {"cgpui.scene3d", "cgpui.scene-pass"});
  check(dir + "pressure.hpp", {"structPressureSample", "boolpressure_cycle(", "boolpressure_run("},
        {"windows.h", "vulkan.h", "iostream"}, 35);
  check(dir + "queue_channel.hpp", {"structChannel", "weak_ptr<Gate>", "weak_ptr<Writer>", "attach("},
        {"pressure.hpp", "windows.h", "vulkan.h"}, 40);
  check(dir + "pressure_main.cpp", {"create_vulkan_renderer_with_producer(", "software_adapter",
        "pressure_run(", "retention_run(", "renderer->reset()", "pressure_memory(\"closed\","}, {"pressure_cycle("}, 65);
  check(dir + "mcpp.toml", {"pressure_retention.cpp", "../scene3d/heap_probe.cpp"});
  check(dir + "pressure_retention.cpp", {"batches=6", "heap.drained(", "pressure_run(*renderer,",
        "renderer.reset()", "heap.closed("}, {"malloc_trim", "idle_trim", "create_renderer("}, 48);
  check(dir + "pressure_cycle.cpp", {"scene.show(", "queue_submission_nanoseconds", "presentation_nanoseconds",
        "gate->writer->pending()", "channel->lease.expired()", "retired.expired()", "sample.host=elapsed("},
        {"request_pixel_capture(", "GetProcessMemoryInfo", "vkQueueSubmit(", "ID3D12"}, 100);
  check(dir + "pressure_run.cpp", {"witness(scene,mode,23)", "witness(scene,mode,197)", "i<=300",
        "i%25==0", "native_probe::same_device(", "print_process_sample(", "print_video_memory("},
        {"request_pixel_capture(", "GetProcessMemoryInfo", "vkQueueSubmit(", "ID3D12"}, 100);
  check(dir + "native.cpp", {}, {"pressure_cycle", "pressure_run", "pressure.hpp"});
  check("tests/renderer-dx12/mcpp.toml", {"[targets.dx12_queue_lifetime_probe]", "dx12_queue_lifetime_probe.cpp"});
  check("tests/renderer-dx12/dx12_queue_lifetime_probe.cpp", {"D3D12CreateDevice(", "CreateCommandQueue(",
        "GetProcessHandleCount(", "signal_and_confirm(", "device.Reset()", "after_2s"},
        {"cgpui/", "create_renderer(", "CreateWindow", "SwapChain"}, 135);
}

void analysis() {
  const std::string dev = "scripts/dev/";
  const Tokens offline{"subprocess", "os.system(", "ctypes", "read_text("};
  check(dev + "measure_external_pressure.py", {"identity(executable)", "identity(raw)", "timeout=180",
        "desktop()", "parse(", "summarize(runs)", "exist_ok=False"}, {"shell=True"}, 120);
  check(dev + "external_pressure_samples.py", {"watermarks.dxgi(", "sample(frame,scale=2)",
        "range(1,301)", "submit+present>frame", "stage='drained'", "polls=900"}, offline, 120);
  check(dev + "external_pressure_summary.py", {"_distribution(", "_ABBA", "len(rows)!=300",
        "16_667_000", "_watermarks(", "metric("}, offline, 120);
  check(dev + "check_dx12_queue_pressure.py", {"MODE_ABBA['queues']", "identity(raw)", "summarize(runs)",
        "record['max']-record['first']", "increase('local_usage_bytes')"}, {"subprocess", "os.system("}, 105);
  check(dev + "external_pressure_retention.py", {"range(1,7)", "retention.endbatches=6", "parse(",
        "scene_heap.sample(", "scene_watermarks.ranges(", "drained_delta=", "closed_delta=",
        "current['luid']isNone"}, {"subprocess", "os.system(", "ctypes"}, 120);
  check("tests/ci/external_pressure_retention_fixture_test.py", {"test_windows_drained_ends_and_closed(",
        "test_linux_heap_and_process_are_separate(", "test_wrong_luid_or_bad_late_batch("});
  check("tests/ci/dx12_queue_pressure_fixture_test.py", {"test_intermediate_peak_and_unavailable_memory(",
        "test_replay_requires_complete_unchanged_evidence("});
  check("tests/ci/external_pressure_samples_fixture_test.py", {"test_native_backing_scale(",
        "test_order_and_truncation(", "test_incomplete_or_corrupt_samples("});
  check("tests/ci/external_pressure_summary_fixture_test.py", {"test_mixed_devices_or_unbalanced_pairs_rejected(",
        "test_queue_reuse_pairs_are_ordered_and_isolated("});
  check("tests/ci/measure_external_pressure_fixture_test.py", {"test_order_and_evidence(",
        "test_failures_preserve_evidence_and_stop("});
  check("scripts/ci/check_offscreen_consumers.py", {"'--pressure'", "tests-external-image/lab_external_pressure",
        "consumers[PRESSURE_PROBE]=consumers[EXTERNAL_PROBE]", "check_consumer("});
  check("scripts/ci/offscreen_shader_inventory.py", {"defcheck_consumer(", "kind=='S4'",
        "S2-shared=", "stagenotinabsent"}, offline, 45);
  check("tests/ci/external_consumers_fixture_test.py", {"test_nine_consumers_and_no_embedded_pressure_shaders("});
}
} // namespace

int main() try {
  probe();
  analysis();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

#include "r3_structure.hpp"

namespace {
using namespace r3_structure;

void mac_only(const std::string& file, const std::string& table, const std::string& token) {
  const auto text = read(file);
  const auto start = text.find("[target.'cfg(os = \"macos\")'." + table + "]");
  const auto found = text.find(token);
  if (start == text.npos || found <= start || found >= text.find("\n[", start) || found != text.rfind(token))
    throw std::runtime_error(file + " must have exactly one macOS " + table + " entry for " + token);
}

void component(const std::string& name, const std::string& package, const std::string& api) {
  const auto base = "packages/media-" + package;
  const auto member = base + "/mcpp.toml";
  check("mcpp.toml", {"\"" + base + "\""});
  check(member, {"[targets.cgpui_media_" + name + "]", "cgpui.media =", "sources = []",
                 "cfg(not(os = \"macos\"))", "tools/mcpp/empty_library.cpp"},
        {"cgpui.media-", "cgpui.app", "cgpui.ui", "cgpui.renderer", "ldflags", "src/media/**"});
  const auto dir = "src/media/" + name + "/";
  if (name == "coreaudio_devices") {
    mac_only(member, "build", dir + "snapshot.cpp");
    mac_only(member, "build", dir + "watch.mm");
  } else mac_only(member, "build", dir + "*.cpp");
  mac_only(member, "runtime", "frameworks =");
  mac_only(member, "runtime", name == "audiofile" ? "\"AudioToolbox\"" : "\"CoreAudio\"");
  mac_only(member, "runtime", "\"CoreFoundation\"");
  if (name == "coreaudio") mac_only(member, "runtime", "\"AudioUnit\"");
  const auto leaf = "cgpui/media/" + name + ".hpp";
  read("include/" + leaf, 30);
  check("include/" + leaf, {api, name == "audiofile" ? "media/decoder.hpp" : "media/output.hpp"},
        {"internal.hpp", "src/", "return ", "framework", "CoreAudio/", "CoreFoundation/", "AudioUnit/",
         "AudioToolbox/", "media/session.hpp", "media/player.hpp", "cgpui/ui/", "cgpui/renderer/"});
  const auto target = "media_" + name + "_header_cleanliness";
  const auto test = "tests/header_cleanliness/" + target + ".cpp";
  read(test, 5);
  check(test, {"#include \"" + leaf + "\""});
  check("tests/header_cleanliness/mcpp.toml", {"\"" + target + ".cpp\""});
  check("scripts/ci/architecture-header-targets.txt", {target + "|" + test});
  for (const auto& entry : fs::directory_iterator(root / dir)) {
    const auto file = dir + entry.path().filename().string();
    read(file, entry.path().extension() == ".hpp" ? 90 : 165);
    check(file, {}, {"examples/", "tests/", "cgpui/ui/", "cgpui/renderer/", "media/session.hpp",
                     "media/player.hpp", "session_internal.hpp", "stream_internal.hpp", "AVFoundation/"});
    if (name != "coreaudio") check(file, {}, {"AudioOutputUnitStart(", "open_coreaudio("});
    if (name != "coreaudio_devices") check(file, {}, {"kAudioHardwarePropertyDevices", "PropertyListenerBlock"});
    if (name != "audiofile") check(file, {}, {"ExtAudioFile", "open_audiofile("});
  }
}

void adapters() {
  component("audiofile", "audiofile", "open_audiofile(");
  component("coreaudio", "coreaudio", "open_coreaudio_device(");
  component("coreaudio_devices", "coreaudio-devices", "watch_coreaudio_devices(");
  for (const std::string name : {"media", "media-player", "media-mjpeg", "media-avi", "app", "ui", "renderer"})
    check("packages/" + name + "/mcpp.toml", {}, {"media-coreaudio", "media-audiofile", "AudioUnit", "CoreAudio"});
  check("src/media/audiofile/audiofile_open.cpp", {"ExtAudioFileOpenURL", "MNT_LOCAL", "S_ISREG",
        "kAudioFilePropertyAudioDataByteCount", "kAudioFormatLinearPCM"}, {"Reader::next("});
  check("src/media/audiofile/audiofile_read.cpp", {"ExtAudioFileRead(", "ExtAudioFileSeek(",
        "ExtAudioFileTell(", "stop_requested()", "aligned_ = false"}, {"ExtAudioFileOpenURL"});
  check("src/media/coreaudio_devices/snapshot.cpp", {"kAudioDevicePropertyStreamConfiguration",
        "kAudioDevicePropertyDeviceUID", "kAudioDevicePropertyDeviceIsAlive", "output_device_limit"});
  check("src/media/coreaudio_devices/watch.mm", {"kAudioHardwarePropertyDevices",
        "kAudioHardwarePropertyDefaultOutputDevice", "AudioObjectAddPropertyListenerBlock(",
        "AudioObjectRemovePropertyListenerBlock(", "weak_ptr", "stop_requested()"}, {"select_output("});
  const std::string output = "src/media/coreaudio/";
  check(output + "selection.cpp", {"kAudioHardwarePropertyTranslateUIDToDevice", "kAudioDevicePropertyDeviceUID",
        "kAudioHardwarePropertyDefaultOutputDevice", "kAudioDevicePropertyDeviceIsAlive", "matches("});
  check(output + "unit.cpp", {"kAudioUnitSubType_HALOutput", "kAudioOutputUnitProperty_CurrentDevice",
        "kAudioUnitProperty_SetRenderCallback", "AudioComponentInstanceDispose(", "pcm_.render("},
        {"std::mutex", "std::vector", "sleep_for", "AudioObjectSetPropertyData("});
  check(output + "output.cpp", {"AudioOutputUnitStop(", "AudioUnitReset(", "pcm_.status()", "pcm_.reset()",
        "submitted && running_", "progress_.observe(", "progress_.stalled("});
  check(output + "progress.cpp", {"!status.queued", "status.played != played_", "std::chrono::seconds(3)"},
        {"AudioUnit/", "CoreAudio/", "Clock::now(", "render("});
  const auto pcm = read(output + "pcm.cpp");
  const auto render = pcm.substr(pcm.find("void Pcm::render("));
  for (const auto* forbidden : {"std::vector", "mutex", "resize(", "sleep", "submit(", "status(", "new ", "malloc("})
    if (render.contains(forbidden)) throw std::runtime_error("Non-realtime PCM render work");
  check(output + "pcm.cpp", {"memory_order_release", "memory_order_acquire", "is_always_lock_free",
        "output_block_bytes", "output_slots", "played_.store(cursor_"}, {"AudioUnit/", "CoreAudio/"});
}

void consumers() {
  for (const std::string path : {"examples/media/", "tests/media_player/", "examples/studio/"}) {
    mac_only(path + "mcpp.toml", "dependencies", "cgpui.media-coreaudio =");
    if (path == "examples/studio/") check(path + "mcpp.toml", {}, {"media-audiofile", "media-coreaudio-devices"});
    else {
      mac_only(path + "mcpp.toml", "dependencies", "cgpui.media-audiofile =");
      mac_only(path + "mcpp.toml", "dependencies", "cgpui.media-coreaudio-devices =");
    }
  }
  check("examples/media/main.cpp", {"TARGET_OS_OSX", "open_audiofile", "open_coreaudio", "coreaudio_devices",
        "open_coreaudio_device", "watch_coreaudio_devices", "--outputs"});
  check("examples/studio/playback_output.cpp", {"TARGET_OS_OSX", "open_avi_mjpeg", "open_coreaudio", "gain(0)"},
        {"open_audiofile", "coreaudio_devices", "open_coreaudio_device"});
  for (const std::string path : {"tests/media_player/", "tests/studio/"})
    mac_only(path + "mcpp.toml", "build", "../support/native_probe_loop_macos.mm");
  check("tests/studio/native.cpp", {"TARGET_OS_OSX", "CGPUI_TEST_AUDIO", "files.movie.clear()", "configure_loop("});
  check("tests/studio/probe_loop.hpp", {"native_probe::configure_probe_loop(", "native_probe::stop_platform_probe("});
  mac_only("tests/media/mcpp.toml", "dependencies", "cgpui.media-audiofile =");
  check("tests/media/mcpp.toml", {"\"audiofile_test.cpp\""}, {"media-coreaudio"});
  check("tests/media/audiofile_test.cpp", {"open_audiofile(", "sync.wav"}, {"open_coreaudio("});
  for (const std::string name : {"coreaudio", "coreaudio_devices", "coreaudio_session", "output_device",
                                 "output_rate", "output_watch", "output_reopen"}) {
    const auto file = name + "_test.cpp";
    check("tests/media_player/mcpp.toml", {"\"" + file + "\""});
    check("tests/media_player/" + file, {"TARGET_OS_OSX", "CGPUI_TEST_AUDIO", "coreaudio"}, {"src/media/"});
  }
  check("mcpp.toml", {"\"tests/media_render\""});
  check("tests/media_render/mcpp.toml", {"src/media/coreaudio/pcm.cpp", "pcm_render_test.cpp", "pcm_transfer_test.cpp",
        "src/media/coreaudio/progress.cpp", "pcm_timing_test.cpp"},
        {"media-coreaudio", "frameworks", "unit.cpp"});
  check("tests/media_render/pcm_timing_test.cpp", {"split.render(", "actual == expected", "progress.stalled("});
  check("tests/media_player/long_session.cpp", {"measured(open_coreaudio, pacing)", "CGPUI_TEST_AUDIO",
        "AVI/CoreAudio", "samples.p95() <= 40ms", "last.expired()"});
  check("tests/media_player/long_resources_macos.hpp", {"mach_task_self()", "phys_footprint", "resident_size_peak"});
  const std::string captions = "tests/media_player/";
  mac_only(captions + "mcpp.toml", "build", "caption_surface_macos.mm");
  check(captions + "native_captions.cpp", {"CaptionSurface::accepts(", "surface.observe(", "loop.configure(",
        "loop.failed", "20'000, limits", "open_coreaudio", "source=synthetic_still output=none",
        "if (probe.check_fullscreen) limits.max_capture_bytes = 128 * 1024 * 1024"}, {"application.quit("});
  check(captions + "probe_loop.hpp", {"ObservationLimits limits = {}", "cx.runtime, limits"}, {"max_capture_bytes ="});
  read(captions + "caption_surface.hpp", 75);
  read(captions + "caption_surface_macos.mm", 95);
  check(captions + "caption_surface.hpp", {"native_probe::same_device(", "software_adapter", "observe_window("},
        {"AppKit/", "NSNotification", "open_coreaudio"});
  check(captions + "caption_surface_macos.mm", {"NSWindowDidEnterFullScreenNotification",
        "NSWindowDidExitFullScreenNotification", "removeObserver:", "weak_ptr", "contentView", "transitions"},
        {"toggleFullScreen:", "request_display_state(", "open_coreaudio"});
  read(captions + "probe_fullscreen.hpp", 165);
  check(captions + "mcpp.toml", {"\"caption_transitions_test.cpp\""});
  check(captions + "caption_transitions_test.cpp", {"CaptionTransitions", "invalid.completed(", "invalid.request("});
  check(captions + "probe_fullscreen.hpp", {"surface.request(", "surface.settled(full)", "matches(pixels, original_pixels)",
        "caption_pixels(", "Step::restoring"}, {"AppKit/"});
  check(".github/workflows/phase-h-macos.yml", {"scripts/ci/media_macos.py --profile dev",
        "media_macos_fixture_test.py", "media_macho_fixture_test.py"});
  check("scripts/ci/media_macos.py", {"scripts/dev/test.sh", "tests/media_render", "tests/media_mjpeg",
        "coreaudio_devices", "verify_mjpeg(", "verify_probe("}, {"CGPUI_TEST_AUDIO=1", "lab_media_probe"});
  read("scripts/ci/check_media_macos.py", 110);
  read("scripts/ci/size_tools/macos_imports.py", 110);
  read("tests/ci/media_macho_fixture_test.py", 165);
  check("scripts/ci/check_media_macos.py", {"def inventory(", "direct-imports-only", "dependencies(path, data)",
        "example-studio/lab_studio", "example-media/lab_media", "hello-window/hello_window", "component-lab/lab_empty"},
        {"subprocess", "unpack_from("});
  check("scripts/ci/size_tools/macos_imports.py", {"require_macos_executable(", "DYSYMTAB", "__LINKEDIT", "ordinal"},
        {"subprocess", "lab_media", "lab_studio", "AudioUnit"});
}
} // namespace

int main() try {
  adapters();
  consumers();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

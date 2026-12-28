#pragma once

#include "r3_structure.hpp"

namespace r3_structure {

inline void device_boundaries() {
  check("include/cgpui/media/output.hpp", {"struct OutputDevice", "output_device_id_limit", "output_device_limit"},
        {"mmdeviceapi.h", "pulse/", "OpenOutput", "session.hpp"});
  for (const std::string name : {"xaudio", "pulse"}) {
    const auto leaf = "include/cgpui/media/" + name + ".hpp";
    read(leaf, 30);
    check(leaf, {"open_" + name + "_device(", " " + name + "_devices()", "watch_" + name + "_devices()"},
          {"mmdeviceapi.h", "pulse/", "session.hpp", "return "});
  }
  check("src/media/xaudio/devices.cpp", {"xaudio_devices()", "EnumAudioEndpoints(eRender", "output_device_limit",
        "PKEY_Device_FriendlyName"}, {"CreateMasteringVoice"});
  check("src/media/xaudio/selection.cpp", {"open_xaudio_device(", "GetDevice(", "GetDataFlow(", "device_id("},
        {"EnumAudioEndpoints", "open_xaudio("});
  check("src/media/xaudio/output.cpp", {"XAUDIO2_NO_VIRTUAL_AUDIO_CLIENT"}, {"EnumAudioEndpoints"});
  check("mcpp.toml", {"\"packages/media-pulse-devices\""});
  check("packages/media-pulse-devices/mcpp.toml", {"[targets.cgpui_media_pulse_devices]", "cgpui.media-pulse ="},
        {"src/media/pulse/*.cpp", "cgpui.media-player", "cgpui.ui", "cgpui.app", "-lpulse"});
  check("include/cgpui/media/pulse.hpp", {"cgpui.media-pulse-devices"});
  check("src/media/pulse/pulse_devices.cpp", {"pulse_devices()", "open_pulse_device(", "pa_context_get_sink_info_list",
        "output_device_limit", "noexcept", "load_common()"}, {"dlopen", "load_playback", "stream_connect_playback"});
  check("src/media/pulse/pulse_output.cpp", {"PA_STREAM_DONT_MOVE", "stream_get_device_name", "load_playback("});
  check("src/media/pulse/pulse_connection.cpp", {"PA_CONTEXT_NOAUTOSPAWN", "operation_cancel", "operation_unref"});
  check("src/media/session_output.cpp", {"MediaSession::select_output(", "switch_output(", "request.output"},
        {"xaudio_devices", "pulse_devices", "OutputPicker"});
  check("include/cgpui/media/output.hpp", {"class OutputWatch", "Result<bool> wait(", "std::stop_token"});
  check("src/media/xaudio/watch.cpp", {"IMMNotificationClient", "RegisterEndpointNotificationCallback",
        "UnregisterEndpointNotificationCallback", "WaitForMultipleObjects", "std::stop_callback"},
        {"EnumAudioEndpoints", "CreateMasteringVoice", "select_output("});
  check("src/media/pulse/pulse_watch.cpp", {"pa_context_subscribe", "pa_context_set_subscribe_callback",
        "PA_SUBSCRIPTION_MASK_SINK", "pa_mainloop_wakeup", "std::stop_callback", "load_common()"},
        {"load_playback", "pa_stream_", "dlopen", "select_output("});
  check("examples/media/main.cpp", {"--outputs", "::xaudio_devices", "::pulse_devices", "open_xaudio_device",
        "open_pulse_device", "watch_xaudio_devices", "watch_pulse_devices"}, {"EnumAudioEndpoints", "pa_context_"});
  check("examples/media/mcpp.toml", {"output_picker.cpp", "output_monitor.cpp"});
  read("examples/media/output_monitor.cpp", 135);
  read("examples/media/output_monitor.hpp", 60);
  check("examples/media/output_monitor.cpp", {"std::jthread", "create_async_io_hook(", "weak_from_this()",
        "subscribe(", "enumerate(", "request_render()"},
        {"schedule_timer(", "select_output(", "reopen_output(", "open_xaudio", "open_pulse"});
  read("examples/media/output_picker.cpp", 110);
  read("examples/media/output_picker.hpp", 45);
  check("examples/media/output_picker.cpp", {"select_output(", "Next audio output", "weak_from_this()"},
        {"open_xaudio", "open_pulse", "session.open("});
  check("examples/studio/playback.cpp", {}, {"xaudio_devices", "pulse_devices", "output_picker", "output_monitor"});
  check("tests/media_player/output_device_test.cpp", {"CGPUI_TEST_AUDIO", "open_pulse_device", "open_xaudio_device"});
  check("tests/media_player/output_picker_test.cpp", {"TestApp", "dispatch_keystroke", "dispatch_pointer_button",
        "AccessibilityActionRequested"});
  check("tests/media_player/output_watch_test.cpp", {"CGPUI_TEST_AUDIO", "interrupt(", "std::stop_source"});
  check("tests/media_player/output_refresh_test.cpp", {"TestApp", "run_until_parked(", "generation"});
  check("tests/media_player/mcpp.toml", {"[targets.lab_media_watch]", "main = \"virtual_watch.cpp\""});
  read("tests/media_player/virtual_watch.cpp", 140);
  check("tests/media_player/virtual_watch.cpp", {"CGPUI_TEST_PRIVATE_PULSE", "watch_pulse_devices(",
        "Stage::restored", "Stage::offline"}, {"pactl", "open_pulse("});
  check("tests/media_player/mcpp.toml", {"[targets.lab_media_picker]", "main = \"virtual_picker.cpp\""});
  read("tests/media_player/private_pulse.hpp", 45);
  read("tests/media_player/virtual_picker.cpp", 140);
  check("tests/media_player/virtual_picker.cpp", {"CGPUI_TEST_PRIVATE_PULSE", "watch_pulse_devices",
        "TestApp", "FrameObserver", "dispatch_keystroke", "output_lost"}, {"pactl", "select_output("});
  check("scripts/ci/media_routing.py", {"lab_media_watch", "media_watch.exercise(", "lab_media_picker",
        "media_watch.exercise_picker("});
  read("tests/ci/media_watch_fixture_test.py", 100);
  read("tests/ci/media_picker_fixture_test.py", 100);
  read("scripts/ci/media_watch.py", 75);
  check("scripts/ci/media_watch.py", {"unload-module", "load-module", "sink-inputs", "stop()"});
}

} // namespace r3_structure

#include "r3_structure.hpp"

int main() try {
  using namespace r3_structure;
  check("scripts/ci/architecture-header-targets.txt",
        {"media_suspend_structure_test|tests/architecture/ownership/media_suspend_structure_test.cpp"});
  check("include/cgpui/media/session.hpp", {"suspending, suspended", "bool suspend();", "bool resume();"},
        {"session_internal.hpp", "stream_internal.hpp", "bool suspend() {", "bool resume() {"});
  read("src/media/session_suspend.cpp", 85);
  check("src/media/session_suspend.cpp", {"MediaSession::suspend()", "MediaSession::resume()", "State::park(",
        "++s.request.output_epoch", "s.replace(lock,", "stream->audio.reset()", "stream->discard_buffers()",
        "request.generation == job.generation", "Phase::suspended", "job.retain_decoder"},
        {"open_mf(", "open_pulse(", "open_xaudio(", "open_coreaudio(", "open_range_", "sleep_for(", "join()"});
  check("src/media/session.cpp", {"!request.suspended", "s.request.suspended = s.request.retain_decoder = false"},
        {"MediaSession::suspend(", "MediaSession::resume("});
  check("src/media/session_worker.cpp", {"if (job.suspended)", "park(job, stream)", "if (opening) {",
        "opening = visible.phase == Phase::opening", "else if (!stream || stream->view.source != job.source)",
        "result = std::unexpected(Error::unavailable)"},
        {"MediaSession::suspend(", "MediaSession::resume(", "if (opening || !stream"});
  check("src/media/presentation.cpp", {"Phase::suspended) return false", "Phase::suspending) return true"});
  check("src/media/player/player.cpp", {"case Phase::suspended:", "case Phase::suspending:"});
  check("src/media/player/input.cpp", {"snapshot.phase == Phase::suspended", "snapshot.phase == Phase::suspending"});
  check("examples/media/scene.cpp", {"key->key_code == 'B'", "!cx.input_state().pointer_captured",
        "session.resume()", "session.suspend()"}, {"session_internal.hpp", "stream_internal.hpp"});
  check("tests/media/mcpp.toml", {"session_suspend_test.cpp"});
  check("tests/media_player/mcpp.toml", {"scene_suspend_test.cpp", "output_suspend_test.cpp"});
  read("tests/media_player/output_suspend_test.cpp", 165);
  check("tests/media_player/output_suspend_test.cpp", {"CGPUI_TEST_AUDIO", "launch.load(", "launch.output(",
        "device.reset()", "session.set_muted(true)", "session.set_volume(0)", "wait(Phase::suspended)",
        "frame.expired()", "session.resume()", "counters.released != 3", "os_sleep=untested"},
        {"session_output_fixture", "TestApp", "src/media/", "internal.hpp"});
  for (const std::string name : {"media/session_suspend", "media_player/scene_suspend", "media_range/range_session"}) {
    const auto path = "tests/" + name + "_test.cpp";
    read(path, 165);
    check(path, {"Phase::suspended"}, {"src/media/", "internal.hpp", "CGPUI_TEST_AUDIO", "SKIP:"});
  }
  check("tests/media/session_suspend_test.cpp", {"round_trip(", "lost_output(", "silent(", "supersede(",
        "buffering(", "opening(", "picture.expired()", "Phase::suspending", "p.decoders == 2 && p.attempts == 2",
        "action == Action::resume ? \"seek\""});
  check("tests/media_player/scene_suspend_test.cpp", {"settle(Phase::suspended)", "pictures() == 0",
        "!scene.ticking()", "dispatch_keystroke(", "probe.decoders == 1"});
  read("tests/media_range/session_wave.hpp", 45);
  check("tests/media_range/range_session_test.cpp", {"session_host.hpp", "session.suspend()", "session.resume()",
        "host.at_six == 2", "Interrupt::suspend_revoke", "Interrupt::suspend_play", "Interrupt::suspend_revoke_offline",
        "retired.stop_requested()", "host.reads == reads + 2", "!session.reopen_output()"});
  read("src/media/session_open.cpp", 50);
  check("src/media/session_open.cpp", {"MediaSession::open(", "MediaSession::open_at(", "State::start(",
        "++request.source", "replace(lock, target)", "target, false"},
        {"RangeGrant", "stream_internal.hpp", "open_range_", "open_http_", "decoder->seek(", "connect_output("});
  check("include/cgpui/media/session.hpp", {"bool open_at("}, {"RangeGrant", "HttpRangeGrant"});
  check("tests/media/mcpp.toml", {"session_open_at_test.cpp", "session_source_test.cpp"});
  read("tests/media/session_source_test.cpp", 135);
  check("tests/media/session_source_test.cpp", {"~Original()", "gate.entered.try_acquire_for(",
        "Command::seek", "Command::reopen", "Error::corrupt", "session.open_at(", "fresh.source != old.source"},
        {"src/media/", "internal.hpp", "CGPUI_TEST_AUDIO", "SKIP:"});
  check("tests/media/session_output_test.cpp", {"seek_refused(", "!replacement.attempts"});
  read("tests/media/session_open_at_test.cpp", 135);
  check("tests/media/session_open_at_test.cpp", {"start_paused(", "reject_and_retry(", "interrupt(",
        "s.open_at(", "s.suspend()", "s.resume()", "Error::seek", "s.reopen_output()"},
        {"src/media/", "internal.hpp", "CGPUI_TEST_AUDIO", "SKIP:"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

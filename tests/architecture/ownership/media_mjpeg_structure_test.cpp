#include "r3_structure.hpp"

namespace {
using namespace r3_structure;

void packages() {
  check("mcpp.toml", {"\"packages/media-mjpeg\"", "\"tests/media_mjpeg\""});
  check("packages/media-mjpeg/mcpp.toml",
        {"[targets.cgpui_media_mjpeg]", "cgpui.media-avi =", "cgpui.renderer =", "../../src/media/mjpeg/*.cpp"},
        {"src/media/avi/", "cgpui.ui", "cgpui.app", "cgpui.media-player", "stb", "ldflags"});
  for (const std::string name : {"media", "media-player", "media-avi", "media-win32", "media-xaudio",
                                 "media-sndfile", "media-pulse", "renderer", "app", "ui"})
    check("packages/" + name + "/mcpp.toml", {}, {"media-mjpeg", "media/mjpeg/"});
  check("tests/media/mcpp.toml", {}, {"media-mjpeg", "cgpui.renderer"});
  for (const std::string name : {"media", "studio"}) {
    const auto manifest = read("examples/" + name + "/mcpp.toml");
    const std::string adapter = "cgpui.media-mjpeg =";
    const auto first = manifest.find(adapter), last = manifest.rfind(adapter);
    const auto in_table = [&](const std::string& os, std::size_t at) {
      const auto start = manifest.find("[target.'cfg(os = \"" + os + "\")'.dependencies]");
      return start != manifest.npos && at > start && at < manifest.find("\n[", start);
    };
    if (first == last || manifest.find(adapter, first + 1) != last ||
        !((in_table("linux", first) && in_table("macos", last)) ||
          (in_table("macos", first) && in_table("linux", last))))
      throw std::runtime_error(name + ": require MJPEG only on Linux and macOS");
  }
  for (const auto* source : {"examples/media/main.cpp", "examples/studio/playback_output.cpp"})
    check(source, {"media/mjpeg.hpp", "open_avi_mjpeg", "open_mf"}, {"src/media/", "decode_image("});
  check("examples/studio/playback.cpp", {}, {"media/mjpeg.hpp", "open_avi_mjpeg"});
  check("examples/media/scene.cpp", {}, {"media/mjpeg.hpp", "open_avi_mjpeg"});
}

void boundary() {
  const std::string leaf = "include/cgpui/media/mjpeg.hpp";
  read(leaf, 20);
  check(leaf, {"media/decoder.hpp", "open_avi_mjpeg("},
        {"return ", "internal.hpp", "renderer/", "media/avi.hpp", "stb_", "media/player.hpp"});
  const std::string header = "media_mjpeg_header_cleanliness.cpp";
  check("tests/header_cleanliness/" + header, {"#include \"cgpui/media/mjpeg.hpp\""});
  check("tests/header_cleanliness/mcpp.toml", {header});
  check("scripts/ci/architecture-header-targets.txt", {"media_mjpeg_header_cleanliness|tests/header_cleanliness/" + header});
  check("src/media/avi_mjpeg_internal.hpp", {"DecodeJpeg", "open_file("}, {"renderer/", "reader_internal.hpp"});
  check("src/media/avi/local_file.cpp", {"open_file(path, stop, nullptr)"}, {"decode_image("});
  check("src/media/avi/open.cpp", {"Error::unsupported"}, {"open_file(", "decode_image("});
  check("src/media/avi/index.cpp", {"max_jpeg_bytes", "chunk.size > max_jpeg_bytes"}, {"decode_image("});
  check("src/media/avi/decode.cpp", {"Reader::jpeg(", "decode_jpeg_(", "Reader::dib("}, {"decode_image("});
  const std::string dir = "src/media/mjpeg/";
  for (const auto& item : fs::directory_iterator(root / dir)) {
    const auto path = dir + item.path().filename().string();
    read(path, item.path().extension() == ".hpp" ? 40 : 165);
    check(path, {}, {"stb_image.h", "STB_IMAGE_IMPLEMENTATION", "reader_internal.hpp", "../avi/",
                     "cgpui/ui/", "media/player.hpp", "media/session.hpp", "windows.h", "examples/"});
  }
  check(dir + "mjpeg.cpp", {"avi::open_file(", "mjpeg::single_picture(", "decode_image(", "stop_requested()"});
  check(dir + "jpeg_frame.cpp", {"single_picture(", "complete_scan("}, {"decode_image(", "cgpui/renderer/"});
  check(dir + "jpeg_scan.cpp", {"complete_scan(", "bits.finished()", "bits.block(", "stop_requested()"},
        {"decode_image(", "cgpui/renderer/"});
}

void fixtures() {
  check("mcpp.toml", {"\"tests/media_images\""});
  check("tests/media_images/mcpp.toml", {"cgpui.renderer =", "cgpui.media-mjpeg =", "mixed_decode_test.cpp"},
        {"media-http", "media-player", "cgpui.ui", "stb", "src/"});
  read("tests/assets/image_samples.hpp", 90);
  check("tests/assets/image_samples.hpp", {"png_bytes(", "animated_gif("}, {"stb_image", "cgpui/"});
  read("tests/media_images/mixed_decode_test.cpp", 100);
  check("tests/media_images/mixed_decode_test.cpp", {"open_avi_mjpeg(", "decode_image(", "decode_gif(",
        "photo.bitmap.pixels == frame.rgba", "decoder.seek(0us)", "ImageDecodeStatus::decode_failed"},
        {"stbi_", "src/", "internal.hpp", "SKIP:"});
  check("scripts/ci/media_range_smoke.py", {"'--images'", "verify_suite('media_images', log)"});
  check("scripts/ci/media_range_cases.py", {"CHECKS = CASES |", "'mixed_decode_test'"});
  const std::string suite = "tests/media_mjpeg/";
  check(suite + "mcpp.toml", {"cgpui.media-mjpeg =", "[test]", "discover"});
  for (const std::string name : {"mjpeg_test.cpp", "jpeg_packets_test.cpp", "mjpeg_sync_test.cpp", "mjpeg_session_test.cpp"}) {
    check(suite + "mcpp.toml", {"\"" + name + "\""});
    check(suite + name, {"int main(", "open_avi_mjpeg"}, {"src/media/", "internal.hpp"});
  }
  read("scripts/dev/media_tools/mjpeg.py", 165);
  read("tests/ci/media_mjpeg_fixture_test.py", 165);
  check("scripts/ci/media_offline.py", {"--mjpeg", "CGPUI_MJPEG_FIXTURE", "verify_mjpeg(run(*test, 'tests/media_mjpeg'))"});
  check("scripts/ci/size_tools/svg_elf_graph.py", {"cgpui_media-mjpeg", "jpeg_frame.o", "jpeg_scan.o", "mjpeg.o"});
}

void playback() {
  const std::string player = "tests/media_player/";
  check(player + "mcpp.toml", {"cgpui.media-mjpeg =", "\"mjpeg_probe_test.cpp\"",
        "cgpui.media-coreaudio =", "../support/native_probe_loop_macos.mm"});
  read("tests/media_mjpeg/sync_picture.hpp", 70);
  check("tests/media_mjpeg/sync_picture.hpp", {"vidsMJPG", "movi00dc", "picture("}, {"renderer/", "pulse.hpp"});
  check(player + "mcpp.toml", {"\"pulse_session_test.cpp\"", "\"coreaudio_session_test.cpp\""});
  for (const std::string suite : {"pulse_session_test.cpp", "coreaudio_session_test.cpp"}) {
    read(player + suite, 65);
    check(player + suite, {"sync_session.hpp", "CGPUI_TEST_AUDIO", "std::string_view(enabled) == \"1\"",
          "CGPUI_MEDIA_FIXTURE", "CGPUI_MJPEG_FIXTURE", "open_avi_mjpeg", "run.exercise(",
          "Track::sound", "Track::dib", "Track::mjpeg"}, {"MediaSession session(", "src/media/"});
  }
  check(player + "pulse_session_test.cpp", {"open_pulse", "Backend::pulse", "open_sndfile", "sync.flac"},
        {"open_coreaudio", "open_audiofile"});
  check(player + "coreaudio_session_test.cpp", {"TARGET_OS_OSX", "open_coreaudio", "Backend::coreaudio",
        "open_audiofile"}, {"open_pulse", "open_sndfile"});
  read(player + "sync_session.hpp", 165);
  check(player + "sync_session.hpp", {"SessionRun::exercise(", "mjpeg_sync::fixture(path)", "check_picture(track, p",
        "session.set_muted(true)", "session.set_volume(0)", "i <= 100", "p95 <= 40ms", "m.played == 288000",
        "CHECK(m.output_starvations.has_value())", "CHECK(!m.output_starvations.has_value())",
        "output_starvations=unavailable", "physical_sync=untested", "session.close()"},
        {"getenv(", "open_pulse", "open_coreaudio", "src/media/"});
  check(player + "sync_timecode.hpp", {"Track::dib", "Track::mjpeg", "mjpeg_sync::picture("});
  check(player + "probe_launch.hpp", {"CGPUI_TEST_AUDIO", "CGPUI_MJPEG_FIXTURE", "--mjpeg",
        "open_avi_mjpeg", "mjpeg_sync::fixture(file)", "open_coreaudio(", "RendererBackend::metal",
        "decoders == 1 && devices == 2"}, {"open_coreaudio_device(", "open_audiofile(", "<CoreAudio/"});
  read(player + "native.cpp", 165);
  check(player + "native.cpp", {"TARGET_OS_OSX", "window.observe(", "loop.configure(", "!loop.failed",
        "probe.window.verified() && launch.verified()"}, {"application.quit(", "open_coreaudio("});
  read(player + "probe_loop.hpp", 65);
  check(player + "probe_loop.hpp", {"native_probe::configure_probe_loop(", "native_probe::stop_platform_probe(",
        "failed = true", "timeout_ms = 30'000", "schedule_timer(timeout_ms", "if (stopped) return"},
        {"open_coreaudio(", "<AppKit/"});
  read(player + "probe_output.hpp", 155);
  check(player + "probe_output.hpp", {"MetalSurfaceHandle", "native_probe::same_device(", "\"cocoa\"",
        "cancel_window_close()", "after.cancelled_count", "native_probe::stop_platform_probe("},
        {"open_coreaudio(", "open_pulse(", "<AppKit/"});
  check(player + "probe_frames.hpp", {"mjpeg_pixels(", "128 * 80 * 4", "decoder=AVI/MJPG",
        "output=CoreAudio", "close_request=cancelled native_close=untested", "physical_sync=untested"});
  read(player + "probe_mjpeg.hpp", 60);
  check(player + "probe_mjpeg.hpp", {"mjpeg_pixels(", "frame != 25"}, {"cgpui/", "getenv", "CaptureTicket"});
  check(player + "mjpeg_probe_test.cpp", {"mjpeg_pixels(", "converted(", "check_picture("},
        {"getenv", "open_pulse", "src/media/"});
}
} // namespace

int main() try {
  packages();
  boundary();
  fixtures();
  playback();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

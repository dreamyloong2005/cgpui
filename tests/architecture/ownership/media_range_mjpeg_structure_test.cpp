#include "r3_structure.hpp"

namespace {
using namespace r3_structure;

void adapters() {
  check("mcpp.toml", {"\"packages/media-range-mjpeg\"", "\"packages/media-http-mjpeg\"",
                     "\"tests/media_range_mjpeg\"", "\"tests/media_http_mjpeg\""});
  for (const std::string name : {"packages/media", "packages/media-player", "packages/media-avi",
                                 "packages/media-mjpeg", "packages/media-byte-range", "packages/media-range",
                                 "packages/media-range-avi", "packages/media-http-range", "packages/media-http-avi",
                                 "packages/media-http-wave", "examples/media", "examples/studio"})
    check(name + "/mcpp.toml", {}, {"media-range-mjpeg", "media-http-mjpeg", "media/range_mjpeg/",
                                    "media/http_mjpeg/"});
  check("packages/media-range-mjpeg/mcpp.toml",
        {"[targets.cgpui_media_range_mjpeg]", "cgpui.media-range-avi =", "cgpui.media-mjpeg =",
         "../../src/media/range_mjpeg/open.cpp"},
        {"media-http", "media-player", "cgpui.renderer", "cgpui.app", "cgpui.ui", "ldflags", "*.cpp"});
  check("packages/media-http-mjpeg/mcpp.toml",
        {"[targets.cgpui_media_http_mjpeg]", "cgpui.media-http-range =", "cgpui.media-range-mjpeg =",
         "../../src/media/http_mjpeg/open_http_mjpeg.cpp"},
        {"media-http-avi", "media-player", "cgpui.renderer", "cgpui.app", "cgpui.ui", "ldflags", "*.cpp"});
  for (const std::string kind : {"range", "http"}) {
    const auto leaf = "cgpui/media/" + kind + "_mjpeg.hpp";
    const auto test = "media_" + kind + "_mjpeg_header_cleanliness";
    const auto path = "tests/header_cleanliness/" + test + ".cpp";
    read("include/" + leaf, 20);
    check("include/" + leaf, {"open_" + kind + "_mjpeg(",
          kind == "range" ? "media/byte_range.hpp" : "media/http_range.hpp"},
          {"return ", "internal.hpp", "renderer/", "filesystem", "media/mjpeg.hpp", "curl/", "windows.h"});
    check(path, {"#include \"" + leaf + "\""});
    check("tests/header_cleanliness/mcpp.toml", {"\"" + test + ".cpp\""});
    check("scripts/ci/architecture-header-targets.txt", {test + "|" + path});
  }
}

void delegation() {
  read("src/media/range_avi_internal.hpp", 25);
  read("src/media/mjpeg_internal.hpp", 25);
  check("src/media/range_avi_internal.hpp", {"RangeGrant grant", "avi::DecodeJpeg jpeg"},
        {"renderer/", "range_mjpeg", "http_", "source_internal.hpp", "return "});
  check("src/media/mjpeg_internal.hpp", {"decode_picture("}, {"renderer/", "RangeGrant", "return "});
  check("src/media/range_avi/open.cpp", {"range_avi::open(", "stop, nullptr", "avi::open_indexed("},
        {"mjpeg::decode_picture", "decode_image("});
  check("src/media/mjpeg/mjpeg.cpp", {"mjpeg::decode_picture(", "mjpeg::single_picture(", "decode_image("},
        {"RangeGrant", "range_avi", "http_"});
  read("src/media/range_mjpeg/open.cpp", 25);
  check("src/media/range_mjpeg/open.cpp", {"open_range_mjpeg(", "range_avi::open(", "mjpeg::decode_picture"},
        {"http_", "open_range_avi(", "reader_internal.hpp", "decode_image(", "fetch(", "grant.read("});
  read("src/media/http_mjpeg/open_http_mjpeg.cpp", 25);
  check("src/media/http_mjpeg/open_http_mjpeg.cpp",
        {"open_http_mjpeg(", "http_range::authorize(", "Content::avi", "open_range_mjpeg("},
        {"open_http_avi(", "Content::wave", "open_range_avi(", "curl", "WinHttp", "decode_image(", "get("});
}

void coverage() {
  check("scripts/ci/architecture-header-targets.txt",
        {"media_range_mjpeg_structure_test|tests/architecture/ownership/media_range_mjpeg_structure_test.cpp"});
  check("tests/media_range_mjpeg/mcpp.toml", {"cgpui.media-range-mjpeg =", "range_mjpeg_test.cpp",
        "range_mjpeg_sync_test.cpp"}, {"media-player", "media-http", "cgpui.renderer"});
  check("tests/media_http_mjpeg/mcpp.toml", {"cgpui.media-http-mjpeg =", "http_mjpeg_loopback_test.cpp"},
        {"media-player", "media-http-avi", "cgpui.renderer"});
  for (const std::string name : {"media_range_mjpeg/range_mjpeg", "media_range_mjpeg/range_mjpeg_sync",
                                 "media_http_mjpeg/http_mjpeg_loopback"}) {
    const auto path = "tests/" + name + "_test.cpp";
    read(path, 165);
    check(path, {}, {"src/media/", "internal.hpp", "CGPUI_TEST_AUDIO", "https://", "WinHttp", "curl_easy_"});
  }
  read("tests/media_range_mjpeg/clip.hpp", 75);
  check("tests/media_range_mjpeg/range_mjpeg_test.cpp", {"open_range_mjpeg(", "open_range_avi(",
        "Fault::stale", "Fault::stop", "Fault::revoke", "range_clip::clip()", "65536"}, {"SKIP:"});
  check("tests/media_range_mjpeg/range_mjpeg_sync_test.cpp", {"open_avi_mjpeg(", "open_range_mjpeg(",
        "mjpeg_sync::fixture(", "CGPUI_MJPEG_FIXTURE", "frame.rgba ==", "block.pcm ==", "i < 100"});
  check("tests/media_http_mjpeg/http_mjpeg_loopback_test.cpp", {"media_test::loopback_origin(base)",
        "open_http_mjpeg(", "mjpeg_sync::picture(", "request_stop()", "Error::corrupt", "Error::cancelled",
        "mjpeg_session::exercise("},
        {"SKIP:", "getenv("});
  read("tests/media_http_mjpeg/session.hpp", 100);
  check("tests/media_http_mjpeg/session.hpp", {"session.open_at(", "session.suspend()", "session.resume()",
        "picture.expired()", "retired.request_stop()", "p.error == Error::cancelled", "mjpeg_sync::picture(",
        "fake::factory(", "p.metrics.played == 1920"},
        {"src/media/", "internal.hpp", "CGPUI_TEST_AUDIO", "https://", "WinHttp", "curl_easy_", "SKIP:"});
  read("scripts/ci/media_range_cases.py", 55);
  check("scripts/ci/media_range_cases.py", {"MJPEG_CASES =", "media_range_mjpeg", "media_http_mjpeg",
        "http_mjpeg_loopback_test"}, {"subprocess", "import "});
  check("scripts/ci/media_range_smoke.py", {"'--mjpeg'", "CASES if args.mjpeg else BASE_CASES",
        "CGPUI_MJPEG_FIXTURE", "mjpeg=args.mjpeg"});
  check("scripts/ci/media_mjpeg_loopback.py", {"media_range_loopback", "write_mjpeg(", "REQUESTS",
        "content_type = 'video/x-msvideo'"}, {"0.0.0.0", "https://", "urlopen(", "shell=True"});
  check("tests/ci/media_http_isolation_fixture_test.py", {"range_mjpeg/open", "http_mjpeg/open_http_mjpeg"});
}
} // namespace

int main() try {
  adapters();
  delegation();
  coverage();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

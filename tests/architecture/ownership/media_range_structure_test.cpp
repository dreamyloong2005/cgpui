#include "r3_structure.hpp"

int main() try {
  using namespace r3_structure;
  check("mcpp.toml", {"\"packages/media-range\"", "\"tests/media_range\"", "\"packages/media-byte-range\""});
  check("packages/media-byte-range/mcpp.toml", {"[targets.cgpui_media_byte_range]", "cgpui.media =",
        "../../src/media/byte_range/*.cpp"}, {"cgpui.media-", "cgpui.app", "cgpui.renderer", "cgpui.ui",
        "cgpui.maps", "ldflags", "frameworks", "runtime", "tests/"});
  check("packages/media-range/mcpp.toml", {"[targets.cgpui_media_range]", "cgpui.media =", "cgpui.media-byte-range =",
        "../../src/media/range_wave/*.cpp"}, {"media-avi", "media-http", "cgpui.app", "cgpui.renderer", "cgpui.ui",
        "cgpui.maps", "ldflags", "frameworks", "runtime", "tests/"});
  for (const auto* name : {"packages/media", "packages/media-player", "packages/media-avi", "packages/media-mjpeg",
                           "packages/app", "examples/studio", "examples/media"})
    check(std::string(name) + "/mcpp.toml", {}, {"media-range", "media-byte-range", "media/range_wave/"});

  read("include/cgpui/media/range_wave.hpp", 50);
  read("include/cgpui/media/byte_range.hpp", 50);
  check("include/cgpui/media/byte_range.hpp", {"media/decoder.hpp", "authorized = false", "ReadRange",
        "std::stop_token revoked"}, {"return ", "internal.hpp", "media/session.hpp", "open_range_",
        "filesystem", "cgpui/ui/", "cgpui/maps/", "cgpui/renderer/"});
  check("include/cgpui/media/range_wave.hpp", {"media/byte_range.hpp", "open_range_wave("},
        {"return ", "internal.hpp", "media/session.hpp", "struct RangeGrant",
        "filesystem", "cgpui/ui/", "cgpui/maps/", "cgpui/renderer/"});
  check("tests/header_cleanliness/media_range_wave_header_cleanliness.cpp",
        {"#include \"cgpui/media/range_wave.hpp\""});
  check("tests/header_cleanliness/media_byte_range_header_cleanliness.cpp",
        {"#include \"cgpui/media/byte_range.hpp\""});
  check("tests/header_cleanliness/mcpp.toml", {"\"media_range_wave_header_cleanliness.cpp\"",
        "\"media_byte_range_header_cleanliness.cpp\""});
  check("scripts/ci/architecture-header-targets.txt",
        {"media_range_wave_header_cleanliness|tests/header_cleanliness/media_range_wave_header_cleanliness.cpp",
         "media_byte_range_header_cleanliness|tests/header_cleanliness/media_byte_range_header_cleanliness.cpp",
         "media_range_structure_test|tests/architecture/ownership/media_range_structure_test.cpp"});

  const std::string wave = "src/media/range_wave/";
  for (const auto& item : fs::directory_iterator(root / wave)) {
    const auto path = wave + item.path().filename().string();
    read(path, path.ends_with(".hpp") ? 80 : 130);
    check(path, {}, {"fstream", "filesystem", "curl", "WinHttp", "cgpui/maps/", "cgpui/ui/", "media/session.hpp",
                     "media/player.hpp", "cgpui/renderer/", "examples/", "tests/"});
  }
  check(wave + "reader_internal.hpp", {"class Reader final : public Decoder", "../byte_range_internal.hpp"});
  read("src/media/byte_range_internal.hpp", 30);
  read("src/media/byte_range/fetch.cpp", 100);
  check("src/media/byte_range_internal.hpp", {"window_bytes = 64 * 1024", "validate(", "fetch("});
  check("src/media/byte_range/fetch.cpp", {"!grant.authorized", "!strong(grant.etag)", "std::stop_callback",
        "grant.revoked", "reply->status != 206", "!reply->identity_encoding", "reply->etag != grant.etag",
        "reply->written != destination.size()"}, {"fstream", "filesystem", "curl", "WinHttp", "cgpui/maps/",
        "cgpui/ui/", "cgpui/renderer/", "range_wave", "range_avi"});
  check(wave + "open.cpp", {"byte_range::validate(", "byte_range::fetch(", "canonical(header)", "open_range_wave("},
        {"grant.read(", "Reader::next("});
  check(wave + "reader.cpp", {"Reader::refill(", "Reader::next(", "Reader::seek(", "grant_.revoked",
        "fetch(grant_,"}, {"grant_.read(", "reply->", "open_range_wave("});
  check("tests/media_range/mcpp.toml", {"cgpui.media-range =", "range_protocol_test.cpp", "range_wave_test.cpp",
        "range_session_test.cpp"}, {"renderer", "media-player", "media-win32", "media-coreaudio", "media-pulse"});
  for (const std::string name : {"protocol", "wave"}) {
    const auto path = "tests/media_range/range_" + name + "_test.cpp";
    read(path, 165);
    check(path, {"open_range_wave(", "RangeReply"}, {"src/media/", "https://", "http://", "SKIP:"});
  }
  read("tests/media_range/session_host.hpp", 80);
  check("tests/media_range/session_host.hpp", {"open_range_wave(", "RangeReply", "session_wave.hpp",
        "std::stop_callback", "std::binary_semaphore"}, {"src/media/", "https://", "http://", "SKIP:"});
  check("tests/media_range/range_session_test.cpp", {"session_host.hpp", "reapprove(", "session.open_at("},
        {"src/media/", "https://", "http://", "SKIP:"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

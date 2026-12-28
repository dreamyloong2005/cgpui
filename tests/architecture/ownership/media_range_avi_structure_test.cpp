#include "r3_structure.hpp"

int main() try {
  using namespace r3_structure;
  check("mcpp.toml", {"\"packages/media-range-avi\"", "\"tests/media_range_avi\""});
  check("packages/media-range-avi/mcpp.toml", {"[targets.cgpui_media_range_avi]", "cgpui.media =",
        "cgpui.media-byte-range =", "cgpui.media-avi =", "../../src/media/range_avi/*.cpp"},
        {"cgpui.media-range =", "media-http", "media-mjpeg", "media-player", "cgpui.renderer", "cgpui.app",
         "cgpui.maps", "cgpui.ui", "runtime", "frameworks", "ldflags", "tests/"});
  for (const std::string name : {"packages/media", "packages/media-avi", "packages/media-mjpeg",
                                 "packages/media-player", "packages/media-range", "packages/media-byte-range",
                                 "packages/media-http-wave", "examples/media", "examples/studio"})
    check(name + "/mcpp.toml", {}, {"media-range-avi", "media/range_avi/"});
  read("include/cgpui/media/range_avi.hpp", 25);
  check("include/cgpui/media/range_avi.hpp", {"media/byte_range.hpp", "open_range_avi(RangeGrant"},
        {"return ", "internal.hpp", "media/avi.hpp", "media/range_wave.hpp", "filesystem", "renderer/"});
  check("tests/header_cleanliness/media_range_avi_header_cleanliness.cpp",
        {"#include \"cgpui/media/range_avi.hpp\""});
  check("tests/header_cleanliness/mcpp.toml", {"\"media_range_avi_header_cleanliness.cpp\""});
  check("scripts/ci/architecture-header-targets.txt",
        {"media_range_avi_structure_test|tests/architecture/ownership/media_range_avi_structure_test.cpp",
         "media_range_avi_header_cleanliness|tests/header_cleanliness/media_range_avi_header_cleanliness.cpp"});

  read("src/media/avi_source_internal.hpp", 40);
  check("src/media/avi_source_internal.hpp", {"struct IndexedSource", "Result<Record> record(", "open_indexed("},
        {"media/byte_range.hpp", "ReadRange", "RangeGrant", "renderer/", "range_avi/"});
  for (const auto& item : fs::directory_iterator(root / "src/media/avi"))
    check("src/media/avi/" + item.path().filename().string(), {},
          {"media/range_avi.hpp", "byte_range", "ReadRange", "RangeGrant", "WinHttp", "curl_easy_"});
  check("src/media/avi/riff.cpp", {"File::packet(", "if (!source_) return next(", "source_->record(",
        "File::verify(", "actual->id != id", "actual->size != size", "source_->revoked.stop_requested()"});
  check("src/media/avi/riff_internal.hpp", {"struct LocalSource", "LocalSource* local_ = nullptr"},
        {"fstream", "std::filebuf", "std::ios", "seekg(", "unique_ptr<LocalSource>"});
  check("src/media/avi/local_file.cpp", {"class LocalReader final : public Reader, private LocalSource",
        "std::filebuf buffer_", "std::make_unique<LocalReader>()", "local_ = &input", "cursor_ = -1;"},
        {"open_indexed(", "source_->record(", "open_range_", "std::make_unique<LocalFile>"});
  check("src/media/avi/index.cpp", {"file.packet(", "add(index, info", "index_movie("});
  check("src/media/avi/open.cpp", {"open_indexed(", "Reader::initialize(", "info_.video.stream != 0"});
  check("src/media/avi/reader_internal.hpp", {"bool pcm_continuation_ = false;", "Reader(const Reader&) = delete;"},
        {"std::filebuf", "std::ifstream"});
  check("src/media/avi/decode.cpp", {"file_.cancelled(stop)", "file_.verify(packet.offset - 8",
        "pcm_continuation_ = false;", "std::exchange(pcm_continuation_, false)", "pcm_continuation_ = true;",
        "file_.verify(picture.header", "bytes_in_packet"}, {"RangeReply", "grant.read("});

  for (const auto& item : fs::directory_iterator(root / "src/media/range_avi")) {
    const auto path = "src/media/range_avi/" + item.path().filename().string();
    read(path, path.ends_with(".hpp") ? 90 : 165);
    check(path, {}, {"fstream", "filesystem", "curl", "WinHttp", "media/session.hpp", "cgpui/maps/",
                     "cgpui/ui/", "cgpui/renderer/", "../avi/", "media/range_wave.hpp", "grant_.read(",
                     "grant.read(", "Reader::", "examples/", "tests/"});
  }
  check("src/media/range_avi/source_internal.hpp", {"public avi::IndexedSource", "../byte_range_internal.hpp"});
  check("src/media/range_avi/open.cpp", {"byte_range::validate(", "source->prepare(", "avi::open_indexed("});
  check("src/media/range_avi/index.cpp", {"Source::prepare(", "Source::record(", "byte_range::window_bytes",
        "\"hdrl\"", "\"movi\"", "\"idx1\"", "offset != header", "next > table_", "entry_ + 16 == bytes"});
  check("src/media/range_avi/window.cpp", {"Source::fill(", "Source::read(", "begin_ = end_ = 0",
        "byte_range::window_bytes", "byte_range::fetch(", "revoked.stop_requested("});

  check("tests/media_range_avi/mcpp.toml", {"cgpui.media-range-avi =", "range_avi_test.cpp",
        "range_avi_index_test.cpp", "range_avi_sync_test.cpp"}, {"renderer", "media-player", "media-http", "media-mjpeg"});
  for (const std::string name : {"range_avi_test.cpp", "range_avi_index_test.cpp", "range_avi_sync_test.cpp"}) {
    const auto path = "tests/media_range_avi/" + name;
    read(path, 165);
    check(path, {"open_range_avi(", "RangeReply", "65536"}, {"src/media/", "internal.hpp", "https://", "http://"});
  }
  read("tests/media_range_avi/clip.hpp", 90);
  read("tests/media_range_avi/long_pcm.hpp", 90);
  check("tests/media_range_avi/long_pcm.hpp", {"RangeGrant grant(", "transferred += dst.size()", "65536"},
        {"internal.hpp", "src/media/", "https://", "http://"});
  check("tests/media_range_avi/range_avi_index_test.cpp", {"!long_pcm()", "source.reads == 3",
        "source.transferred == source.table - source.movie", "source.revoke.request_stop()", "source.stale = true"},
        {"SKIP:"});
  check("tests/media_range_avi/range_avi_test.cpp", {"Fault::stale", "Fault::stop", "Fault::revoke",
        "host.earliest == host.index", "Error::corrupt"}, {"SKIP:"});
  check("tests/media_range_avi/range_avi_sync_test.cpp", {"CGPUI_MEDIA_FIXTURE", "open_avi(path)",
        "frame.rgba == v->rgba", "block.pcm == a->pcm", "video == 150 && audio == 150", "i < 100"});
  read("scripts/ci/media_range_smoke.py", 165);
  read("tests/ci/media_range_smoke_fixture_test.py", 165);
  check("scripts/ci/media_range_smoke.py", {"scripts/dev/test.ps1", "scripts/dev/test.sh", "MCPP_COMPILE_COMMANDS",
        "CGPUI_MEDIA_FIXTURE", "scripts/dev/media_fixture.py", "verify_suite(", "select_binary(", "SKIP:",
        "if args.loopback and suite in LOOPBACK", "from media_range_cases import", "check_returncode(",
        "len(cases) == 1 and running", "Running bin/{name}", "lines[index - 1]", "lines[index + 1]"},
        {"https://", "urlopen(", "shell=True", "glob("});
  check("scripts/ci/media_range_cases.py", {"BASE_CASES =", "media_http_avi", "media_range_avi", "LOOPBACK ="});
  check("tests/ci/media_range_smoke_fixture_test.py",
        {"test_single_executable_streams_before_result(", "test_markers_are_bound_to_programs_not_just_present("});
  check(".github/workflows/phase-g-windows-linux.yml", {"media_*_loopback_test.py",
        "scripts/ci/media_range_smoke.py --profile dev --loopback",
        "scripts/ci/media_range_smoke.py --profile dev-lines --loopback", "github.event_name == 'workflow_dispatch'"});
  check(".github/workflows/phase-h-macos.yml", {"media_*_loopback_test.py", "media_range_smoke_fixture_test.py",
        "scripts/ci/media_range_smoke.py --profile dev --loopback", "github.event_name == 'workflow_dispatch'"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

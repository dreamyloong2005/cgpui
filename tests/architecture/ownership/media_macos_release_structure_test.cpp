#include "r3_structure.hpp"

int main() try {
  using namespace r3_structure;
  check(".github/workflows/phase-h-macos.yml", {"macos-media-release:", "github.event_name == 'workflow_dispatch'",
        "media_macos_release.py", "media_darwin_edges_test.py", "media_macos_release_test.py"});
  check("scripts/ci/architecture-header-targets.txt",
        {"media_macos_release_structure_test|tests/architecture/ownership/media_macos_release_structure_test.cpp"});
  read("scripts/ci/media_macos_release.py", 95);
  check("scripts/ci/media_macos_release.py", {"darwin_build.release(", "darwin_build.inspect(",
        "ownership=ownership", "inventory=inventory", "explicit-inputs-and-direct-imports"},
        {"subprocess.run(", "os.system(", "CGPUI_TEST_AUDIO"});
  const std::string tools = "scripts/ci/size_tools/";
  read(tools + "darwin_build.py", 85);
  check(tools + "darwin_build.py", {"scripts/dev/build.sh", "MCPP_COMPILE_COMMANDS", "select_artifacts(",
        "parse_build(", "collect(", "ownership(", "inventory("},
        {"shell=True", "os.system(", "print(result.stdout", "CGPUI_TEST_AUDIO", "lab_media", "lab_studio"});
  read(tools + "darwin_edges.py", 155);
  read(tools + "darwin_inputs.py", 110);
  read(tools + "media_darwin.py", 90);
  check(tools + "darwin_edges.py", {"def link_edges(", "$in_newline", "rspfile_content", "unit_ldflags"},
        {"subprocess", "lab_media", "lab_studio", "AudioToolbox"});
  check(tools + "darwin_inputs.py", {"link_edges(", "require_macos_object(", "row['arguments']", "row['output']",
        "build.ninja", ".ninja_log", "database_sha256"}, {"subprocess", "lab_media", "lab_studio"});
  check(tools + "media_darwin.py", {"def ownership(", "media-mjpeg", "media-coreaudio", "media-coreaudio-devices",
        "media-audiofile", "expected.pop(", "examples/studio/main.cpp", "examples/media/main.cpp"},
        {"subprocess", "build.ninja", "rspfile", "unpack_from("});
  read("tests/ci/media_darwin_edges_test.py", 135);
  read("tests/ci/media_macos_release_test.py", 165);
  check("tests/ci/media_macos_release_test.py", {"gate.inspect_build(", "test_missing_and_leaked_inputs(",
        "test_wrong_build_or_evidence(", "test_complete_four_consumer_report("});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

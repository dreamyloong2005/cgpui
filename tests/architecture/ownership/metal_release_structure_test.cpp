#include "r3_structure.hpp"

int main() try {
  using namespace r3_structure;
  check("scripts/ci/architecture-header-targets.txt",
        {"metal_release_structure_test|tests/architecture/ownership/metal_release_structure_test.cpp"});
  check(".github/workflows/phase-h-macos.yml", {"metal_release_fixture_test.py", "metal_build_fixture_test.py"});
  read("scripts/ci/metal_release.py", 90);
  check("scripts/ci/metal_release.py", {"darwin_build.release(", "darwin_build.inspect(", "payloads.programs(",
        "payloads.main(", "--external", "packages() != before", "explicit-inputs-and-metal-payloads"},
        {"subprocess.run(", "build.ninja", "rspfile", "unpack_from("});
  check("scripts/ci/check_metal_consumers.py", {"def programs(", "check_consumer("},
        {"darwin_build", "subprocess", "build.ninja"});
  const std::string tools = "scripts/ci/size_tools/";
  read(tools + "metal_darwin.py", 110);
  check(tools + "metal_darwin.py", {"from check_scene_consumers import PACKAGES", "WITH_GRAPH",
        "NATIVE_PROBE: ('native-pass', 'native-metal')", "METAL_EXTERNAL_PROBE: ('native-pass', 'external-metal')",
        "provider_metal.mm", "queue_metal.mm", "probe_metal.mm", "required.pop(", "metal_pass_plan.cpp",
        "metal_external_batch.cpp", "renderer-metal", "FOREIGN"},
        {"subprocess", "build.ninja", "lab_media", "lab_studio", "rspfile"});
  for (const auto* helper : {"darwin_build.py", "darwin_edges.py", "darwin_inputs.py"})
    check(tools + helper, {}, {"check_metal_consumers", "METAL_EXTERNAL_PROBE", "native-pass", "lab_native_probe"});
  read("tests/ci/metal_release_fixture_test.py", 165);
  read("tests/ci/metal_build_fixture_test.py", 140);
  check("tests/ci/metal_release_fixture_test.py", {"test_all_eight_consumers_with_and_without_initializer(",
        "test_swapped_compilation_records_preserve_source_set_but_not_ownership(",
        "test_s6_adapters_and_probe_sources_are_not_interchangeable("});
  check("tests/ci/metal_build_fixture_test.py", {"test_eight_programs_and_seven_packages(",
        "test_missing_link_even_with_expected_msl_and_compiled_object(",
        "test_embedded_callback_in_external_probe_even_with_valid_inputs("});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

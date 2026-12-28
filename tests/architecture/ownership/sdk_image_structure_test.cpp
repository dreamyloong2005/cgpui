#include "inspector_structure.hpp"

int main() try {
  using inspector_guard::check;
  check("scripts/ci/phase_g_image_codec.py", 60,
        {"def codec_layout(", "cfg_matches(", "cgpui_image_codec"}, {"glob(", "import subprocess"});
  check("scripts/ci/windows-package.ps1", 190,
        {"phase_g_image_codec.py", "cgpui_image_codec.lib", "windows-image-consumer.ps1", "-PhaseG"});
  check("scripts/ci/linux-package.sh", 190,
        {"phase_g_image_codec.py", "libcgpui_image_codec.a", "sdk_image_consumer.py", "--phase-g"});
  check("scripts/ci/windows-image-consumer.ps1", 25, {"sdk_image_consumer.py", "--phase-g"});
  check("scripts/ci/windows-sdk-package.ps1", 140, {"windows-image-consumer.ps1"}, {"-PhaseG"});
  check("scripts/ci/linux-sdk-package.sh", 80, {"sdk_image_consumer.py"}, {"--phase-g"});
  check("scripts/ci/macos-sdk-consumer.py", 120, {"sdk_image_consumer.verify(", "check_binary=check_binary"});
  check("scripts/ci/sdk_image_contract.py", 95,
        {"def check_order(", "def check_package(", "def check_members(", "archive_members(", "gif_only"},
        {"import subprocess", "sdk-package", "check_clean("});
  check("scripts/ci/sdk_image_symbols.py", 100,
        {"/linkermember:1", "--defined-only", "stbi_load_gif_from_memory", "detect_encoded_image_format",
         "def check_symbols(", "found[name].append("}, {"shell=True", "import sdk_image_consumer"});
  check("scripts/ci/sdk_image_consumer.py", 120,
        {"stage_sample(", "codec_layout(", "check_package(", "check_symbols(", "check_members(", "audit_orders(",
         "checked_cases(", "codemodel-v2", "--no-tests=error"},
        {"shell=True", "finalize(", "check_clean(", "write_cmake(", "copytree("});
  check("tests/ci/sdk_images/CMakeLists.txt", 40,
        {"NO_DEFAULT_PATH", "cgpui::cgpui", "PHASE_G_LIBRARIES", "image gif gif_only", "add_test("},
        {"add_subdirectory(", "find_library(", "media_mjpeg", "src/"});
  check("tests/ci/sdk_images/gif_only_decode_test.cpp", 30,
        {"decode_gif(", "duration_ms", "pixels"}, {"decode_image(", "../", "assert(", "stb_image.h"});
  check("tests/ci/sdk_image_contract_fixture_test.py", 150,
        {"check_package(", "audit_orders(", "check_members(", "stage_sample("});
  check("tests/ci/sdk_image_symbols_fixture_test.py", 130, {"test_missing_moved_and_duplicate_definitions"});
  check("tests/ci/phase_g_image_codec_fixture_test.py", 155, {"test_native_staging_ignores_stale_archive"});
  check(".github/workflows/phase-j-desktop.yml", 360, {"sdk_image_*_fixture_test.py", "phase_g_image_codec"});
  const std::string tools = "scripts/ci/size_tools/";
  check(tools + "image_codec_links.py", 65,
        {"def codec_owners(", "def check_codec_layout(", "def codec_links(", "image_decode_stb", "edge.objects"},
        {"import subprocess", "import os", "import sys"});
  check(tools + "studio_links.py", 120, {"codec_owners(", "codec_links("});
  check(tools + "svg_elf_graph.py", 135, {"codec_owners(", "check_codec_layout("});
  check(tools + "studio_svg.py", 130, {"codec_links("});
  check(tools + "svg_stage.py", 135, {"codec_links(", "def _probe_inputs(", "edge.libraries"});
  check("tests/ci/preview_source_workspace.py", 165, {"codec_owners("});
  check("scripts/dev/size_tools/image_codec.py", 55, {"def declared(", "packages/image-codec"}, {"subprocess"});
  check("tests/ci/studio_image_codec_test.py", 110, {"test_shared_policy_is_pure", "test_one_codec_instance"});
  check("tests/ci/studio_stage_test.py", 155, {"test_only_probe_entry_point_may_differ"});
  check("tests/ci/studio_b2_codec_test.py", 115, {"test_reject_unbound_dependency"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

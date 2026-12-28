#include "inspector_structure.hpp"

using inspector_guard::check;

int main() try {
  check("scripts/ci/sdk-package.py", 540,
        {"from sdk_package_tools import", "tools = tool_libraries(", "return tools + widgets",
         "from sdk_package_components import", "libraries + components",
         "component_manifest(components)", "component_config(components or [])"},
        {"add_library(cgpui::", "cgpui_devtools", "cgpui_ui_testing", "def component_config("});
  check("scripts/ci/sdk_package_tools.py", 60,
        {"def tool_libraries(", "dependencies(root, args.platform)", "\"requires\": [\"cgpui::cgpui\"]"},
        {"import subprocess", "check_clean(", "def component_config(", "sdk_package_widgets"});
  check("scripts/ci/sdk_package_provenance.py", 160,
        {"def msvc_runtime(", "\"/directives\"", "result.returncode", "DEFAULTLIB", "FAILIFMISMATCH"},
        {"if \"MSVCRT\" in directives", "if \"LIBCMT\" in directives"});
  check("scripts/ci/sdk_package_components.py", 70,
        {"def component_manifest(", "def component_config(", "sdk_components.cmake",
         "lib[\"requires\"]", "_cgpui_order_", "_cgpui_links_"},
        {"import subprocess", "check_clean(", "add_library(", "tomllib"});
  check("scripts/ci/sdk_components.cmake", 65,
        {"IN LISTS cgpui_FIND_COMPONENTS", "IN_LIST _cgpui_components", "cgpui_FIND_REQUIRED_",
         "INTERFACE_LINK_LIBRARIES \"${_cgpui_links_${_part}}\"", "IMPORTED_LOCATION",
         "IN LISTS _cgpui_order_${_requested}", "STATIC IMPORTED"},
        {"target_link_libraries(cgpui::cgpui", "execute_process(", "find_library("});
  check("examples/sdk_consumer/CMakeLists.txt", 42,
        {"if(CGPUI_SDK_TEST_TOOLS)", "REQUIRED COMPONENTS devtools ui_testing",
         "sdk_${part}_consumer PRIVATE cgpui::${part}",
         "sdk_tools_consumer PRIVATE cgpui::devtools cgpui::ui_testing", "add_test(NAME tools"},
        {"target_include_directories(", "add_subdirectory("});
  check("examples/sdk_consumer/devtools.cpp", 50,
        {"cgpui/devtools/preview_protocol.hpp", "stream.decode(", "PreviewOp::pick"},
        {"cgpui/testing/", "#include \"../", "assert(", "CGPUI_SOURCE_ROOT"});
  check("examples/sdk_consumer/ui_testing.cpp", 55,
        {"cgpui/testing/driver.hpp", "driver.wait_for_value(", "Step::ambiguous", "Step::timeout"},
        {"cgpui/devtools/", "#include \"../", "assert(", "CGPUI_SOURCE_ROOT"});
  check("examples/sdk_consumer/tools.cpp", 85,
        {"cgpui/devtools/selection.hpp", "cgpui/testing/driver.hpp", "driver.click(submit)",
         "devtools::search_keys(", "observer.resolve(*old)", "Step::disabled"},
        {"#include \"../", "assert(", "CGPUI_SOURCE_ROOT"});
  check("scripts/ci/macos-sdk-output.sh", 65,
        {"--with-tools", "is_relative_to(root)", "is_symlink()"}, {"rm -", "mkdir "});
  check("scripts/ci/macos-sdk-consumer.py", 120,
        {"sdk_{case}_consumer", "CGPUI_SDK_TEST_TOOLS=", "--no-tests=error"});
  check("tests/ci/sdk_components_fixture_test.py", 140, {"PACKER.write_cmake(", "OPTIONAL_COMPONENTS"});
  check("tests/ci/sdk_tool_package_fixture_test.py", 145,
        {"SDK.stage_macos", "SDK.finalize", "tool_libraries(", "link_names", "sha256",
         "SDK.copy_libraries(", "test_reject_mixed_crt_failed_dump_or_incidental_match"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

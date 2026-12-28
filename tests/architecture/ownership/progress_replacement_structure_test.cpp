#include "inspector_structure.hpp"

using inspector_guard::check;

int main() try {
  check("mcpp.toml", 155, {"examples/progress_logic", "tests/replacement"});
  check("examples/progress_logic/mcpp.toml", 18, {"kind = \"shared\"", "progress_v2.cpp"},
        {"dependencies", "cgpui.devtools", "cgpui.ui"});
  check("examples/progress_logic/progress_v2.cpp", 30,
        {"extern \"C\"", "cgpui_progress_abi(", "cgpui_progress_revision(", "cgpui_progress_next("},
        {"#include \"", "new ", "delete ", "std::string", "Window", "std::thread", "std::function"});
  check("tests/replacement/mcpp.toml", 35, {"slot.cpp", "module.cpp", "lab_replacement_probe", "slot_test.cpp"},
        {"progress-logic", "progress_v2", "cgpui.devtools"});
  check("tests/replacement/slot.hpp", 60,
        {"class Lease", "struct Logic", "Step =", "std::shared_ptr<const void>", "class Slot"},
        {"windows.h", "dlfcn", "filesystem", "cgpui/", "std::function"});
  check("tests/replacement/slot.cpp", 85,
        {"std::lock_guard", "Result::incompatible", "Result::stale", "Result::busy", "Lease::~Lease()", "reservations"},
        {"LoadLibrary", "dlopen", "std::thread", "sleep", "cgpui/"});
  check("tests/replacement/module.cpp", 105,
        {"is_absolute()", "canonical(", "LOAD_LIBRARY_SEARCH_SYSTEM32", "RTLD_NOW | RTLD_LOCAL",
         "progress-logic", "cgpui_progress_abi", "cgpui_progress_next", "FreeLibrary(", "dlclose("},
        {"argv[", "getenv(", "current_path(", "directory_iterator", "RTLD_GLOBAL"});
  check("tests/replacement/probe.cpp", 85,
        {"--probe", "TestApp", "process_id() != pid", "element_id", "slot.replace(", "load_fixture()"},
        {"dlopen(", "LoadLibrary", "system("});
  check("tests/replacement/slot_test.cpp", 145, {"queued_callback()", "in_flight()", "image_lifetime()", "worker.join()"});
  for (const auto* file : {"packages/devtools/mcpp.toml", "packages/app/mcpp.toml", "examples/inspector/mcpp.toml",
                           "examples/component_lab/mcpp.toml", "examples/inspection/mcpp.toml"})
    check(file, 160, {}, {"progress-logic", "progress_logic", "progress_v2", "tests/replacement"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

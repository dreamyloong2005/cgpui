#include "r3_structure.hpp"

int main() try {
  using namespace r3_structure;
  check("scripts/ci/architecture-header-targets.txt",
        {"media_range_imports_structure_test|tests/architecture/ownership/media_range_imports_structure_test.cpp"});
  const std::string tools = "scripts/ci/size_tools/";
  read(tools + "media_http_policy.py", 60);
  check(tools + "media_http_policy.py", {"def reject_range_object(", "def check_transport(", "RANGE_SOURCE",
        "winhttp", "libcurl", "_curl_easy_perform", "len(matches) != 1"},
        {"subprocess", "open(", "lab_media", "lab_studio", "read_bytes(", "dumpbin"});
  read(tools + "elf_dynamic.py", 35);
  check(tools + "elf_dynamic.py", {"def tags(", "def needed(", "NEEDED", "RPATH", "RUNPATH"},
        {"subprocess", "curl", "media", "studio"});
  read(tools + "media_range_imports.py", 90);
  check(tools + "media_range_imports.py", {"windows.inspect(", "elf_dynamic.needed(", "macos_imports.dependencies(",
        "tool('readelf', '-Wd', binary)", "check_transport(", "before != digest(binary)",
        "count = 12 if mjpeg else 9", "len(seen) != count",
        "len(directories) != 1", "inventory.keys() != expected", "direct-imports-only"},
        {"ldd", "shell=True", "subprocess", "unpack_from(", "lab_media", "lab_studio", "glob("});
  check(tools + "studio_links.py", {"reject_range_object(name, obj)", "check_transport(name, imports)"});
  check(tools + "svg_elf_graph.py", {"reject_range_object(name, path)"});
  check(tools + "svg_elf_link.py", {"elf_dynamic.tags(output)", "check_transport(", "elf_dynamic.needed(tags)"});
  check("scripts/ci/check_media_macos.py", {"check_transport(name, libraries, symbols=imports)"});
  check("scripts/ci/media_range_smoke.py", {"--audit-imports", "if args.audit_imports:", "select_program(",
        "media_range_imports.inspect(", "media_range_imports.report("}, {"dumpbin", "readelf", "unpack_from("});
  read("tests/ci/media_http_isolation_fixture_test.py", 145);
  read("tests/ci/media_range_imports_fixture_test.py", 165);
  check("tests/ci/media_http_isolation_fixture_test.py", {"studio_links.check_graph(", "studio_links.check_imports(",
        "svg_elf_graph.objects(", "svg_elf_link.dynamic(", "check_media_macos.audit("});
  check("tests/ci/media_range_imports_fixture_test.py", {"test_offline_driver_measures_all_nine_without_loopback(",
        "test_changed_during_inspection(", "test_macos_requires_import_from_curl("});
  check(".github/workflows/phase-g-windows-linux.yml", {"--profile dev --loopback --audit-imports",
        "--profile dev-lines --loopback --audit-imports"});
  check(".github/workflows/phase-h-macos.yml", {"--profile dev --loopback --audit-imports",
        "media_http_isolation_fixture_test.py", "media_range_imports_fixture_test.py"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

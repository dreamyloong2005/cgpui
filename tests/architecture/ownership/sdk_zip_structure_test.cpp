#include "inspector_structure.hpp"

int main() try {
  using inspector_guard::check;
  check("scripts/ci/create-release-artifact.py", 190,
        {"--zip-method", "zipfile.ZIP_STORED", "write_member(", "deflate_versions("},
        {"archive.writestr(", "_compresslevel", "sdk_zip_benchmark"});
  check("scripts/ci/release_zip.py", 60,
        {"check_zip_output(", "archive.open(info,", "shutil.copyfileobj(", "zlib.ZLIB_RUNTIME_VERSION"},
        {"read_bytes(", "import subprocess", "sdk_package", "offscreen"});
  check("scripts/ci/windows-sdk-package.ps1", 140,
        {"$ZipMethod = \"stored\"", "Join-Path $outputRoot \"deflate-9\"", "--zip-method $ZipMethod"});
  check("scripts/ci/windows-phase-j-release.ps1", 100,
        {"create-release-artifact.py"}, {"--zip-method", "deflate-9"});
  check("scripts/ci/sdk_zip_benchmark.py", 120,
        {"inventory(", "ARCHIVE.write_zip(", "check_files(", "reversed(METHODS)", "perf_counter_ns("},
        {"import subprocess", "check_clean(", "release-manifest"});
  check("tests/ci/sdk_zip_method_fixture_test.py", 160,
        {"test_stored_default_matches_legacy_bytes", "test_deflate_nine_reproduces_bytes_and_preserves_members"});
  check("tests/ci/sdk_zip_wrappers_fixture_test.py", 100,
        {"test_separate_output_roots_same_install_and_valid_sha256_sidecars", "DEFLATE-9"});
  check("tests/ci/sdk_zip_benchmark_fixture_test.py", 120,
        {"test_even_pairs_and_exact_default_hash", "test_no_report_if_second_zip_differs"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}

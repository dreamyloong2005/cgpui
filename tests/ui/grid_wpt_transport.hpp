#pragma once
#include "grid_wpt_values.hpp"
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace grid_wpt {

inline int run(std::istream& inputs, std::ostream& report) {
  std::string line;
  int count = 0;
  while (std::getline(inputs, line)) {
    std::istringstream record(line);
    int id = -1;
    if (!(record >> id) || id != count++) return 2;
    const auto request = grid_wpt::read_request(record);
    try {
      const auto value = grid_wpt::evaluate(request);
      report << id << " ok " << grid_wpt::encode(value) << '\n';
    } catch (const std::runtime_error& e) {
      report << id << " error " << grid_wpt::encode(e.what()) << '\n';
    }
  }
  report.flush();
  return !count || !inputs.eof() || !report ? 2 : 0;
}

inline int run_file(const char* path, const char* program) {
  namespace fs = std::filesystem;
  const fs::path file(path), output = file.parent_path() / "report.txt";
  std::ifstream inputs(file);
  if (!inputs || fs::exists(output)) return 2;
  if (std::getenv("CGPUI_GRID_WPT_CAPTURE")) {
    // A PATH launch can leave argv[0] naming an unrelated file in the working directory.
#if defined(__linux__)
    if (fs::exists("/proc/self/exe")) program = "/proc/self/exe";
    else if (!program || !fs::path(program).has_parent_path()) return 2;
#elif defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string image(size, '\0');
    if (!size || _NSGetExecutablePath(image.data(), &size)) return 2;
    program = image.c_str();
#endif
    if (!program || !fs::copy_file(program, file.parent_path() / "grid_wpt_test.exe")) return 2;
  }
  std::ofstream report(output);
  return run(inputs, report);
}

} // namespace grid_wpt

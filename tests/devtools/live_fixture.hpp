#pragma once

#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string_view>

namespace live_test {

// Only touch known files in a newly-created private fixture directory.
class Fixture {
 public:
  const std::filesystem::path directory;
  const std::filesystem::path file = directory / "progress.live.json";
  const std::filesystem::path staging = directory / "edit.tmp";

  Fixture() : Fixture(std::filesystem::temp_directory_path()) {}
  explicit Fixture(const std::filesystem::path& parent)
      : directory(parent / ("cgpui-live-" +
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) {
    if (!std::filesystem::create_directory(directory)) throw std::runtime_error("fixture exists");
  }
  Fixture(const Fixture&) = delete;
  ~Fixture() {
    std::error_code ignored;
    std::filesystem::remove(staging, ignored);
    std::filesystem::remove(file, ignored);
    std::filesystem::remove(directory, ignored);
  }
  void replace(std::string_view contents) const {
    std::ofstream output(staging, std::ios::binary);
    output << contents;
    output.close();
    if (!output) throw std::runtime_error("cannot stage fixture");
    std::filesystem::rename(staging, file);
  }
};

} // namespace live_test

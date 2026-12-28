#pragma once

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>

namespace framework_checks {

inline std::string read(const std::string& path) {
  const char* root = CGPUI_SOURCE_ROOT;
  std::ifstream stream(std::filesystem::path(root ? root : ".") / path);
  if (!stream) throw std::runtime_error("missing focused module: " + path);
  return {std::istreambuf_iterator<char>(stream), {}};
}

inline void require(bool value, const std::string& message) {
  if (!value) throw std::runtime_error(message);
}

inline bool has(const std::string& source, std::string_view text) {
  return source.find(text) != std::string::npos;
}

inline std::size_t lines(const std::string& source) {
  return static_cast<std::size_t>(
             std::count(source.begin(), source.end(), '\n')) + 1U;
}

struct Limit {
  const char* path;
  std::size_t lines;
};

inline void check_limits(std::initializer_list<Limit> limits) {
  for (const auto& [path, limit] : limits)
    require(lines(read(path)) <= limit,
            std::string(path) + " exceeds " + std::to_string(limit) + " lines");
}

} // namespace framework_checks

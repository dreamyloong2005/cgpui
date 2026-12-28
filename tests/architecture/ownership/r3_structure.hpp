#pragma once

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace r3_structure {
namespace fs = std::filesystem;
inline const fs::path root{CGPUI_SOURCE_ROOT};

inline std::string read(const std::string& path, int budget = 0) {
  std::ifstream file(root / path);
  std::string value(std::istreambuf_iterator<char>{file}, {});
  if (value.empty() || (budget && std::ranges::count(value, '\n') + !value.ends_with('\n') > budget))
    throw std::runtime_error("missing or oversized: " + path);
  return value;
}

inline void check(const std::string& path, std::initializer_list<std::string> required,
                  std::initializer_list<std::string> excluded = {}) {
  const auto text = read(path);
  for (const auto& token : required)
    if (!text.contains(token)) throw std::runtime_error(path + " missing " + token);
  for (const auto& token : excluded)
    if (text.contains(token)) throw std::runtime_error(path + " must not depend on " + token);
}

} // namespace r3_structure

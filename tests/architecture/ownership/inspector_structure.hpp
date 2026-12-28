#pragma once

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace inspector_guard {
using Keys = std::initializer_list<const char*>;

inline std::string check(const std::string& file, int limit, Keys required, Keys forbidden = {}) {
  std::ifstream input(std::filesystem::path(CGPUI_SOURCE_ROOT) / file);
  if (!input) throw std::runtime_error(file);
  std::string source{std::istreambuf_iterator<char>(input), {}};
  if (std::ranges::count(source, '\n') + !source.ends_with('\n') > limit)
    throw std::runtime_error(file + " exceeds module limit");
  for (auto key : required)
    if (!source.contains(key)) throw std::runtime_error(file + " missing " + key);
  for (auto key : forbidden)
    if (source.contains(key)) throw std::runtime_error(file + " must not contain " + key);
  return source;
}
} // namespace inspector_guard

#pragma once

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace scene_guard {
inline const std::filesystem::path root{CGPUI_SOURCE_ROOT};
using Tokens = std::initializer_list<std::string>;

inline void check(const std::string& path, Tokens required, Tokens forbidden = {}, int limit = 0) {
  std::ifstream stream(root / path);
  std::string source(std::istreambuf_iterator<char>{stream}, {});
  if (source.empty() || (limit && std::ranges::count(source, '\n') + !source.ends_with('\n') > limit))
    throw std::runtime_error("missing or oversized scene owner: " + path);
  // Ignore formatting when checking the API boundary.
  std::erase_if(source, [](char c) { return c == '\r' || c == '\n' || c == '\t' || c == ' '; });
  for (const auto& token : required)
    if (!source.contains(token)) throw std::runtime_error(path + " missing " + token);
  for (const auto& token : forbidden)
    if (source.contains(token)) throw std::runtime_error(path + " must not depend on " + token);
}

inline void leaf(const std::string& name, const std::string& path, Tokens api) {
  check("include/" + path, api, {"internal.hpp", "src/", "examples/", "windows.h", "vulkan.h",
        "VkDevice", "D3D12", "Metal/Metal", "MTLTexture", "{return"}, 90);
  const auto test = name + "_header_cleanliness.cpp";
  check("tests/header_cleanliness/mcpp.toml", {test});
  check("scripts/ci/architecture-header-targets.txt", {"|tests/header_cleanliness/" + test});
  check("tests/header_cleanliness/" + test, {"#include\"" + path + "\""}, {}, 5);
}

} // namespace scene_guard

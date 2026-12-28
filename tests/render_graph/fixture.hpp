#pragma once

#include "geometry.hpp"
#include "cgpui/renderer/render_graph.hpp"
#include "../compute/fixture.hpp"
#include "../meshes/fixture.hpp"

#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace lab::graph {

// Fake containers are only for CPU contract tests, never GPU submission.
inline std::vector<std::byte> package(unsigned fault = 0) {
  auto bytes = mesh_fixture::package(fault);
  bytes[2] = std::byte{'G'};
  bytes[3] = std::byte{'M'};
  return bytes;
}

inline cgpui::ComputePass::Handle job(unsigned length = 65, unsigned width = 32, unsigned height = 32) {
  const std::vector<std::uint32_t> values(length, 3);
  return cgpui::ComputePass::create({width,height,compute_fixture::program(),values,1}).value();
}

inline bool rejects(const auto& result, std::string_view reason) {
  return !result && result.error().code == cgpui::ErrorCode::invalid_argument &&
         result.error().message.contains(reason);
}

} // namespace lab::graph

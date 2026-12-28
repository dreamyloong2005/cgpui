#pragma once

#include "source.hpp"
#include "cgpui/renderer/svg_rasterization.hpp"

#include <string_view>
#include <utility>

namespace svg_windows {

// Keep the only reference to the rasterizer out of the bitmap executable.
inline cgpui::ImageAsset make_vector(bool alternate) {
  constexpr std::string_view primary =
      R"(<svg xmlns="http://www.w3.org/2000/svg" width="96" height="64">)"
      R"(<rect width="48" height="64" fill="#ff0000"/>)"
      R"(<rect x="48" width="48" height="64" fill="#0000ff"/></svg>)";
  constexpr std::string_view secondary =
      R"(<svg xmlns="http://www.w3.org/2000/svg" width="96" height="64">)"
      R"(<rect width="48" height="64" fill="#0000ff"/>)"
      R"(<rect x="48" width="48" height="64" fill="#00ff00"/></svg>)";
  auto result = cgpui::rasterize_svg({
      .asset_id = {alternate ? 402U : 401U},
      .logical_size = {96, 64},
      .svg_source = alternate ? secondary : primary,
      .scale = cgpui::DpiScale{1.0F}});
  if (!result.ready()) return {};
  return std::move(result.image);
}

} // namespace svg_windows

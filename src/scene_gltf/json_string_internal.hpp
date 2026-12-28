#pragma once

#include <stop_token>
#include <string>
#include <string_view>

namespace cgpui::scene3d::gltf {

// Consume one string token, including both quotes.
[[nodiscard]] std::string read_json_string(std::string_view& input, const std::stop_token& stop);

} // namespace cgpui::scene3d::gltf

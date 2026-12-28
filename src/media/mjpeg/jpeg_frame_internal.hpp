#pragma once

#include <cstdint>
#include <span>
#include <stop_token>

namespace cgpui::media::mjpeg {

bool single_picture(std::span<const std::uint8_t> data, std::uint32_t width, std::uint32_t height,
                    std::stop_token stop);

} // namespace cgpui::media::mjpeg

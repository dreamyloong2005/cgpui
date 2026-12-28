#pragma once

#include "cgpui/media/decoder.hpp"

#include <span>

namespace cgpui::media::mjpeg {

Result<std::vector<std::uint8_t>> decode_picture(
    std::span<const std::uint8_t> data, const Format& format, std::stop_token stop);

} // namespace cgpui::media::mjpeg

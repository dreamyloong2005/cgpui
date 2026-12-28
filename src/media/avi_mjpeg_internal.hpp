#pragma once

#include "cgpui/media/decoder.hpp"

#include <filesystem>
#include <span>

namespace cgpui::media::avi {

// Private bridge: media-avi owns the container. Only media-mjpeg supplies a
// JPEG decoder, so DIB-only consumers do not link the image codec or renderer.
using DecodeJpeg = Result<std::vector<std::uint8_t>> (*)(
    std::span<const std::uint8_t>, const Format&, std::stop_token);

Result<std::unique_ptr<Decoder>> open_file(
    const std::filesystem::path& path, std::stop_token stop, DecodeJpeg jpeg);

} // namespace cgpui::media::avi

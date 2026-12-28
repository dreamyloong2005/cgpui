#include "cgpui/media/mjpeg.hpp"

#include "../avi_mjpeg_internal.hpp"
#include "../mjpeg_internal.hpp"
#include "cgpui/renderer/image_decode.hpp"
#include "jpeg_frame_internal.hpp"

#include <utility>

namespace cgpui::media {

Result<std::vector<std::uint8_t>> mjpeg::decode_picture(
    std::span<const std::uint8_t> data, const Format& format, std::stop_token stop) {
  const bool complete = mjpeg::single_picture(data, format.width, format.height, stop);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (!complete) return std::unexpected(Error::corrupt);
  const std::size_t pixels = format.width * format.height;
  auto image = decode_image(data, {format.width, format.height, pixels, pixels * 4});
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (!image.ready() || image.source_format != EncodedImageFormat::jpeg ||
      image.bitmap.width != format.width || image.bitmap.height != format.height ||
      image.bitmap.format != ImageFormat::rgba8_unorm || image.bitmap.stride != format.width * 4 ||
      image.bitmap.pixels.size() != pixels * 4)
    return std::unexpected(Error::corrupt);
  return std::move(image.bitmap.pixels);
}

Result<std::unique_ptr<Decoder>> open_avi_mjpeg(const std::filesystem::path& path, std::stop_token stop) {
  return avi::open_file(path, stop, mjpeg::decode_picture);
}

} // namespace cgpui::media

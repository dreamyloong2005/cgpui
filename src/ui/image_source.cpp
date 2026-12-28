#include "cgpui/ui/image_source.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>

namespace cgpui {
namespace {

std::uint32_t pixel_extent(float value) {
  if (value <= 0.0F) {
    return 0;
  }
  const auto max_extent =
      static_cast<float>(std::numeric_limits<std::uint32_t>::max());
  return static_cast<std::uint32_t>(std::min(value, max_extent));
}

} // namespace

Size ImageIntrinsicSize::object_size() const {
  if (!ratio || (width && height))
    return {width.value_or(default_size.width), height.value_or(default_size.height)};
  const double scale = static_cast<double>(ratio->width) / ratio->height;
  if (width) return {*width, static_cast<float>(*width / scale)};
  if (height) return {static_cast<float>(*height * scale), *height};
  // With only a natural ratio, fit inside the default object size.
  return {static_cast<float>(std::min<double>(default_size.width, default_size.height * scale)),
          static_cast<float>(std::min<double>(default_size.height, default_size.width / scale))};
}

const std::optional<ImageIntrinsicSize>& ImageSource::intrinsic_size() const {
  return intrinsic_size_;
}

Result<ImageSource> ImageSource::with_intrinsic_size(ImageIntrinsicSize value) && {
  const auto valid = [](float n) { return std::isfinite(n) && n >= 0; };
  const auto extent = [&](Size s) { return valid(s.width) && valid(s.height); };
  if (!valid(value.width.value_or(0)) || !valid(value.height.value_or(0)) || !extent(value.default_size) ||
      (value.ratio && (!extent(*value.ratio) || !value.ratio->width || !value.ratio->height)) ||
      !extent(value.object_size()))
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid intrinsic image size"});
  intrinsic_size_ = value;
  return std::move(*this);
}

ImageSource::ImageSource(
    ImageSourceKind kind,
    ImageAssetDescriptor asset,
    std::string svg_source)
    : kind_(kind),
      asset_(asset),
      svg_source_(std::move(svg_source)) {}

ImageSourceKind ImageSource::kind() const {
  return kind_;
}

const ImageAssetDescriptor& ImageSource::asset() const {
  return asset_;
}

std::string_view ImageSource::svg_source() const {
  return svg_source_;
}

ImageSource image_source(ImageAssetDescriptor asset) {
  return ImageSource(ImageSourceKind::image, asset);
}

ImageSource image_source(const ImageAsset& asset) {
  return image_source(describe_image_asset(asset));
}

ImageSource svg_image_source(
    ImageAssetId id,
    Size logical_size,
    std::string_view svg_source) {
  const std::uint32_t pixel_width = pixel_extent(logical_size.width);
  const std::uint32_t pixel_height = pixel_extent(logical_size.height);
  return ImageSource(
      ImageSourceKind::svg,
      ImageAssetDescriptor{
          .id = id,
          .logical_size = logical_size,
          .pixel_width = pixel_width,
          .pixel_height = pixel_height,
          .stride = pixel_width * 4,
          .format = ImageFormat::rgba8_unorm,
          .byte_size = svg_source.size(),
      },
      std::string(svg_source));
}

} // namespace cgpui

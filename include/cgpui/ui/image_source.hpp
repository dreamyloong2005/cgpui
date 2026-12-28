#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/renderer/renderer_types.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace cgpui {

enum class ImageSourceKind {
  image,
  svg,
};

// CSS Images: vector content need not have two natural dimensions,
// or any natural ratio. A missing length differs from an explicit zero.
// These metrics are independent of the renderer's texture allocation.
struct ImageIntrinsicSize {
  std::optional<float> width, height;
  std::optional<Size> ratio;
  Size default_size{300, 150};

  [[nodiscard]] Size object_size() const;
};

class ImageSource {
 public:
  ImageSource() = default;
  ImageSource(
      ImageSourceKind kind,
      ImageAssetDescriptor asset,
      std::string svg_source = {});

  [[nodiscard]] ImageSourceKind kind() const;
  [[nodiscard]] const ImageAssetDescriptor& asset() const;
  [[nodiscard]] std::string_view svg_source() const;
  [[nodiscard]] const std::optional<ImageIntrinsicSize>& intrinsic_size() const;
  [[nodiscard]] Result<ImageSource> with_intrinsic_size(ImageIntrinsicSize intrinsic) &&;

 private:
  ImageSourceKind kind_ = ImageSourceKind::image;
  ImageAssetDescriptor asset_;
  std::string svg_source_;
  std::optional<ImageIntrinsicSize> intrinsic_size_;
};

[[nodiscard]] ImageSource image_source(ImageAssetDescriptor asset);
[[nodiscard]] ImageSource image_source(const ImageAsset& asset);
[[nodiscard]] ImageSource svg_image_source(
    ImageAssetId id,
    Size logical_size,
    std::string_view svg_source);

} // namespace cgpui

#pragma once

#include "cgpui/renderer/image_sampling.hpp"
#include "cgpui/ui/element_core.hpp"
#include "cgpui/ui/image_source.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace cgpui {

namespace flex_detail { struct ImageBox; }

enum class ImageElementKind {
  image,
  icon,
  svg,
};

class ImageElement : public Element {
 public:
  ImageElement(
      ImageElementKind kind,
      ImageSource source,
      StyleState style_state,
      std::optional<Rect> source_rect = std::nullopt,
      std::optional<Color> tint = std::nullopt,
      std::string alt = {},
      ImageSamplingMode sampling = ImageSamplingMode::linear);

  [[nodiscard]] ImageElementKind kind() const;
  [[nodiscard]] const ImageSource& source() const;
  // Retain identity, placement and presentation (including the source crop).
  // As at construction, the caller owns asset upload/invalidation. Use a new
  // id for a new allocation and re-layout the parent before painting.
  void set_source(ImageSource source);
  [[nodiscard]] const ImageAssetDescriptor& asset() const;
  [[nodiscard]] const StyleState& style_state() const;
  [[nodiscard]] const std::optional<Rect>& source_rect() const;
  [[nodiscard]] const std::optional<Color>& tint() const;
  [[nodiscard]] ImageSamplingMode sampling() const;
  [[nodiscard]] std::string_view alt() const;
  [[nodiscard]] AccessibilityRole accessibility_role() const override;
  [[nodiscard]] std::string accessibility_name() const override;
  [[nodiscard]] LayoutOutput layout(LayoutInput input) const override;
  void paint(PaintList& paint_list) const override;
  [[nodiscard]] int z_index() const override;
  [[nodiscard]] int layer() const override;

 private:
  friend struct flex_detail::ImageBox;
  [[nodiscard]] Size intrinsic_size() const;
  [[nodiscard]] Rect content_rect() const;

  ImageElementKind kind_;
  ImageSource source_;
  StyleState style_state_;
  std::optional<Rect> source_rect_;
  std::optional<Color> tint_;
  std::string alt_;
  ImageSamplingMode sampling_ = ImageSamplingMode::linear;
  mutable std::optional<EdgeSizes> flex_padding_;
};

} // namespace cgpui

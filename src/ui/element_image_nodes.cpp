#include "cgpui/ui/element_image_nodes.hpp"

#include <utility>

namespace cgpui {

ImageElement::ImageElement(
    ImageElementKind kind,
    ImageSource source,
    StyleState style_state,
    std::optional<Rect> source_rect,
    std::optional<Color> tint,
    std::string alt,
    ImageSamplingMode sampling)
    : kind_(kind),
      source_(std::move(source)),
      style_state_(std::move(style_state)),
      source_rect_(source_rect),
      tint_(tint),
      alt_(std::move(alt)),
      sampling_(sampling) {}

ImageElementKind ImageElement::kind() const {
  return kind_;
}

const ImageSource& ImageElement::source() const {
  return source_;
}

void ImageElement::set_source(ImageSource source) {
  source_ = std::move(source);
}

const ImageAssetDescriptor& ImageElement::asset() const {
  return source_.asset();
}

const StyleState& ImageElement::style_state() const {
  return style_state_;
}

const std::optional<Rect>& ImageElement::source_rect() const {
  return source_rect_;
}

const std::optional<Color>& ImageElement::tint() const {
  return tint_;
}

ImageSamplingMode ImageElement::sampling() const {
  return sampling_;
}

std::string_view ImageElement::alt() const {
  return alt_;
}

AccessibilityRole ImageElement::accessibility_role() const {
  return AccessibilityRole::image;
}

std::string ImageElement::accessibility_name() const {
  return alt_;
}

int ImageElement::z_index() const {
  return style_state_.base.z_index;
}

int ImageElement::layer() const {
  return style_state_.base.layer;
}

} // namespace cgpui

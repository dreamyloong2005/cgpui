#pragma once

#include "flex_wpt_boxes.hpp"

namespace flex_wpt::crash_detail {

// No controls, poster, metadata, authored dimensions or intrinsic ratio.
// HTML's unloaded video uses the same CSS default object sizing as a
// dimensionless replaced image. Keep this distinct from a loaded texture.
inline std::string media_document(std::istream& in, cgpui::LayoutInput input) {
  using namespace cgpui;
  std::string mode, ancestor, middle, position, tag, source, controls;
  if (!(in >> mode >> ancestor >> middle >> position >> tag >> source >> controls) ||
      mode != "quirks" || ancestor != "absolute" || middle != "static" || position != "fixed" ||
      tag != "video" || source != "no-source" || controls != "no-controls")
    throw std::runtime_error("unsupported fixed media document");
  // In this quirks document there are no specified percentage heights:
  // the initial containing block supplies the viewport, and both divs
  // have auto sizes. Neither establishes a fixed containing block.
  const auto viewport = input.constraints.max_size;
  if (!(viewport.width > 0 && viewport.height > 0) || !std::isfinite(viewport.width + viewport.height))
    throw std::runtime_error("missing media viewport");
  StyledElement document(Style{});
  auto outer = std::make_unique<StyledElement>(Style{}.with_position(Position::absolute));
  outer->set_position(Position::absolute);
  auto block = std::make_unique<StyledElement>(Style{});
  const auto fallback = ImageIntrinsicSize{};
  auto image = css_detail::checked(ImageSource{}.with_intrinsic_size(fallback));
  auto media = std::make_unique<ImageElement>(ImageElementKind::image, std::move(image),
                                              StyleState{.base=Style{}.with_position(Position::fixed)});
  media->set_position(Position::fixed);
  const auto* replaced = media.get();
  const auto* parent = block.get();
  const auto* positioned = outer.get();
  block->children().push_back(std::move(media));
  outer->children().push_back(std::move(block));
  document.children().push_back(std::move(outer));
  (void)document.layout(input);
  const auto box = replaced->layout_bounds().value();
  const auto extent = fallback.object_size();
  if (positioned->position() != Position::absolute || replaced->position() != Position::fixed ||
      !std::isfinite(box.origin.x + box.origin.y) || box.size.width != extent.width ||
      box.size.height != extent.height || extent.width <= 0 || extent.height <= 0 ||
      parent->layout_bounds().value().size.height || positioned->layout_bounds().value().size.height ||
      document.layout_bounds().value().size.height)
    throw std::runtime_error("fixed replaced object was clipped or participated in flow");
  return "quirks absolute fixed default-object out-of-flow";
}

} // namespace flex_wpt::crash_detail

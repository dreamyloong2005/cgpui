#pragma once

#include "cgpui/renderer/renderer_frame_pixels.hpp"
#include "cgpui/renderer/renderer_types.hpp"

#include <optional>

namespace cgpui::devtools {

// The displayed aspect ratio comes from the framebuffer, not the nominal DPI.
struct Preview {
  Rect image;
  Size viewport;
  [[nodiscard]] std::optional<Point> logical_point(Point point) const;
  [[nodiscard]] std::optional<Rect> outline(Rect bounds) const;
};

[[nodiscard]] Preview fit_preview(Rect area, Size viewport, const RendererFramePixels& pixels);
// The UI image path samples linear UNORM textures. Alpha is not gamma corrected.
[[nodiscard]] std::optional<ImageAsset> preview_image(
    ImageAssetId id, Size viewport, const RendererFramePixels& pixels);

} // namespace cgpui::devtools

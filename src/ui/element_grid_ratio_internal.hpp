#pragma once

#include "element_grid_layout_internal.hpp"

namespace cgpui { struct ImageAssetDescriptor; class ImageElement; }
namespace cgpui::grid_detail {

[[nodiscard]] GridAlign ratio_alignment(const GridTemplate& grid, const Element& item,
                                         bool columns);
[[nodiscard]] bool depends_on_ratio(const Element& item);
[[nodiscard]] GridAlign probe_alignment(const GridTemplate& grid, const Element& item,
                                        bool columns, bool inherited_rows);
[[nodiscard]] bool ratio_probe(LayoutConstraints& probe, const GridTemplate& grid,
                                const Element& item, float height);
struct RatioAxes { bool width, height; };
[[nodiscard]] RatioAxes ratio_floors(const Element& item, RatioAxes fixed, Size basis, bool horizontal);
void transfer_ratio(LayoutConstraints& limits, const Style& style, EdgeSizes insets, GridAspectRatio ratio,
                    RatioAxes definite);
[[nodiscard]] bool standalone_ratio(const GridElement& root, const LayoutInput& input);
[[nodiscard]] bool measured_transfer(const Item& item, const GridElement* grid, Size area);
void resolve_container_ratio(const GridElement& root, LayoutInput& input, Style& box);
[[nodiscard]] Size image_dimensions(const ImageAssetDescriptor& image,
                                    std::optional<GridAspectRatio> ratio);
[[nodiscard]] Size image_ratio(const ImageElement& image, std::optional<GridAspectRatio> ratio);
void constrain_image(LayoutConstraints& limits, Size ratio, const Style& style,
                     std::optional<float> width, std::optional<float> height,
                     std::optional<Size> natural = {});

} // namespace cgpui::grid_detail

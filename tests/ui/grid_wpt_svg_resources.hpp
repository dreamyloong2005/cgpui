#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/renderer/svg_asset_decode.hpp"
#include "cgpui/renderer/svg_raster_cache.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"
#include "cgpui/ui/element_image_nodes.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/svg_resource_observers.hpp"
#include <cmath>

namespace grid_wpt {

// The two inline SVG viewports have separate raster caches, but the
// resources inside them participate in one document-wide observer graph.
class SvgResources {
 public:
  explicit SvgResources(const Request& request) : r(request), rasters(r.boxes.size()) {
    std::vector<cgpui::SvgResourceNode> nodes(r.boxes.size());
    for (std::size_t i = 1; i < nodes.size(); ++i) {
      const auto& b = r.boxes[i];
      auto& node = nodes[i];
      node.id = b.css;
      const auto parent = b.get("parent", -1);
      if (!(parent >= 0 && parent < i && std::floor(parent) == parent))
        throw std::runtime_error("invalid SVG document parent");
      if (parent) node.owner = static_cast<std::size_t>(parent);
      if (b.get("textPath") || b.get("linearGradient") || b.get("path"))
        node.references.push_back(b.tracks);
      if (b.get("svg")) node.on_invalidate = [this, i] { rasters[i].clear(); };
      if (b.get("textPath")) {
        if (text) throw std::runtime_error("multiple SVG text paths");
        text = i;
        node.on_invalidate = [this] { glyphs.clear(); };
      }
    }
    graph = checked(cgpui::SvgResourceObservers::bind(std::move(nodes)));
    if (!text) throw std::runtime_error("missing SVG text path");
    path = target(r.boxes[text].tracks, "path");
    const auto gradient = target(r.boxes[path].tracks, "linearGradient");
    // A non-gradient href target cannot supply stops, but it is still
    // observed. The authored gradient carries its own two colour stops.
    item = target(r.boxes[gradient].tracks, "div");
    sibling = target("#" + r.boxes[0].tracks, "div");
    const auto grid = target("#" + r.boxes[0].css, "div");
    drawing = parent(path, "svg");
    embedded = parent(parent(parent(text, "text"), "defs"), "svg");
    if (parent(gradient, "svg") != drawing || drawing == embedded ||
        parent(embedded, "div") != item || item >= sibling ||
        parent(item, "div") != grid || parent(sibling, "div") != grid)
      throw std::runtime_error("broken SVG observer ownership");
  }
  SvgResources(const SvgResources&) = delete;
  SvgResources& operator=(const SvgResources&) = delete;

  cgpui::AnyElement image(std::size_t i) const {
    using namespace cgpui;
    const auto& source = r.boxes[i].tracks;
    auto asset = decode_svg_asset({reinterpret_cast<const std::uint8_t*>(source.data()), source.size()});
    if (!asset.ready()) throw std::runtime_error("invalid inline SVG asset");
    return std::make_unique<ImageElement>(ImageElementKind::svg,
        svg_image_source({i}, asset.asset.intrinsic_size, source), StyleState{});
  }

  void raster(const cgpui::ImagePaint& paint, std::size_t i, bool cached) {
    if (paint.asset.id.value != i) throw std::runtime_error("wrong SVG viewport");
    const auto result = rasters[i].rasterize({.asset_id=paint.asset.id, .logical_size=paint.asset.logical_size,
        .svg_source=r.boxes[i].tracks, .viewport_size=paint.bounds.size});
    if (!result.ready() || result.cache_hit != cached)
      throw std::runtime_error("incorrect inline SVG raster invalidation");
    const auto& bitmap = result.result->image.bitmap;
    if (i == embedded) {
      for (std::size_t a = 3; a < bitmap.pixels.size(); a += 4)
        if (bitmap.pixels[a]) throw std::runtime_error("defs text produced visible ink");
      return;
    }
    const auto width = r.boxes[path].get("horizontal"), height = r.boxes[path].get("vertical");
    if (!(width >= 4 && height >= 2 && width <= bitmap.width && height <= bitmap.height))
      throw std::runtime_error("unexpected text path bounds");
    const auto pixel = [&](float x) {
      return bitmap.pixels.data() + static_cast<std::size_t>(height / 2) * bitmap.stride +
          static_cast<std::size_t>(x) * 4;
    };
    const auto left = pixel(width / 4), right = pixel(width * .75F);
    if (!left[3] || !right[3] || left[0] <= right[0] || left[2] >= right[2])
      throw std::runtime_error("missing gradient on observed path");
    // The one glyph in defs lies on the first horizontal segment. Its
    // resource is measured and invalidated, never painted as visible text.
    const auto run = glyphs.measure(r.underlying, {}, 16);
    const auto center = run.measurement.logical_size.width / 2;
    if (run.cache_hit != cached || run.measurement.grapheme_columns.size() != 1 ||
        !(center > 0 && center < width))
      throw std::runtime_error("invalid or stale SVG text path run");
  }

  cgpui::SvgResourceObservers graph;
  std::size_t item = 0, sibling = 0, drawing = 0, embedded = 0;

 private:
  std::size_t target(const std::string& ref, const std::string& tag) const {
    const auto id = graph.resolve(ref);
    if (!id || !r.boxes[*id].get(tag)) throw std::runtime_error("wrong SVG resource target");
    return *id;
  }
  std::size_t parent(std::size_t i, const std::string& tag) const {
    const auto p = static_cast<std::size_t>(r.boxes[i].get("parent"));
    if (!p || !r.boxes[p].get(tag)) throw std::runtime_error("wrong SVG resource owner");
    return p;
  }
  const Request& r;
  std::size_t text = 0, path = 0;
  std::vector<cgpui::SvgRasterCache> rasters;
  cgpui::TextMeasurementCache glyphs;
};

} // namespace grid_wpt

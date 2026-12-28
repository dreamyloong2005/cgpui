#include "grid_wpt_boxes.hpp"

#include <iostream>

namespace {
using namespace cgpui;

ImageSource source(std::uint64_t id, std::uint32_t w, std::uint32_t h) {
  return image_source(ImageAssetDescriptor{.id = {id}, .pixel_width = w, .pixel_height = h,
                                          .stride = w * 4, .byte_size = w * h * 4});
}

void retained_image() {
  GridElement grid(GridTemplate::css(), {});
  auto image = std::make_unique<ImageElement>(ImageElementKind::image, source(1, 24, 11),
                                             StyleState{}, Rect{{1, 1}, {2, 2}}, std::nullopt, "thumbnail");
  image->assign_id({42});
  image->set_grid_placement({.order = 3});
  auto& child = *image;
  grid.children().push_back(std::move(image));
  (void)grid.layout_grid({});
  if (grid.layout_bounds()->size.height != 11) throw std::runtime_error("wrong initial height");

  child.set_source(source(2, 33, 17));
  (void)grid.layout_grid({});
  if (child.id().value != 42 || child.grid_placement().order != 3 || child.alt() != "thumbnail" ||
      child.layout_bounds()->size.width != 33 || grid.layout_bounds()->size.height != 17)
    throw std::runtime_error("retained image did not reflow");
  PaintList paint;
  grid.paint(paint);
  if (paint.commands().size() != 1 || paint.commands()[0].kind != PaintCommandKind::image)
    throw std::runtime_error("missing changed image");
  const auto& command = paint.commands()[0].image;
  if (command.asset.id.value != 2 || command.bounds.size.width != 33 || command.bounds.size.height != 17 ||
      !command.source_rect || command.source_rect->origin.y != 1 || !paint.image_invalidations().empty())
    throw std::runtime_error("stale image, changed crop or invalidated shared asset");
}

void flush_pending() {
  using namespace grid_wpt;
  Request r;
  r.kind = "reftest";
  r.property = "image-src";
  r.css = "display:grid";
  r.boxes = {{"", {{"width", 320}}},
             {"", {{"width", 72}, {"height_percent", 100}, {"image_width", 36}, {"image_height", 12},
                   {"image_r", 1}, {"image_g", 2}, {"image_b", 3}}}};
  if (const auto actual = layout(r, r.css); actual != "0 0 72 24 1 2 3")
    throw std::runtime_error("stale percentage image after src assignment: " + actual);
  r.boxes.push_back(r.boxes.back());
  try { (void)layout(r, r.css); } catch (const std::runtime_error&) { return; }
  throw std::runtime_error("ambiguous image mutation accepted");
}

void intrinsic_metrics() {
  if (source(1, 30, 20).with_intrinsic_size({.width = -1}) ||
      source(1, 30, 20).with_intrinsic_size({.ratio = Size{0, 1}}))
    throw std::runtime_error("invalid intrinsic dimensions accepted");
  const auto measure = [](ImageIntrinsicSize intrinsic, GridPlacement p, Size expected) {
    GridElement root(grid_wpt::checked(parse_grid_template(
        "display:grid;grid-template:100% / 100%", {})), {.base = {.preferred_size = {350, 250}}});
    auto resource = grid_wpt::checked(source(1, 32, 32).with_intrinsic_size(intrinsic));
    auto child = std::make_unique<ImageElement>(ImageElementKind::image, std::move(resource), StyleState{});
    child->set_grid_placement(p);
    root.children().push_back(std::move(child));
    (void)root.layout_grid({});
    auto [w, h] = root.children().front()->layout_bounds()->size;
    if (w != expected.width || h != expected.height)
      throw std::runtime_error("wrong natural size: " + std::to_string(w) + ", " + std::to_string(h));
  };
  const GridPlacement x{.justify_self = GridAlign::stretch}, y{.align_self = GridAlign::stretch};
  measure({.width=20}, {}, {20, 150});
  measure({.width=20}, x, {350, 150});
  measure({.height=20}, y, {300, 250});
  measure({.width=0, .height=20}, y, {0, 250});
  measure({.width=20, .ratio=Size{50, 100}}, x, {350, 700});
  measure({.height=20, .ratio=Size{50, 100}}, {}, {10, 20});
  measure({.width=0, .height=20, .ratio=Size{50, 100}}, y, {125, 250});
  measure({.width=0, .height=20, .ratio=Size{50, 100}}, {}, {0, 20});
  const GridPlacement fallback{.aspect_ratio=GridAspectRatio{2, 1, true}};
  measure({.height=20}, fallback, {40, 20});
  measure({.height=20, .ratio=Size{3, 1}}, fallback, {60, 20});
  measure({.height=20, .ratio=Size{3, 1}}, {.aspect_ratio=GridAspectRatio{2, 1}}, {40, 20});
}

void transparent_stretch() {
  using namespace grid_wpt;
  Request r;
  r.kind = "reftest";
  r.property = "image-alpha";
  r.css = "display:inline-grid;grid-template-rows:60px";
  r.boxes = {{"", {{"available_width", 400}, {"fill_r", 5}, {"fill_g", 8}}},
             {"align-self:stretch", {{"image_width", 100}, {"image_height", 50},
              {"image_r", 255}, {"image_g", 0}, {"image_b", 0}, {"opacity", 0}}}};
  if (auto actual = layout(r, r.css); actual != "0 0 120 60 5 8 0")
    throw std::runtime_error("wrong transparent stretch: " + actual);
  r.boxes.back().values["opacity"] = 1;
  try { (void)layout(r, r.css); } catch (const std::runtime_error&) { return; }
  throw std::runtime_error("lost opaque image");
}
} // namespace

int main() {
  try {
    retained_image();
    flush_pending();
    intrinsic_metrics();
    transparent_stretch();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

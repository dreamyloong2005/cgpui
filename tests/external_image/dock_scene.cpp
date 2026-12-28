#include "dock_scene.hpp"

#include "cgpui/ui/paint.hpp"

#include <cmath>

namespace lab::external {
namespace {
constexpr cgpui::PanelId preview = 1, notes = 2;
}

DockScene::DockScene()
    : session_({{preview, "Preview", false, false}, {notes, "Notes", false, false}}),
      host_(session_) {}

bool DockScene::paint(cgpui::PaintList& list, const cgpui::NativePass::Handle& pass,
                      bool visible, bool expand) {
  using namespace cgpui;
  const auto selected = visible ? preview : notes;
  if (!pass || !session_.select(selected)) return false;
  const auto theme = workbench_theme({});
  host_.layout({{}, expand ? Size{400, 260} : Size{320, 200}}, {1}, theme);
  const auto panes = host_.panes();
  if (panes.size() != 1 || panes.front().active != selected ||
      !host_.tab_rect(preview) || !host_.tab_rect(notes)) return false;

  const auto body = panes.front().content;
  constexpr float heading = 48, margin = 12;
  const float zoom = expand ? 2.0F : 1.0F;
  const Size size{zoom * pass->width, zoom * pass->height};
  if (size.width <= 6 || size.height <= 4 || size.width + 2 * margin > body.size.width ||
      size.height + heading + 2 * margin > body.size.height) return false;
  tile = {{std::floor(body.origin.x + (body.size.width - size.width) / 2),
           std::floor(body.origin.y + heading + (body.size.height - heading - size.height) / 2)}, size};
  overlay = {{tile.origin.x + std::floor((size.width - 6) / 2),
              tile.origin.y + std::floor((size.height - 4) / 2)}, {6, 4}};
  marker = {{body.origin.x + 16, body.origin.y + 16}, {12, 12}};

  // Capture a handle, not a reference into a potentially growing command list.
  bool painted = false;
  host_.paint(list, theme, [&, source = pass](PaintList& paint, PanelId panel, Rect content) {
    if (panel != selected) return;
    paint.fill_text({{content.origin.x + 38, content.origin.y + 12}, {240, 22}},
                    theme.text, panel == preview ? "Native image" : "No image",
                    theme.font, theme.font_size);
    paint.fill_rect(tile, {0, 0, 1, 1});
    if (panel == preview && !paint.draw_native(tile, {77}, source, ImageSamplingMode::nearest)) return;
    paint.fill_rect(overlay, {1, 1, 1, 1});
    paint.fill_rect(marker, {1, 0, 1, 1});
    painted = true;
  });
  return painted;
}

} // namespace lab::external

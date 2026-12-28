#include "dock_scene.hpp"

#include "cgpui/renderer/external_vulkan.hpp"
#include "cgpui/ui/paint.hpp"

#include <memory>

namespace {
using namespace cgpui;
using lab::external::DockScene;

bool same(Rect a, Rect b) {
  return a.origin.x == b.origin.x && a.origin.y == b.origin.y &&
         a.size.width == b.size.width && a.size.height == b.size.height;
}

bool solid(const PaintCommand& command, Rect bounds, Color color) {
  const auto actual = command.solid_rect.color;
  return command.kind == PaintCommandKind::solid_rect && same(command.solid_rect.rect, bounds) &&
         actual.r == color.r && actual.g == color.g && actual.b == color.b && actual.a == color.a;
}

bool frame(DockScene& scene, const NativePass::Handle& pass, bool visible, bool expand,
           Rect expected) {
  PaintList list;
  constexpr Rect outer{{}, {480, 300}};
  list.push_clip(outer);
  list.fill_rect(outer, {});
  if (!scene.paint(list, pass, visible, expand) || !same(scene.tile, expected) ||
      !same(scene.marker, {{16, 50}, {12, 12}}) ||
      !same(scene.overlay, {{expected.origin.x + expected.size.width / 2 - 3,
                             expected.origin.y + expected.size.height / 2 - 2}, {6, 4}}))
    return false;
  list.fill_rect(outer, {});
  list.pop_clip();
  const auto commands = list.commands();
  if (!solid(commands.front(), outer, {}) || !commands.back().clip_rect ||
      !same(*commands.back().clip_rect, outer) || commands.back().clip_stack.full_depth != 1 ||
      !list.image_uploads().empty()) return false;

  bool preview = false, notes = false, native_title = false, empty_title = false, marker = false;
  std::size_t base = commands.size(), images = 0;
  for (std::size_t i = 0; i < commands.size(); ++i) {
    const auto& cmd = commands[i];
    if (cmd.kind == PaintCommandKind::text) {
      preview |= cmd.text.content == "Preview";
      notes |= cmd.text.content == "Notes";
      native_title |= cmd.text.content == "Native image";
      empty_title |= cmd.text.content == "No image";
    }
    if (solid(cmd, scene.marker, {1, 0, 1, 1})) marker = true;
    if (solid(cmd, scene.tile, {0, 0, 1, 1})) base = i;
    if (cmd.kind != PaintCommandKind::image) continue;
    const auto& image = cmd.image;
    ++images;
    if (i != base + 1 || image.native_pass != pass || image.asset.id.value != 77 ||
        image.asset.pixel_width != pass->width || image.asset.pixel_height != pass->height ||
        !same(image.bounds, scene.tile) || image.sampling != ImageSamplingMode::nearest ||
        !cmd.clip_rect || cmd.clip_rect->origin.y != 34 || cmd.clip_stack.full_depth != 3)
      return false;
  }
  const auto top = base + (visible ? 2 : 1);
  return preview && notes && native_title == visible && empty_title != visible && marker &&
         images == (visible ? 1u : 0u) && top < commands.size() &&
         solid(commands[top], scene.overlay, {1, 1, 1, 1});
}
} // namespace

int main() {
  auto calls = std::make_shared<int>(0);
  const auto make = [&](std::uint32_t width) {
    return make_vulkan_external_image({width, 24}, calls, [](const VulkanImageRequest&, void* data) noexcept {
      ++*static_cast<int*>(data);
      return VulkanExternalImage{};
    }).value();
  };
  DockScene scene;
  PaintList list;
  if (scene.paint(list, {}, true, false) || scene.paint(list, make(320), true, false) ||
      !list.commands().empty()) return 1;
  auto pass = make(32);
  const std::weak_ptr<const NativePass> weak = pass;
  constexpr Rect small{{144, 129}, {32, 24}};
  if (!frame(scene, pass, true, false, small) || !frame(scene, pass, false, false, small) ||
      !frame(scene, pass, true, false, small)) return 2;
  if (!frame(scene, pass, true, true, {{168, 147}, {64, 48}})) return 3;
  pass.reset();
  if (!weak.expired()) return 4;
  auto wider = make(48);
  constexpr Rect large{{152, 147}, {96, 48}};
  if (!frame(scene, wider, false, true, large) || !frame(scene, wider, true, true, large) ||
      !frame(scene, wider, true, false, {{136, 129}, {48, 24}})) return 5;
  return *calls ? 6 : 0;
}

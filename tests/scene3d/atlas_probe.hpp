#pragma once

#include "target_frame.hpp"
#include "cgpui/renderer/renderer_frame.hpp"
#include "cgpui/renderer/scene_pass.hpp"

#include <cmath>
#include <iostream>
#include <utility>

namespace lab::scene3d::texture_probe {
using namespace cgpui;
using Pass = ScenePass::Handle;
constexpr ScenePass::Matrix identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
#define ATLAS_CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

inline Pass square(bool swap) {
  std::vector<std::uint8_t> texels{255,0,0,255, 0,255,0,255, 0,0,255,255, 255,255,255,255};
  if (swap) std::swap(texels[0], texels[2]);
  const auto texture = SceneTexture::create(2, 2, std::move(texels));
  if (!texture) return {};
  std::vector<SceneVertex> vertices;
  for (float v : {0.f, 1.f}) for (float u : {0.f, 1.f})
    vertices.push_back({{2*u - 1, 1 - 2*v, .5f}, {0, 0, 1}, {1, .5f, 1}, {u, v}, 1});
  return ScenePass::create(std::move(vertices), {0,1,2, 2,1,3}, identity, {0,0,0,1}, {*texture}).value_or(nullptr);
}

inline bool present(Renderer& renderer, RenderFrame& frame, const Pass& scene, bool reject = false,
                    const Pass& right = {}) {
  frame.clear({0, 0, 0, 1});
  ImageDraw image{.bounds = {{0,0}, {128,128}},
      .asset = {.id = {77}, .logical_size = {128,128}, .pixel_width = 128, .pixel_height = 128},
      .sampling = ImageSamplingMode::nearest, .scene = scene};
  frame.draw_image(image);
  if (right) {
    image.scene = right;
    image.bounds.origin.x = 144;
    frame.draw_image(image);
  }
  if (reject) {
    image.asset.pixel_width = image.asset.pixel_height = 4096;
    frame.draw_image(image);
  }
  const auto result = frame.present();
  if (reject)
    return !result && result.error().code == ErrorCode::invalid_argument && result.error().message.contains("budget");
  if (!result) std::cerr << "atlas present: " << result.error().message << '\n';
  ATLAS_CHECK(result);
  const auto* stats = renderer.last_frame_diagnostic_snapshot();
  ATLAS_CHECK(stats && !stats->upload_bytes.image_byte_count && stats->dropped_resources.empty());
  return true;
}

inline bool draw(Renderer& renderer, const Pass& scene, bool capture, bool reject = false,
                 const Pass& right = {}) {
  auto frame = probe::begin_target_frame(renderer, capture);
  return frame && present(renderer, **frame, scene, reject, right);
}

inline bool patch(const Renderer& renderer, int x, int y, int r, int g, int b) {
  const auto* pixels = renderer.last_frame_pixels();
  ATLAS_CHECK(pixels && pixels->valid());
  const auto p = pixels->pixel_rgba8(x, y);
  if (!p || (*p)[3] != 255) return false;
  if (std::abs((*p)[0] - r) <= 5 && std::abs((*p)[1] - g) <= 5 && std::abs((*p)[2] - b) <= 5) return true;
  std::cerr << "patch " << x << ',' << y << ": " << +(*p)[0] << ',' << +(*p)[1] << ',' << +(*p)[2] << '\n';
  return false;
}

inline bool setup(Renderer& renderer, Pass& second) {
  auto first = square(false);
  ATLAS_CHECK(first && draw(renderer, first, true));
  ATLAS_CHECK(first->renders() == 1 && first->texture_uploads() == 1);
  // Lighting yields 223. Green is also modulated by a 0.5 base color factor.
  ATLAS_CHECK(patch(renderer, 2, 2, 223,0,0) && patch(renderer, 125, 2, 0,111,0));
  ATLAS_CHECK(patch(renderer, 2, 125, 0,0,223) && patch(renderer, 125, 125, 223,111,223));
  ATLAS_CHECK(patch(renderer, 64, 64, 111,56,111));
  second = square(true);
  ATLAS_CHECK(second && draw(renderer, second, false, true));
  ATLAS_CHECK(!second->texture_uploads() && !second->renders());
  ATLAS_CHECK(draw(renderer, first, true) && first->reuses() == 1 && first->texture_uploads() == 1);
  ATLAS_CHECK(patch(renderer, 2, 2, 223,0,0));

  // Non-constant clip W. The center still maps to the texture midpoint,
  // not the affine screen-space interpolation between the two edges.
  auto perspective = identity;
  perspective[12] = .5f;
  auto moved = first->with_camera(perspective);
  std::weak_ptr<const ScenePass> retired = first;
  std::weak_ptr<const SceneTexture> atlas = first->atlas;
  first.reset();
  ATLAS_CHECK(moved && retired.expired() && !atlas.expired());
  ATLAS_CHECK(draw(renderer, *moved, true) && (*moved)->renders() == 1 && !(*moved)->texture_uploads());
  ATLAS_CHECK(patch(renderer, 64, 64, 111,56,111));
  moved->reset();
  ATLAS_CHECK(draw(renderer, second, true) && second->texture_uploads() == 1 && atlas.expired());
  ATLAS_CHECK(patch(renderer, 2, 2, 0,0,223));

  return true;
}

inline bool finish(Renderer& renderer, const Pass& second) {
  ATLAS_CHECK(draw(renderer, second, true) && patch(renderer, 14, 14, 0,0,223));
  // An earlier same-sized replacement must not take a later camera's atlas.
  // Redraw the right-hand view, so an old cached color cannot hide the bug.
  auto red = square(false);
  auto blue = second->with_camera(identity).value_or(nullptr);
  ATLAS_CHECK(red && blue && draw(renderer, red, true, false, blue));
  ATLAS_CHECK(red->texture_uploads() == 1 && !blue->texture_uploads() && blue->renders() == 1);
  ATLAS_CHECK(patch(renderer, 2, 2, 223,0,0) && patch(renderer, 146, 2, 0,0,223));
  auto replacement = square(true);
  auto other = replacement ? replacement->with_camera(identity).value_or(nullptr) : nullptr;
  ATLAS_CHECK(other && draw(renderer, replacement, true, false, other));
  ATLAS_CHECK(patch(renderer, 2, 2, 0,0,223) && patch(renderer, 146, 2, 0,0,223));
  const auto copies = renderer.backend_info().backend == RendererBackend::dx12 ? 1u : 2u;
  ATLAS_CHECK(replacement->texture_uploads() + other->texture_uploads() == copies);
  std::cout << "G1 atlas: orientation tint bilinear perspective rejection and replacement passed; "
               "churn=448 uploads=64 camera=192 reuses=192\n";
  return true;
}
#undef ATLAS_CHECK
} // namespace lab::scene3d::texture_probe

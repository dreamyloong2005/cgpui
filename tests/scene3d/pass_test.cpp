#include "cgpui/renderer/scene_pass.hpp"
#include "cgpui/ui/paint.hpp"

#include <iostream>
#include <limits>
#include <utility>

namespace {
using namespace cgpui;
using Vertices = std::vector<SceneVertex>;
using Indices = std::vector<std::uint32_t>;
constexpr ScenePass::Matrix identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
constexpr Color clear{.25f, .5f, 1, 1};
constexpr float infinity = std::numeric_limits<float>::infinity();
constexpr float invalid_number = std::numeric_limits<float>::quiet_NaN();

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

Vertices triangle() {
  return {{{-1, -1, .5f}, {0, 0, 1}, {1, 0, 0}},
          {{1, -1, .5f}, {0, 0, 1}, {0, 1, 0}},
          {{0, 1, .5f}, {0, 0, 1}, {0, 0, 1}}};
}

bool rejected(const Result<ScenePass::Handle>& result, ErrorCode code = ErrorCode::invalid_argument) {
  return !result && result.error().code == code;
}

bool validation() {
  const auto mesh = triangle();
  const Indices indices{2, 0, 1};
  CHECK(rejected(ScenePass::create({}, indices, identity, clear)));
  for (const auto& bad : {Indices{}, Indices{1, 2}, Indices{0, 1, 2, 0}, Indices{0, 1, 3}})
    CHECK(rejected(ScenePass::create(mesh, bad, identity, clear)));
  for (const auto bad : {Color{-1, 0, 0, 1}, Color{0, 1.01f, 0, 1}, Color{0, 0, invalid_number, 1},
                         Color{0, 0, 0, .99f}, Color{0, 0, 1, infinity}})
    CHECK(rejected(ScenePass::create(mesh, indices, identity, bad)));
  auto good = ScenePass::create(mesh, indices, identity, clear);
  CHECK(good);
  for (const float bad : {infinity, -infinity, invalid_number, 1.01e8f, -1.01e8f}) {
    auto inputs = mesh;
    inputs.back().position[1] = bad;
    CHECK(rejected(ScenePass::create(inputs, indices, identity, clear)));
    auto matrix = identity;
    matrix[14] = bad;
    CHECK(rejected(ScenePass::create(mesh, indices, matrix, clear)));
    CHECK(rejected((*good)->with_camera(matrix)) && (*good)->clip_from_world == identity);
  }
  for (const float bad : {0.f, .9f, 1.1f, infinity, invalid_number}) {
    auto inputs = mesh;
    inputs[1].normal[2] = bad;
    CHECK(rejected(ScenePass::create(inputs, indices, identity, clear)));
  }
  for (const float bad : {-.01f, 1.01f, infinity, invalid_number}) {
    auto inputs = mesh;
    inputs[0].color[0] = bad;
    CHECK(rejected(ScenePass::create(inputs, indices, identity, clear)));
  }
  return true;
}

bool storage_budget() {
  // Excess retained capacity matters even if only one triangle is reachable.
  constexpr std::size_t vertex_limit = 262144;
  auto vertices = triangle();
  vertices.reserve(vertex_limit + 1);
  CHECK(rejected(ScenePass::create(std::move(vertices), {0, 1, 2}, identity, clear), ErrorCode::asset_too_large));
  Indices indices{0, 1, 2};
  indices.reserve(3 * vertex_limit + 1);
  CHECK(rejected(ScenePass::create(triangle(), std::move(indices), identity, clear), ErrorCode::asset_too_large));
  return true;
}

bool lifetime() {
  auto mesh = triangle();
  Indices order{1, 2, 0};
  auto pass = ScenePass::create(mesh, order, identity, clear);
  CHECK(pass);
  mesh[0].position[0] = 20;
  order[0] = 99;
  auto matrix = identity;
  matrix[3] = .5f;
  auto moved = (*pass)->with_camera(matrix);
  CHECK(moved && *moved != *pass && (*pass)->clip_from_world == identity);
  CHECK(&(*pass)->vertices == &(*moved)->vertices && &(*pass)->indices == &(*moved)->indices);
  std::weak_ptr<const ScenePass> original = *pass;
  pass->reset();
  CHECK(original.expired() && (*moved)->vertices.front().position[0] == -1);
  CHECK((*moved)->indices == Indices{1, 2, 0} && (*moved)->clip_from_world == matrix && (*moved)->clear.r == clear.r);
  PaintList list;
  CHECK(list.draw_scene({{}, {16, 16}}, {7}, *moved, {1}));
  std::weak_ptr<const ScenePass> retained = *moved;
  moved->reset();
  CHECK(!retained.expired() && list.commands().front().image.scene->vertices.size() == 3);
  for (unsigned i = 0; i < 12; ++i) {
    CHECK(list.draw_scene({{}, {8, 8}}, {8}, list.commands().front().image.scene, {1}));
    CHECK(list.commands().back().image.scene == retained.lock());
  }
  list.clear();
  CHECK(retained.expired());
  return true;
}

bool paint() {
  auto pass = ScenePass::create(triangle(), {0, 1, 2}, identity, clear);
  CHECK(pass);
  const ImageAsset bitmap{.id = {7}, .logical_size = {1, 1},
      .bitmap = {.width = 1, .height = 1, .stride = 4, .pixels = {255, 0, 0, 255}}};
  constexpr Rect bounds{{-2, 5}, {10.25f, 4.5f}};
  PaintList list;
  list.upload_image(bitmap);
  list.invalidate_image({8});
  list.draw_image(bounds, describe_image_asset(bitmap));
  const PaintMetadata metadata{.opacity = .5f, .transform = AffineTransform::translation(3, 4)};
  list.push_metadata(metadata);
  CHECK(!list.draw_scene(bounds, {}, *pass, {1}) && !list.draw_scene(bounds, {7}, {}, {1}));
  for (const auto scale : {0.f, -1.f, infinity, invalid_number})
    CHECK(!list.draw_scene(bounds, {7}, *pass, {scale}));
  for (auto bad : {Rect{{}, {-1, 10}}, Rect{{}, {1, 0}}, Rect{{}, {2048.25f, 1}}, Rect{{}, {1, 2049}},
                   Rect{{}, {infinity, 1}}, Rect{{invalid_number, 0}, {1, 1}}, Rect{{0, infinity}, {1, 1}}})
    CHECK(!list.draw_scene(bad, {7}, *pass, {2}));
  CHECK(list.commands().size() == 1 && !list.commands()[0].image.scene);
  const auto& original = list.commands()[0].image.asset;
  CHECK(original.id == bitmap.id && original.pixel_width == 1 && original.pixel_height == 1);
  CHECK(original.stride == 4 && original.byte_size == 4);
  CHECK(list.image_uploads().size() == 1 && list.image_uploads().front() == &bitmap);
  CHECK(list.image_invalidations().size() == 1 && list.image_invalidations().front().value == 8);
  for (int i = 0; i < 2; ++i) CHECK(list.draw_scene(bounds, {7}, *pass, {1.5f}));
  list.pop_metadata();
  CHECK(list.draw_scene({{}, {2048, .125f}}, {7}, *pass, {2}));
  CHECK(list.commands().size() == 4);
  for (const auto& cmd : list.commands().subspan(1, 2)) {
    CHECK(cmd.kind == PaintCommandKind::image && cmd.image.scene == *pass && cmd.metadata == metadata);
    const auto& image = cmd.image;
    CHECK(image.bounds.origin.x == -2 && image.asset.logical_size.width == bounds.size.width);
    CHECK(image.asset.pixel_width == 16 && image.asset.pixel_height == 7);
    CHECK(!image.asset.stride && !image.asset.byte_size && image.asset.id == bitmap.id);
  }
  const auto& last = list.commands().back();
  CHECK(last.metadata == PaintMetadata{} && last.image.asset.pixel_width == 4096 && last.image.asset.pixel_height == 1);
  CHECK(list.image_uploads().size() == 1 && list.image_uploads().front() == &bitmap);
  CHECK(list.image_invalidations().size() == 1 && list.image_invalidations().front().value == 8);
  CHECK(!(*pass)->renders() && !(*pass)->reuses());
  return true;
}
} // namespace

int main() {
  return validation() && storage_budget() && lifetime() && paint() ? 0 : 1;
}

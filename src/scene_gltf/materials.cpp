#include "geometry_internal.hpp"

#include <algorithm>

namespace cgpui::scene3d::gltf {

std::vector<Material> read_materials(const Json& root, std::span<const SceneTexture::Handle> textures,
                                     const std::stop_token& stop) {
  std::vector<Material> result;
  const auto* materials = root.find("materials");
  if (!materials && textures.empty()) return result;
  if (!materials) invalid("textures require glTF materials");
  const auto& table = materials->array();
  if (table.empty()) invalid("empty glTF material list");
  if (table.size() > geometry_table_limit) too_large("too many glTF materials");
  std::vector<bool> used(textures.size());
  result.reserve(table.size());
  for (const auto& material : table) {
    if (result.size() % 128 == 0) check_cancelled(stop);
    material.keys({"name", "alphaMode", "doubleSided", "pbrMetallicRoughness"});
    if (const auto* name = material.find("name")) (void)name->text();
    if (const auto* mode = material.find("alphaMode"); mode && mode->text() != "OPAQUE")
      invalid("only opaque glTF materials are supported");
    if (const auto* both = material.find("doubleSided")) (void)both->boolean();
    auto& entry = result.emplace_back();
    const auto* pbr = material.find("pbrMetallicRoughness");
    if (!pbr) continue;
    pbr->keys({"baseColorFactor", "baseColorTexture"});
    if (const auto* map = pbr->find("baseColorTexture")) {
      map->keys({"index", "texCoord"});
      if (const auto* set = map->find("texCoord"); set && set->index() != 0)
        invalid("only TEXCOORD_0 is supported");
      const auto id = map->at("index").index();
      if (id >= textures.size()) invalid("material references a missing texture");
      entry.texture = textures[id];
      used[id] = true;
    }
    if (const auto* color = pbr->find("baseColorFactor")) {
      const auto& channels = color->array();
      if (channels.size() != 4 || channels[3].index() != 1) invalid("expected opaque glTF RGBA");
      for (unsigned i = 0; i < 3; ++i) entry.color[i] = channels[i].unit_value();
    }
  }
  if (std::ranges::find(used, false) != used.end()) invalid("unreferenced texture");
  return result;
}

} // namespace cgpui::scene3d::gltf

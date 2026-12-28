#include "document_internal.hpp"
#include "geometry_internal.hpp"
#include "json_internal.hpp"
#include "nodes_internal.hpp"

#include <algorithm>

namespace cgpui::scene3d::gltf {
namespace {
using Bytes = std::span<const std::uint8_t>;

void label(const Json& object) {
  if (const auto* name = object.find("name")) (void)name->text();
}

bool filename(std::string_view name) {
  return !name.empty() && name.size() <= 255 && !name.starts_with('.') && !name.ends_with('.') &&
         !name.contains("..") && std::ranges::all_of(name, [](char c) {
           return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                  c == '_' || c == '-' || c == '.';
         });
}

Bytes buffer(const Json& root, Bytes bytes, std::string_view external, bool embedded) {
  const auto& buffers = root.at("buffers").array();
  if (buffers.size() != 1) invalid("expected a single glTF buffer");
  const auto& item = buffers.front();
  item.keys({"byteLength", "uri", "name"});
  label(item);
  const auto length = item.at("byteLength").index();
  if (!length || length > bytes.size()) invalid("invalid glTF buffer length");
  if (embedded) {
    if (item.find("uri") || bytes.size() - length > 3 ||
        !std::ranges::all_of(bytes.subspan(length), [](auto b) { return b == 0; }))
      invalid("expected embedded GLB buffer with zero padding");
  } else if (!filename(external) || item.at("uri").text() != external || length != bytes.size()) {
    invalid("glTF requires the exact supplied filename and buffer length");
  }
  return bytes.first(length);
}

} // namespace

std::vector<Mesh> document(std::string_view json, Bytes binary, std::string_view external,
                           bool embedded, const std::stop_token& stop) {
  if (json.size() > max_json_bytes || binary.size() > max_buffer_bytes) too_large("glTF exceeds budget");
  const auto root = parse_json(json, stop);
  check_cancelled(stop);
  root.keys({"asset", "buffers", "bufferViews", "accessors", "materials", "meshes", "nodes", "scenes",
             "scene", "images", "samplers", "textures"});
  const auto& asset = root.at("asset");
  asset.keys({"version", "minVersion", "generator", "copyright"});
  if (asset.at("version").text() != "2.0" ||
      (asset.find("minVersion") && asset.at("minVersion").text() != "2.0"))
    invalid("expected glTF 2.0");
  for (const auto* key : {"generator", "copyright"})
    if (const auto* text = asset.find(key)) (void)text->text();
  const auto input = buffer(root, binary, external, embedded);
  const auto transforms = mesh_transforms(root, stop);
  // Accessor min/max and unit normals describe the original local data.
  // Bake only after geometry() has checked these and the expansion budget.
  auto meshes = geometry(root, input, stop);
  for (std::size_t i = 0; i < meshes.size(); ++i)
    bake_transform(meshes[i], transforms[i], stop);
  return meshes;
}

} // namespace cgpui::scene3d::gltf

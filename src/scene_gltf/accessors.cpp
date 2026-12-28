#include "geometry_internal.hpp"
#include "textures_internal.hpp"

#include <algorithm>

namespace cgpui::scene3d::gltf {
namespace {

constexpr std::uint32_t array_buffer = 34962, element_buffer = 34963;

std::uint32_t optional_index(const Json& object, std::string_view key) {
  const auto* value = object.find(key);
  return value ? value->index() : 0;
}

BufferView read_view(const Json& json, std::size_t binary_size) {
  json.keys({"name", "buffer", "byteOffset", "byteLength", "byteStride", "target"});
  if (const auto* name = json.find("name")) (void)name->text();
  if (json.at("buffer").index() != 0) invalid("bufferView references a missing buffer");
  BufferView view{optional_index(json, "byteOffset"), json.at("byteLength").index(),
                  optional_index(json, "byteStride"), optional_index(json, "target")};
  if (!view.length || view.start > binary_size || view.length > binary_size - view.start)
    invalid("bufferView outside the unpadded binary buffer");
  if (json.find("byteStride") && (view.stride < 4 || view.stride > 252 || view.stride % 4))
    invalid("invalid vertex bufferView stride");
  if (json.find("target") && view.target != array_buffer && view.target != element_buffer)
    invalid("invalid bufferView target");
  return view;
}

struct Layout {
  Kind kind;
  std::uint32_t size;
};

Layout layout(const Json& json) {
  const auto type = json.at("type").text();
  const auto component = json.at("componentType").index();
  if (type == "VEC3" && component == 5126) return {Kind::vec3, 12};
  if (type == "VEC2" && component == 5126) return {Kind::vec2, 8};
  if (type == "SCALAR") {
    if (component == 5121) return {Kind::index, 1};
    if (component == 5123) return {Kind::index, 2};
    if (component == 5125) return {Kind::index, 4};
  }
  invalid("expected FLOAT VEC3/VEC2 or unsigned SCALAR accessor");
}

Accessor read_accessor(const Json& json, std::vector<BufferView>& views, std::span<const std::uint8_t> binary) {
  json.keys({"name", "bufferView", "byteOffset", "componentType", "count", "type", "normalized", "min", "max"});
  if (const auto* name = json.find("name")) (void)name->text();
  if (const auto* flag = json.find("normalized"); flag && flag->boolean())
    invalid("normalized accessors are unsupported");
  const auto view_index = json.at("bufferView").index();
  if (view_index >= views.size()) invalid("accessor references a missing bufferView");
  auto& view = views[view_index];
  const auto [kind, size] = layout(json);
  const auto width = kind == Kind::index ? size : 0u;
  const auto count = json.at("count").index();
  if (!count) invalid("empty accessor");
  if (count > (width ? geometry_index_limit : geometry_vertex_limit))
    too_large("accessor exceeds geometry budget");

  const auto target = width ? element_buffer : array_buffer;
  if (view.target && view.target != target) invalid("bufferView mixes indices and attributes");
  if (width && view.stride) invalid("indices must be tightly packed");
  if (!width && view.used && !view.stride) invalid("shared attribute bufferView requires byteStride");
  view.target = target;
  view.used = true;

  const auto offset = optional_index(json, "byteOffset");
  const auto alignment = width ? width : 4u;
  const auto stride = view.stride ? view.stride : size;
  if (stride < size || offset % alignment || view.start % alignment)
    invalid("invalid accessor stride or component alignment");
  // Check against this view, not the remaining GLB. This also proves that
  // the last element is fully in range before any address is computed.
  const auto bytes = std::uint64_t(count - 1) * stride + size;
  if (offset > view.length || bytes > view.length - offset)
    invalid("accessor extends beyond its bufferView");
  const auto data = binary.subspan(view.start, view.length).subspan(offset, static_cast<std::size_t>(bytes));
  return {data, count, stride, width, kind, json.find("min"), json.find("max")};
}

} // namespace

GeometryInput geometry_input(const Json& root, std::span<const std::uint8_t> binary,
                             const std::stop_token& stop) {
  const auto& buffers = root.at("bufferViews").array();
  const auto& entries = root.at("accessors").array();
  if (buffers.size() > geometry_table_limit || entries.size() > geometry_table_limit)
    too_large("too many bufferViews or accessors");
  if (buffers.empty() || entries.empty()) invalid("empty bufferView or accessor table");
  std::vector<BufferView> views;
  views.reserve(buffers.size());
  for (const auto& buffer : buffers) {
    if (views.size() % 128 == 0) check_cancelled(stop);
    views.push_back(read_view(buffer, binary.size()));
  }
  GeometryInput result;
  result.accessors.reserve(entries.size());
  for (const auto& entry : entries) {
    if (result.accessors.size() % 128 == 0) check_cancelled(stop);
    result.accessors.push_back(read_accessor(entry, views, binary));
  }
  const auto textures = read_textures(root, binary, views, stop);
  if (std::ranges::any_of(views, [](const BufferView& view) { return !view.used; }))
    invalid("unreferenced bufferView");
  result.materials = read_materials(root, textures, stop);
  return result;
}

} // namespace cgpui::scene3d::gltf

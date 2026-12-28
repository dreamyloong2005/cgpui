#include "decode_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::maps::mvt {
namespace {

Shape shape(std::uint32_t type) {
  switch (type) {
    case 1: return Shape::marker;
    case 2: return Shape::line;
    case 3: return Shape::region;
    default: throw DecodeError{"unsupported MVT geometry type"};
  }
}

void decode_tags(Tile& tile, const Layer& layer, Item& item, std::span<const std::uint32_t> tags) {
  if (tags.size() % 2 != 0) throw DecodeError{"incomplete MVT tag pair"};
  tile.tags += tags.size() / 2;
  if (tile.tags > 32768) throw DecodeError{"MVT property limit exceeded"};
  item.tags.reserve(tags.size() / 2);
  for (std::size_t i = 0; i < tags.size(); i += 2) {
    const auto key = tags[i], value = tags[i + 1];
    if (key >= layer.keys.size() || value >= layer.values.size())
      throw DecodeError{"invalid MVT tag index"};
    if (std::ranges::find(item.tags, layer.keys[key], &Tag::key) != item.tags.end())
      throw DecodeError{"repeated MVT property key"};
    item.tags.push_back({layer.keys[key], layer.values[value]});
  }
}

} // namespace

void decode_feature(Tile& tile, const Layer& layer, Bytes input) {
  check_stop(tile.stop);
  std::vector<std::uint32_t> tags, geometry;
  std::optional<Shape> kind;
  bool id = false;
  while (!input.empty()) {
    const auto field = next_field(input, tile.stop);
    switch (field.number) {
      case 1:
        if (id || field.type != 0) throw DecodeError{"invalid MVT feature id"};
        id = true; // uint64 id is optional and not used for styling.
        break;
      case 2: field.append(tags, 2 * 64, tile.stop); break;
      case 3:
        if (kind) throw DecodeError{"repeated MVT geometry type"};
        kind = shape(field.integer());
        break;
      case 4:
        // At most two coordinate words and one command per vertex in
        // the point, line and closed-ring grammars.
        field.append(geometry, 3 * max_item_points, tile.stop);
        break;
      default: break;
    }
  }
  if (!kind || geometry.empty()) throw DecodeError{"incomplete MVT feature"};
  Item item{layer.name, *kind, {}, {}};
  decode_tags(tile, layer, item, tags);
  decode_geometry(tile, item, layer.extent, geometry);
  tile.items.push_back(std::move(item));
}

} // namespace cgpui::maps::mvt

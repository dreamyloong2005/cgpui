#include "decode_internal.hpp"

#include <algorithm>

namespace cgpui::maps::mvt {
namespace {

std::optional<std::string_view> decode_value(Bytes input, const std::stop_token& stop) {
  // A Value must contain exactly one of the seven typed alternatives.
  // Numeric and boolean values are legal but never coerced to strings.
  constexpr unsigned wire_types[]{0, 2, 5, 1, 0, 0, 0, 0};
  std::optional<std::string_view> text;
  bool found = false;
  while (!input.empty()) {
    const auto field = next_field(input, stop);
    if (field.number > 7) continue;
    if (found || field.type != wire_types[field.number])
      throw DecodeError{"invalid MVT property value"};
    found = true;
    if (field.number == 1) text = field.text(64 * 1024);
    if (field.number == 7 && field.scalar > 1) throw DecodeError{"invalid MVT boolean"};
  }
  if (!found) throw DecodeError{"missing MVT property value"};
  return text;
}

} // namespace

void decode_layer(Tile& tile, Bytes input) {
  Layer layer;
  bool version = false;
  std::vector<Bytes> features;
  while (!input.empty()) {
    const auto field = next_field(input, tile.stop);
    switch (field.number) {
      case 1:
        if (!layer.name.empty()) throw DecodeError{"repeated MVT layer name"};
        layer.name = field.text(1024);
        if (layer.name.empty()) throw DecodeError{"empty MVT layer name"};
        break;
      case 2:
        if (features.size() >= max_features - tile.items.size())
          throw DecodeError{"MVT feature limit exceeded"};
        features.push_back(field.message());
        break;
      case 3:
        if (layer.keys.size() >= 8192) throw DecodeError{"MVT key limit exceeded"};
        layer.keys.push_back(field.text(1024));
        break;
      case 4:
        if (layer.values.size() >= 8192) throw DecodeError{"MVT value limit exceeded"};
        layer.values.push_back(decode_value(field.message(), tile.stop));
        break;
      case 5:
        if (layer.extent) throw DecodeError{"repeated MVT extent"};
        layer.extent = field.integer();
        if (!layer.extent || layer.extent > 65536) throw DecodeError{"invalid MVT extent"};
        break;
      case 15:
        if (version || field.integer() != 2) throw DecodeError{"expected MVT version 2"};
        version = true;
        break;
      default: break;
    }
  }
  if (!version || layer.name.empty() || !layer.extent) throw DecodeError{"incomplete MVT layer"};
  if (std::ranges::find(tile.layers, layer.name) != tile.layers.end())
    throw DecodeError{"duplicate MVT layer"};
  tile.layers.push_back(layer.name);
  // Features can precede the dictionary and extent. Keep only borrowed
  // message slices until the full layer metadata has been validated.
  for (const auto data : features) decode_feature(tile, layer, data);
}

} // namespace cgpui::maps::mvt

#pragma once

#include "wire_internal.hpp"

namespace cgpui::maps::mvt {

inline constexpr std::size_t max_features = 4096;
inline constexpr std::size_t max_item_points = 4096;

struct Layer {
  std::string_view name;
  std::uint32_t extent = 0;
  std::vector<std::string_view> keys;
  std::vector<std::optional<std::string_view>> values;
};

struct Tile {
  const std::stop_token& stop;
  std::vector<std::string_view> layers;
  std::vector<Item> items;
  std::size_t tags = 0;
  std::size_t points = 0;
};

void decode_layer(Tile& tile, Bytes input);
void decode_feature(Tile& tile, const Layer& layer, Bytes input);
void decode_geometry(Tile& tile, Item& item, std::uint32_t extent, std::span<const std::uint32_t> words);

} // namespace cgpui::maps::mvt

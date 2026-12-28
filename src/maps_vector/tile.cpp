#include "decode_internal.hpp"

#include <utility>

namespace cgpui::maps::mvt {

std::expected<std::vector<Item>, std::string> decode(Bytes bytes, std::stop_token stop) try {
  check_stop(stop);
  if (bytes.size() > max_bytes) return std::unexpected("MVT tile exceeds 1 MiB");
  Tile tile{stop, {}, {}};
  while (!bytes.empty()) {
    const auto field = next_field(bytes, stop);
    if (field.number != 3) continue;
    if (tile.layers.size() >= 64) throw DecodeError{"MVT layer limit exceeded"};
    decode_layer(tile, field.message());
  }
  check_stop(stop);
  return std::move(tile.items);
} catch (const DecodeError& failure) {
  return std::unexpected(failure.reason);
}

} // namespace cgpui::maps::mvt

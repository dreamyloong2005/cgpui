#pragma once

#include "cgpui/charts/market.hpp"
#include "cgpui/charts/scale.hpp"
#include "cgpui/core/geometry.hpp"

namespace cgpui::raster { class Batch; }

namespace cgpui::charts::detail {

void draw_market(raster::Batch& batch, const MarketGeometry& geometry, Scale x, Scale y, float dpi,
                 Color up, Color down, bool ohlc);

// Installed only by add_market. The source is still borrowed by Trace,
// and the table is shared: no allocation or per-candle dispatch.
struct MarketOps {
  MarketGeometry (*bars)(const SeriesSource&, Range, std::size_t, Sampling);
  Candle (*candle)(const SeriesSource&, std::size_t);
  decltype(&draw_market) draw;
};

} // namespace cgpui::charts::detail

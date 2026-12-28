#include "market_internal.hpp"
#include "cgpui/raster/batch.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace cgpui::charts::detail {
namespace {

// Flat ends: adjacent wick/body and tick/stem pieces share a boundary
// without blending a translucent color twice at their junctions.
void rect(raster::Batch& batch, float left, float top, float right, float bottom, Color color) {
  if (left >= right || top >= bottom) return;
  batch.triangle({left, top}, {right, top}, {left, bottom}, color);
  batch.triangle({right, top}, {left, bottom}, {right, bottom}, color);
}

} // namespace

void draw_market(raster::Batch& batch, const MarketGeometry& geometry, Scale x, Scale y, float dpi,
                 Color up, Color down, bool ohlc) {
  const auto& bars = geometry.bars;
  if (bars.empty() || batch.bitmap.pixels.empty() || !std::isfinite(dpi) || dpi <= 0) return;
  const auto width = static_cast<float>(batch.bitmap.width);
  const auto height = static_cast<float>(batch.bitmap.height);
  const auto center = [&](std::size_t i) {
    return width * static_cast<float>(x.unit(bars[i].candle.x));
  };
  const auto price = [&](double value) { return height * static_cast<float>(1 - y.unit(value)); };
  for (std::size_t i = 0; i < bars.size(); ++i) {
    const auto& c = bars[i].candle;
    const Color ink = c.close >= c.open ? up : down;
    const auto p = center(i);
    // Irregular trading intervals: do not let a sparse neighbour cause
    // this bar to overlap a close one on the opposite side.
    auto spacing = width;
    if (i) spacing = std::min(spacing, p - center(i - 1));
    if (i + 1 < bars.size()) spacing = std::min(spacing, center(i + 1) - p);
    const auto half = std::max(0.5F, std::min(0.37F * spacing, dpi * 14));
    const auto pen = std::min(half, std::max(0.5F, 0.6F * dpi));
    const float open = price(c.open), close = price(c.close);
    const float high = price(c.high), low = price(c.low);
    if (ohlc) {
      rect(batch, p - pen, high - pen, p + pen, low + pen, ink);
      rect(batch, p - half, open - pen, p - pen, open + pen, ink);
      rect(batch, p + pen, close - pen, p + half, close + pen, ink);
    } else {
      // A doji still has a visible horizontal body at its closing price.
      const float mid = std::midpoint(open, close);
      const float top = std::min(std::min(open, close), mid - pen);
      const float bottom = std::max(std::max(open, close), mid + pen);
      rect(batch, p - pen, high, p + pen, top, ink);
      rect(batch, p - half, top, p + half, bottom, ink);
      rect(batch, p - pen, bottom, p + pen, low, ink);
    }
  }
}

} // namespace cgpui::charts::detail

#pragma once

#include "cgpui/charts/series.hpp"

namespace cgpui::charts {

struct Candle {
  double x, open, high, low, close;
  bool operator==(const Candle&) const = default;
};

struct MarketBar {
  // Inclusive source indices. Ties select the earliest high or low.
  std::size_t first, last, high, low;
  Candle candle; // Midpoint x, first open, highest high, lowest low, last close.
  bool operator==(const MarketBar&) const = default;
};

struct MarketGeometry {
  std::vector<MarketBar> bars;
  std::size_t visible = 0;   // Includes missing candles, excludes clip neighbours.
  std::size_t inspected = 0; // Samples or summaries consumed, excluding binary searches.
};

class Market final : public SeriesSource {
 public:
  Market();
  ~Market() override;
  Market(Market&&) noexcept;
  Market& operator=(Market&&) noexcept;

  // Strictly increasing finite x. A missing (non-finite) price makes the
  // candle a gap. Otherwise low and high must enclose both open and close.
  // Reject a malformed batch as a whole, without advancing the version.
  [[nodiscard]] bool append(std::span<const Candle> candles);
  [[nodiscard]] std::size_t size() const override;
  [[nodiscard]] std::uint64_t version() const override;
  [[nodiscard]] Candle candle(std::size_t index) const;
  // The ordinary series view uses closing prices, with NaN for gaps.
  [[nodiscard]] Sample at(std::size_t index) const override;
  [[nodiscard]] std::optional<std::size_t> nearest(double x) const override;
  [[nodiscard]] SeriesGeometry geometry(
      double left, double right, std::size_t pixels, Sampling mode = Sampling::extrema) const override;
  // Only candles in [left, right]. Aggregate one bar per contiguous finite
  // run per physical column; full mode emits every complete candle instead.
  [[nodiscard]] MarketGeometry bars(
      double left, double right, std::size_t pixels, Sampling mode = Sampling::extrema) const;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui::charts

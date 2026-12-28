#pragma once

namespace cgpui::grid_detail {

// A positive integer scale preserves both decimal inputs and non-terminating
// quotients until Grid auto-repeat or CSS round/mod/rem chooses a boundary.
struct Decimal {
  double value = 0, scale = 1;

  [[nodiscard]] double number() const;
  [[nodiscard]] bool operator<(Decimal other) const;
  [[nodiscard]] Decimal product(Decimal other, bool divide = false) const;
  void add(Decimal term, int copies = 1);
  [[nodiscard]] double ratio(Decimal divisor) const;
};

// Bring two fractions to a common scale. Beyond exact integer range,
// use ordinary double arithmetic, never an epsilon or a float round trip.
void common_scale(Decimal& a, Decimal& b);
[[nodiscard]] Decimal decimal(float v);
[[nodiscard]] Decimal decimal_hundredths(float pixels, float percent = 0, float basis = 0);
[[nodiscard]] float scale_number(float v, float factor, bool divide = false);
[[nodiscard]] float sum_numbers(float a, float b, bool subtract);

} // namespace cgpui::grid_detail

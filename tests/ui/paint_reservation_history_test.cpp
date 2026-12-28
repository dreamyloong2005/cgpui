#include "paint_reservation_internal.hpp"
#include "cgpui/ui/paint.hpp"

int main() {
  using namespace cgpui;
  constexpr std::size_t unit = sizeof(PaintCommand);
  constexpr WindowRuntimeId root{1}, child{2}, alias{9};
  RuntimePaintReservation hints;
  const auto disabled = hints.begin(root);
  if (disabled.window.value || disabled.commands) return 1;
  hints.set_budget(unit - 1);
  if (hints.begin(root).window.value) return 2;
  hints.set_budget(unit * 64 + unit - 1);
  hints.publish(disabled, 20);
  if (hints.begin(root).commands || hints.begin({}).window.value) return 3;
  const auto outer = hints.begin(root);
  hints.publish(hints.begin(child), 31);
  hints.publish(hints.begin(root), 1001);
  hints.publish(outer, 17);
  if (hints.begin(root).commands != 64 || hints.begin(child).commands != 31) return 4;
  // A slot collision may cost a hit but must not borrow a different window's size.
  const auto stale = hints.begin(root);
  const auto other = hints.begin(alias);
  if (other.commands) return 5;
  hints.publish(other, 7);
  hints.publish(stale, 8);
  if (hints.begin(root).commands || hints.begin(alias).commands != 7) return 6;
  hints.publish(hints.begin(alias), 0);
  if (hints.begin(alias).commands) return 7;
  const auto prior = hints.begin(child);
  hints.set_budget(0);
  hints.set_budget(~std::size_t{0});
  hints.publish(prior, 11);
  if (hints.begin(child).commands) return 8;
  hints.publish(hints.begin(child), ~std::size_t{0});
  if (hints.begin(child).commands != (2U * 1024 * 1024) / unit) return 9;
  const auto pending = hints.begin(child);
  hints.reset();
  hints.publish(pending, 5);
  if (hints.begin(child).commands) return 10;
}

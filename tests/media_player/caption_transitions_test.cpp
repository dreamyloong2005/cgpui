#include "caption_transitions.hpp"

#include <iostream>

int main() {
  using lab::media::probe::CaptionTransitions;
  CaptionTransitions cycle;
  if (!cycle.valid() || cycle.settled(true) || cycle.settled(false)) return 1;
  auto invalid = cycle;
  if (invalid.completed(true) || invalid.request(true) || invalid.valid()) return 2;
  if (!cycle.request(true) || cycle.settled(true)) return 3;
  invalid = cycle;
  if (invalid.request(false) || invalid.completed(true)) return 4;
  invalid = cycle;
  if (invalid.completed(false) || invalid.settled(false)) return 5;
  if (!cycle.completed(true) || !cycle.settled(true) || cycle.settled(false)) return 6;
  invalid = cycle;
  if (invalid.completed(true) || invalid.settled(true)) return 7;
  if (!cycle.request(false) || cycle.settled(false) || cycle.settled(true)) return 8;
  if (!cycle.completed(false) || cycle.settled(true) || !cycle.settled(false)) return 9;
  if (cycle.request(true) || cycle.valid() || cycle.settled(false)) return 10;
  std::cout << "Caption transitions: order, stale, duplicate and early events OK (no window)\n";
}

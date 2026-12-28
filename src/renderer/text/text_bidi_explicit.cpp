#include "text_bidi_explicit_internal.hpp"

#include <algorithm>
#include <array>

namespace cgpui::detail {
namespace {
using C = BidiClass;
bool isolate(C type) { return type >= C::lri && type <= C::fsi; }
C direction(std::uint8_t level) { return level & 1 ? C::r : C::l; }

// The next link skips over a nested isolate's contents. Zero terminates
// a chain: all links point strictly forward. Keep the explicit level
// immutable until every sequence has computed its X10 boundary types.
struct Item {
  std::size_t index, next;
  C type;
  std::uint8_t level;
  bool continuation, initiator;
};

struct Status {
  std::uint8_t level;
  C override_type;
  std::size_t opener; // one-based item index, zero for embeddings
};

std::vector<Item> explicit_items(std::span<const C> types, std::uint8_t base) {
  std::array<Status, 126> stack;
  stack[0] = {base, C::on, 0};
  std::size_t top = 0, isolates = 0, excess_isolates = 0, excess_embeddings = 0;
  std::vector<Item> items;
  for (std::size_t i = 0; i < types.size(); ++i) {
    const auto t = types[i];
    std::size_t resume = 0;
    if (t == C::pdi) { // X6a
      if (excess_isolates) --excess_isolates;
      else if (isolates) {
        excess_embeddings = 0;
        while (!stack[top].opener) --top;
        resume = stack[top--].opener;
        --isolates;
      }
    } else if (t == C::pdf) { // X7
      if (excess_isolates) continue;
      if (excess_embeddings) --excess_embeddings;
      else if (top && !stack[top].opener) --top;
      continue;
    }
    const auto state = stack[top];
    if (!bidi_removed(t)) {
      if (!resume && !items.empty() && items.back().level == state.level) resume = items.size();
      if (resume) items[resume - 1].next = items.size();
      items.push_back({i, 0, state.override_type == C::on ? t : state.override_type,
                       state.level, resume != 0, isolate(t)});
    }
    if (!isolate(t) && !(t >= C::lre && t <= C::rlo)) continue;
    // X2-X5c. An isolate initiator belongs to the old context. Its
    // matching PDI restores that context even across unclosed embeddings.
    const bool rtl = t == C::rli || t == C::rle || t == C::rlo;
    const auto next = state.level + ((state.level & 1) == rtl ? 2 : 1);
    if (next <= 125 && !excess_isolates && !excess_embeddings) {
      const auto force = t == C::lro ? C::l : (t == C::rlo ? C::r : C::on);
      stack[++top] = {static_cast<std::uint8_t>(next), force, isolate(t) ? items.size() : 0};
      if (isolate(t)) ++isolates;
    } else if (isolate(t)) ++excess_isolates;
    else if (!excess_isolates) ++excess_embeddings;
  }
  return items;
}
} // namespace

bool resolve_isolate_directions(std::span<C> types) {
  // One pass, including unmatched and deeply nested FSI. Only the top
  // scope can see a strong character. With no strong letter FSI means LRI.
  std::vector<std::size_t> scopes;
  auto first = C::on;
  for (std::size_t i = 0; i < types.size(); ++i) {
    const auto t = types[i];
    if (isolate(t)) scopes.push_back(i);
    else if (t == C::pdi && !scopes.empty()) scopes.pop_back();
    else if (t == C::l || t == C::r || t == C::al) {
      if (scopes.empty()) {
        if (first == C::on) first = t;
      } else if (types[scopes.back()] == C::fsi) {
        types[scopes.back()] = t == C::l ? C::lri : C::rli;
      }
    }
  }
  std::ranges::replace(types, C::fsi, C::lri);
  return first != C::on && first != C::l;
}

void explicit_bidi_levels(std::string_view text, BidiColumns columns, std::span<C> types,
                          std::span<std::uint8_t> levels, std::uint8_t base) {
  if (std::ranges::find(types, C::fsi) != types.end()) (void)resolve_isolate_directions(types);
  const auto items = explicit_items(types, base);
  std::vector<std::size_t> indices;
  for (std::size_t start = 0; start < items.size(); ++start) {
    if (items[start].continuation) continue;
    indices.clear();
    auto last = start;
    for (;;) {
      types[indices.size()] = items[last].type;
      indices.push_back(items[last].index);
      if (!items[last].next) break;
      last = items[last].next;
    }
    const auto level = items[start].level;
    const auto before = start ? items[start - 1].level : base;
    const auto after = items[last].initiator || last + 1 == items.size() ? base : items[last + 1].level;
    columns.sequence = indices;
    resolve_bidi_sequence(text, columns, types.first(indices.size()),
                          {level, direction(std::max(level, before)), direction(std::max(level, after))});
    for (std::size_t i = 0; i < indices.size(); ++i)
      levels[indices[i]] = implicit_level(types[i], level);
  }
  // X9 suppresses formatting codes, not the editor's source offsets.
  // Retain them at the preceding level so L2 cannot split a visible run.
  std::size_t cursor = 0;
  auto previous = base;
  for (const auto& item : items) {
    while (cursor < item.index) levels[cursor++] = previous;
    previous = levels[cursor++];
  }
  while (cursor < levels.size()) levels[cursor++] = previous;
}
} // namespace cgpui::detail

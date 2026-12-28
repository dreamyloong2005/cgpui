#include "text_bidi_explicit_internal.hpp"
#include "text_bidi_brackets_internal.hpp"

#include <algorithm>

namespace cgpui::detail {
namespace {
using C = BidiClass;

bool number(C type) { return type == C::en || type == C::an; }
} // namespace

std::uint8_t implicit_level(C type, std::uint8_t embedding) {
  // I1/I2. Only numbers in even embeddings gain two levels.
  const int extra = embedding & 1 ? type != C::r : (number(type) ? 2 : type == C::r);
  return static_cast<std::uint8_t>(embedding + extra);
}

void resolve_bidi_sequence(std::string_view text, BidiColumns columns,
                           std::span<C> types, BidiSequence sequence) {
  const auto base = sequence.level & 1 ? C::r : C::l;
  // W1-W3. In particular EN after AL turns into AN *before* W4 checks '-'.
  auto previous = sequence.sos, strong = sequence.sos;
  for (auto& t : types) {
    if (t == C::nsm) t = previous >= C::lri ? C::on : previous;
    previous = t;
    if (t == C::l || t == C::r || t == C::al) strong = t;
    if (t == C::en && strong == C::al) t = C::an;
    if (t == C::al) t = C::r;
  }
  // W4-W6. A whole run of terminators inherits a neighboring EN.
  for (std::size_t i = 1; i + 1 < types.size(); ++i) {
    const auto before = types[i - 1];
    if (before == types[i + 1] &&
        ((types[i] == C::cs && number(before)) || (types[i] == C::es && before == C::en)))
      types[i] = before;
  }
  for (std::size_t i = 0; i < types.size();) {
    if (types[i] != C::et) { ++i; continue; }
    const auto first = i;
    while (i < types.size() && types[i] == C::et) ++i;
    if ((first && types[first - 1] == C::en) || (i < types.size() && types[i] == C::en))
      std::fill_n(types.data() + first, i - first, C::en);
  }
  // W7. Remaining separators and terminators are neutral.
  strong = sequence.sos;
  for (auto& t : types) {
    if (t == C::l || t == C::r) strong = t;
    else if (t == C::en && strong == C::l) t = C::l;
    else if (!number(t)) t = C::on;
  }
  resolve_bidi_brackets(text, columns, types, base, sequence.sos);
  // N1/N2: numbers count as right-strong for the surrounding neutrals.
  previous = sequence.sos;
  for (std::size_t i = 0; i < types.size();) {
    const auto first = i;
    while (i < types.size() && types[i] == C::on) ++i;
    const auto next = i == types.size() ? sequence.eos : (types[i] == C::l ? C::l : C::r);
    std::fill_n(types.data() + first, i - first, previous == next ? next : base);
    previous = next;
    ++i;
  }
}
} // namespace cgpui::detail

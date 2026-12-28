#pragma once

#include "text_bidi_columns_internal.hpp"
#include "text_bidi_data_internal.hpp"

namespace cgpui::detail {

constexpr bool bidi_removed(BidiClass t) {
  return t >= BidiClass::bn && t <= BidiClass::pdf;
}

// P2/P3 and X5c. Returns the first strong direction outside all isolates
// (false = LTR); rewrites each FSI to LRI or RLI in this scratch buffer.
[[nodiscard]] bool resolve_isolate_directions(std::span<BidiClass> types);

struct BidiSequence {
  std::uint8_t level;
  BidiClass sos, eos;
};

// W1 through I2. Operates on one isolating run sequence, not necessarily
// contiguous in the paragraph. Produces resolved classes in place.
void resolve_bidi_sequence(std::string_view text, BidiColumns columns,
                           std::span<BidiClass> types, BidiSequence sequence);
std::uint8_t implicit_level(BidiClass type, std::uint8_t embedding);

// X1-X10: only used for paragraphs containing explicit formatting or BN.
void explicit_bidi_levels(std::string_view text, BidiColumns columns,
                          std::span<BidiClass> types, std::span<std::uint8_t> levels,
                          std::uint8_t base);

} // namespace cgpui::detail

#pragma once

#include "cgpui/core/geometry.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace cgpui::pdf::detail {

struct PageSlot {
  std::uint32_t page = 0;
  Rect bounds{};
};

// The viewport centre is fraction strides past the centre of page.
// Canonical fractions are in [-0.5, 0.5); a tie selects the later page.
struct Flow {
  std::uint32_t page = 0;
  double fraction = 0;
};

[[nodiscard]] double stride(float height, int zoom);
// Positive distances advance through the document. Zero revalidates the
// same page-relative anchor after a resize, zoom or change of page count.
[[nodiscard]] Flow advance(Flow anchor, std::uint32_t pages, double pixels, float height, int zoom);
// Full, unclipped slot bounds in logical pixels, sorted by page number.
// The returned view borrows the caller's fixed scratch space.
using SlotBuffer = std::array<PageSlot, 3>;
[[nodiscard]] std::span<const PageSlot> visible_slots(
    SlotBuffer& out, Flow anchor, std::uint32_t pages, Rect bounds, int zoom);

} // namespace cgpui::pdf::detail

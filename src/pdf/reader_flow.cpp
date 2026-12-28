#include "reader_flow_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::pdf::detail {
namespace {

constexpr double gap = 12;

bool valid_extent(float length) { return length >= 32 && length <= 65536; }
bool valid_count(std::uint32_t pages) { return pages && pages <= 100'000; }

// Work in local strides, not a large document-wide pixel coordinate.
// Even at the last page a tiny scroll must survive repeated normalization.
Flow normalize(std::uint32_t page, double offset, std::uint32_t last, double edge) {
  if (offset <= -static_cast<double>(page) - edge) return {0, -edge};
  if (offset >= static_cast<double>(last - page) + edge) return {last, edge};
  double whole = 0;
  double fraction = std::modf(offset, &whole);
  if (fraction >= 0.5) {
    ++whole;
    fraction -= 1;
  } else if (fraction < -0.5) {
    --whole;
    fraction += 1;
  }
  return {static_cast<std::uint32_t>(page + whole), fraction};
}

} // namespace

double stride(float height, int zoom) {
  if (!valid_extent(height) || zoom < 50 || zoom > 400) return 0;
  return static_cast<double>(height) * zoom / 100 + gap;
}

Flow advance(Flow anchor, std::uint32_t pages, double pixels, float height, int zoom) {
  if (!valid_count(pages)) return {};
  const auto last = pages - 1;
  const auto page = std::min(anchor.page, last);
  const auto step = stride(height, zoom);
  if (!step) return {page, 0};
  // Only an enlarged page needs travel beyond the centre of an end page.
  const double edge = std::max(0.0, (step - gap - height) / (2 * step));
  const auto start = normalize(page, std::isfinite(anchor.fraction) ? anchor.fraction : 0, last, edge);
  if (!std::isfinite(pixels) || !pixels) return start;
  return normalize(start.page, start.fraction + pixels / step, last, edge);
}

std::span<const PageSlot> visible_slots(
    SlotBuffer& out, Flow anchor, std::uint32_t pages, Rect bounds, int zoom) {
  const auto [x, y] = bounds.origin;
  const auto [width, height] = bounds.size;
  const auto step = stride(height, zoom);
  if (!valid_count(pages) || !step || !valid_extent(width) ||
      !std::isfinite(x + width) || !std::isfinite(y + height) ||
      x + width <= x || y + height <= y) return {};

  anchor = advance(anchor, pages, 0, height, zoom);
  const auto size = step - gap;
  const auto top = (height - size) / 2 - anchor.fraction * step;
  // At minimum zoom two full slots already fill the viewport. Any page
  // beyond the adjacent pair is separated from the viewport by a gap.
  std::size_t count = 0;
  const auto first = anchor.page ? anchor.page - 1 : 0;
  const auto end = std::min(pages, anchor.page + 2);
  for (auto i = first; i < end; ++i) {
    const auto local = top + (static_cast<double>(i) - anchor.page) * step;
    if (local >= height || local + size <= 0) continue;
    const Rect slot{{x, static_cast<float>(y + local)}, {width, static_cast<float>(size)}};
    // Do not promote an edge touch to a visible demand through roundoff.
    if (slot.origin.y < y + height && slot.origin.y + slot.size.height > y)
      out[count++] = {i, slot};
  }
  return std::span(out).first(count);
}

} // namespace cgpui::pdf::detail

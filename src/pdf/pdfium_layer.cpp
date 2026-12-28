#include "pdfium_text_internal.hpp"

#include <algorithm>

namespace cgpui::pdf::pdfium {
namespace {

constexpr std::size_t max_bytes = 1024 * 1024;
constexpr std::size_t max_boxes = 65'536;

// Keep separators in the copyable text, but don't let their synthetic
// PDFium boxes (sometimes thin lines) become pointer targets.
bool separator(unsigned c) {
  return c <= 0x20 || (c >= 0x7f && c <= 0xa0) || c == 0x061c || c == 0x1680 ||
         (c >= 0x2000 && c <= 0x200f) || (c >= 0x2028 && c <= 0x202f) ||
         (c >= 0x205f && c <= 0x206f) || c == 0x3000 || c == 0xfeff;
}

Rect scalar_bounds(const Library& api, Page page, const TextScalar& scalar, std::stop_token stop) {
  Rect bounds{};
  // Either or both halves of a surrogate pair may carry geometry. Project
  // valid parts independently so a missing/off-page half can't enlarge it.
  for (int i = scalar.first; i < scalar.next; ++i) {
    double left{}, right{}, bottom{}, top{};
    const auto ok = api.FPDFText_GetCharBox(scalar.layer, i, &left, &right, &bottom, &top);
    if (stop.stop_requested()) return {};
    Rect part{};
    if (!ok || left >= right || bottom >= top ||
        !normalize_rect(api, page, left, top, right, bottom, part)) continue;
    if (!bounds.size.width) {
      bounds = part;
      continue;
    }
    const auto x = std::min(bounds.origin.x, part.origin.x);
    const auto y = std::min(bounds.origin.y, part.origin.y);
    const auto r = std::max(bounds.origin.x + bounds.size.width, part.origin.x + part.size.width);
    const auto b = std::max(bounds.origin.y + bounds.size.height, part.origin.y + part.size.height);
    bounds = {{x, y}, {r - x, b - y}};
  }
  return bounds;
}

} // namespace

PdfResult<PdfTextLayer> Provider::text_layer(std::uint32_t page, std::stop_token stop) try {
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (page >= count_) return std::unexpected(PdfError::invalid_page);
  if (!library_->FPDFText_GetCharBox) return std::unexpected(PdfError::unsupported);
  std::lock_guard lock(gate());
  auto source = load_locked(page, stop);
  if (!source) return std::unexpected(source.error());
  PdfTextLayer result;
  bool limited = false;
  auto layer = read_text(*library_, document_, source->get(), stop, [&](const TextScalar& scalar) {
    const auto begin = result.text.size();
    if (scalar.bytes.size() > max_bytes - begin) {
      limited = true;
      return false;
    }
    result.text.append(scalar.bytes);
    if (separator(scalar.code)) return true;
    const auto bounds = scalar_bounds(*library_, source->get(), scalar, stop);
    if (!bounds.size.width) return true;
    if (result.boxes.size() == max_boxes) {
      limited = true;
      return false;
    }
    result.boxes.push_back({begin, result.text.size(), bounds});
    return true;
  });
  if (!layer) return std::unexpected(layer.error());
  if (limited) return std::unexpected(PdfError::limit);
  return result;
} catch (const std::bad_alloc&) {
  return std::unexpected(PdfError::limit);
}

} // namespace cgpui::pdf::pdfium

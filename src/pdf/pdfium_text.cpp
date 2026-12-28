#include "pdfium_text_internal.hpp"

namespace cgpui::pdf::pdfium {

std::string_view encode_utf8(char (&bytes)[4], unsigned code) {
  std::size_t n = 0;
  const auto byte = [&](unsigned x) { bytes[n++] = static_cast<char>(x); };
  const auto tail = [&](unsigned x) { byte(0x80 | (x & 63)); };
  if (code < 0x80) {
    byte(code);
    return {bytes, n};
  }
  if (code < 0x800) {
    byte(0xc0 | (code >> 6));
  } else if (code < 0x10000) {
    byte(0xe0 | (code >> 12));
    tail(code >> 6);
  } else {
    byte(0xf0 | (code >> 18));
    tail(code >> 12);
    tail(code >> 6);
  }
  tail(code);
  return {bytes, n};
}

PdfResult<std::string> Provider::text(std::uint32_t page, std::stop_token stop) try {
  std::lock_guard lock(gate());
  auto source = load_locked(page, stop);
  if (!source) return std::unexpected(source.error());
  std::string result;
  auto layer = read_text(*library_, document_, source->get(), stop,
      [&](const TextScalar& scalar) {
        result.append(scalar.bytes);
        return true;
      });
  if (!layer) return std::unexpected(layer.error());
  return result;
} catch (const std::bad_alloc&) {
  return std::unexpected(PdfError::limit);
}

PdfResult<std::vector<Rect>> Provider::text_bounds(
    std::uint32_t page, std::size_t begin, std::size_t end, std::stop_token stop) try {
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (page >= count_ || begin >= end) return std::unexpected(PdfError::invalid_page);
  if (end - begin > 4096) return std::unexpected(PdfError::limit);
  const auto& api = *library_;
  if (!api.FPDFText_CountRects || !api.FPDFText_GetRect)
    return std::unexpected(PdfError::unsupported);
  std::lock_guard lock(gate());
  auto source = load_locked(page, stop);
  if (!source) return std::unexpected(source.error());
  std::size_t offset = 0;
  int first = -1, last = -1;
  auto layer = read_text(api, document_, source->get(), stop,
      [&](const TextScalar& scalar) {
        if (offset == begin) first = scalar.first;
        offset += scalar.bytes.size();
        if (offset == end) last = scalar.next;
        return offset < end;
      });
  if (!layer) return std::unexpected(layer.error());
  if (first < 0 || last <= first) return std::unexpected(PdfError::invalid_page);
  const int count = api.FPDFText_CountRects(layer->get(), first, last - first);
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (count < 0) return std::unexpected(PdfError::corrupt);
  if (count > 256) return std::unexpected(PdfError::limit);
  std::vector<Rect> result;
  result.reserve(static_cast<std::size_t>(count));
  for (int i = 0; i < count; ++i) {
    double left{}, top{}, right{}, bottom{};
    const auto ok = api.FPDFText_GetRect(layer->get(), i, &left, &top, &right, &bottom);
    if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
    if (!ok) return std::unexpected(PdfError::corrupt);
    Rect bounds;
    if (normalize_rect(api, source->get(), left, top, right, bottom, bounds))
      result.push_back(bounds);
  }
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  return result;
} catch (const std::bad_alloc&) {
  return std::unexpected(PdfError::limit);
}

} // namespace cgpui::pdf::pdfium

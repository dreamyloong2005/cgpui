#include "cgpui/pdf/provider.hpp"

namespace cgpui::pdf {

PdfResult<std::vector<PdfBookmark>> PdfDocumentProvider::outline(std::stop_token stop) {
  return std::unexpected(stop.stop_requested() ? PdfError::cancelled : PdfError::unsupported);
}

PdfResult<PdfTextLayer> PdfDocumentProvider::text_layer(std::uint32_t, std::stop_token stop) {
  return std::unexpected(stop.stop_requested() ? PdfError::cancelled : PdfError::unsupported);
}

PdfResult<std::vector<Rect>> PdfDocumentProvider::text_bounds(
    std::uint32_t, std::size_t, std::size_t, std::stop_token stop) {
  return std::unexpected(stop.stop_requested() ? PdfError::cancelled : PdfError::unsupported);
}

} // namespace cgpui::pdf

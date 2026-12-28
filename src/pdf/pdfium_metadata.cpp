#include "pdfium_provider_internal.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::pdf::pdfium {

// Let PDFium apply each page's built-in rotation and crop box. Do not
// expose coordinates outside the document or collapsed regions.
bool normalize_rect(const Library& api, Page page, double left, double top,
                    double right, double bottom, Rect& bounds) {
  const auto project = [&](double x, double y, Point& p) {
    constexpr int extent = 65536;
    int u = 0, v = 0;
    if (!std::isfinite(x) || !std::isfinite(y) ||
        !api.FPDF_PageToDevice(page, 0, 0, extent, extent, 0, x, y, &u, &v)) return false;
    p.x = std::clamp(u, 0, extent) / static_cast<float>(extent);
    p.y = std::clamp(v, 0, extent) / static_cast<float>(extent);
    return true;
  };
  Point a, b;
  if (!project(left, top, a) || !project(right, bottom, b)) return false;
  bounds = {{std::min(a.x, b.x), std::min(a.y, b.y)}, {std::abs(b.x - a.x), std::abs(b.y - a.y)}};
  return bounds.size.width > 0 && bounds.size.height > 0;
}

PdfResult<std::vector<PdfLink>> Provider::links(std::uint32_t page, std::stop_token stop) try {
  std::lock_guard lock(gate());
  auto source = load_locked(page, stop);
  if (!source) return std::unexpected(source.error());
  std::vector<PdfLink> links;
  int position = 0;
  unsigned long budget = 1024 * 1024;
  Link link = nullptr;
  while (library_->FPDFLink_Enumerate(source->get(), &position, &link)) {
    if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
    if (!link) continue;
    const auto action = library_->FPDFLink_GetAction(link);
    constexpr unsigned long uri_action = 3;
    if (!action || library_->FPDFAction_GetType(action) != uri_action) continue;
    PdfLink entry;
    Bounds r{};
    if (!library_->FPDFLink_GetAnnotRect(link, &r) ||
        !normalize_rect(*library_, source->get(), r.left, r.top, r.right, r.bottom, entry.bounds))
      continue;
    const auto size = library_->FPDFAction_GetURIPath(document_, action, nullptr, 0);
    if (size <= 1) continue;
    if (size > 8192 || size > budget || links.size() >= 2048) return std::unexpected(PdfError::limit);
    budget -= size;
    entry.uri.resize(size);
    if (library_->FPDFAction_GetURIPath(document_, action, entry.uri.data(), size) != size ||
        entry.uri.back() != '\0') continue;
    entry.uri.pop_back();
    if (std::ranges::any_of(entry.uri, [](unsigned char c) { return c < 32 || c == 127; })) continue;
    links.push_back(std::move(entry));
  }
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  return links;
} catch (const std::bad_alloc&) {
  return std::unexpected(PdfError::limit);
}

} // namespace cgpui::pdf::pdfium

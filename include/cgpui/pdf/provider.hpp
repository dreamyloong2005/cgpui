#pragma once

#include "cgpui/pdf/outline.hpp"
#include "cgpui/pdf/selection.hpp"
#include "cgpui/renderer/renderer_types.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <stop_token>
#include <string>
#include <vector>

namespace cgpui::pdf {

enum class PdfError {
  backend_unavailable, io, password, corrupt, limit, invalid_page, cancelled, unsupported, render_failed
};

template <typename T>
using PdfResult = std::expected<T, PdfError>;

struct PdfLink {
  // Normalized top-left coordinates for the page before user rotation.
  Rect bounds;
  std::string uri; // Untrusted metadata, never an instruction to navigate.
};

// One worker owns one provider. Calls may block; do not call on the UI
// thread. Pages are zero-based. Failed open preserves the previous document.
class PdfDocumentProvider {
 public:
  virtual ~PdfDocumentProvider() = default;
  [[nodiscard]] virtual PdfResult<void> open(
      const std::filesystem::path& path, std::stop_token stop = {}) = 0;
  [[nodiscard]] virtual std::uint32_t page_count() const = 0;
  // Size in points, including the document's own page rotation.
  [[nodiscard]] virtual PdfResult<Size> page_size(
      std::uint32_t page, std::stop_token stop = {}) = 0;
  // Width and height are the final bitmap dimensions. Additional rotation
  // is clockwise in degrees: 0, 90, 180 or 270.
  [[nodiscard]] virtual PdfResult<DecodedImageBitmap> render(
      std::uint32_t page, std::uint32_t width, std::uint32_t height,
      int rotation = 0, std::stop_token stop = {}) = 0;
  // UTF-8; a scanned page with no text layer returns an empty string.
  [[nodiscard]] virtual PdfResult<std::string> text(
      std::uint32_t page, std::stop_token stop = {}) = 0;
  // Optional geometry for a non-empty UTF-8 byte range [begin, end) in
  // text(). Same normalized page coordinates as PdfLink, before user
  // rotation. Requests are at most 4096 bytes and results at most 256 boxes.
  [[nodiscard]] virtual PdfResult<std::vector<Rect>> text_bounds(
      std::uint32_t page, std::size_t begin, std::size_t end, std::stop_token stop = {});
  // Optional, copy-permitted text and glyph geometry for free selection.
  // Up to 1 MiB UTF-8 and 65,536 boxes per page. No text-only fallback.
  [[nodiscard]] virtual PdfResult<PdfTextLayer> text_layer(
      std::uint32_t page, std::stop_token stop = {});
  // Only explicitly annotated URI links. No embedded actions are executed.
  [[nodiscard]] virtual PdfResult<std::vector<PdfLink>> links(
      std::uint32_t page, std::stop_token stop = {}) = 0;
  // Optional: up to 4096 entries, depth 0..31. Non-empty single-line
  // UTF-8 titles, up to 4096 bytes each and 1 MiB in total.
  [[nodiscard]] virtual PdfResult<std::vector<PdfBookmark>> outline(std::stop_token stop = {});
};

} // namespace cgpui::pdf

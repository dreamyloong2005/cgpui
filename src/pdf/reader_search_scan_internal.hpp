#pragma once

#include "cgpui/pdf/provider.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stop_token>
#include <string_view>

namespace cgpui::pdf::detail {

struct SearchScan {
  std::uint32_t start = 0, pages = 0, scanned = 0;
  bool previous = false, has_text = false;
  std::optional<std::size_t> after; // exclusive start byte on the initial page
  std::optional<std::size_t> wrapped; // fallback on that page after a full turn
};

struct SearchHit {
  std::uint32_t page;
  std::size_t byte_offset;
};

// Keep the document, direction and literal UTF-8 query fixed across batches.
// Only resume on an empty success with scanned < pages. A fresh search or
// next/previous command starts a fresh cursor, not a continuation of a hit.
[[nodiscard]] PdfResult<std::optional<SearchHit>> scan_batch(
    PdfDocumentProvider& doc, SearchScan& scan, std::string_view query, std::stop_token stop);

} // namespace cgpui::pdf::detail

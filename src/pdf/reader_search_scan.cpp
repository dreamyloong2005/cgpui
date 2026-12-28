#include "reader_search_scan_internal.hpp"

#include <array>

namespace cgpui::pdf::detail {
namespace {

constexpr std::size_t query_limit = 4096;
constexpr std::size_t page_limit = 4 * 1024 * 1024;

// KMP bounds work even for repetitive text and a long almost-matching
// query. Reverse both byte streams for previous; offsets always refer to
// the original UTF-8 string. No reversed copy or list of matches is needed.
struct Pattern {
  std::string_view query;
  bool previous;
  std::array<std::uint16_t, query_limit> prefix;

  Pattern(std::string_view literal, bool reverse) : query(literal), previous(reverse) {
    prefix[0] = 0;
    for (std::size_t i = 1; i < query.size(); ++i)
      prefix[i] = extend(prefix[i - 1], byte(query, i));
  }

  char byte(std::string_view text, std::size_t i) const {
    return text[previous ? text.size() - 1 - i : i];
  }

  std::uint16_t extend(std::uint16_t length, char c) const {
    while (length && byte(query, length) != c) length = prefix[length - 1];
    if (byte(query, length) == c) ++length;
    return length;
  }

  std::optional<std::size_t> find(std::string_view text, std::optional<std::size_t> after,
                                  std::optional<std::size_t>& wrapped, std::stop_token stop) const {
    std::uint16_t length = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
      if (i % 4096 == 0 && stop.stop_requested()) return {};
      length = extend(length, byte(text, i));
      if (length != query.size()) continue;
      const auto offset = previous ? text.size() - 1 - i : i + 1 - length;
      if (!after || (previous ? offset < *after : offset > *after)) return offset;
      if (!wrapped) wrapped = offset;
      length = prefix[length - 1]; // keep overlapping matches
    }
    return {};
  }
};

} // namespace

PdfResult<std::optional<SearchHit>> scan_batch(
    PdfDocumentProvider& doc, SearchScan& scan, std::string_view query, std::stop_token stop) {
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (query.empty() || query.size() > query_limit || scan.pages > 100'000)
    return std::unexpected(PdfError::limit);
  if (scan.start >= scan.pages || scan.scanned > scan.pages || scan.pages != doc.page_count())
    return std::unexpected(PdfError::invalid_page);

  const Pattern pattern(query, scan.previous);
  for (int n = 0; n < 8 && scan.scanned < scan.pages; ++n) {
    if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
    const auto step = scan.previous ? scan.pages - scan.scanned : scan.scanned;
    const auto page = (scan.start + step) % scan.pages;
    auto text = doc.text(page, stop);
    if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
    if (!text) return std::unexpected(text.error());
    if (text->size() > page_limit) return std::unexpected(PdfError::limit);

    std::optional<std::size_t> wrapped;
    const auto hit = pattern.find(*text, scan.scanned ? std::nullopt : scan.after, wrapped, stop);
    if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
    if (!scan.scanned) scan.wrapped = wrapped;
    if (!text->empty()) scan.has_text = true;
    ++scan.scanned;
    if (hit) return SearchHit{page, *hit};
  }
  if (scan.scanned == scan.pages && scan.wrapped)
    return SearchHit{scan.start, *scan.wrapped};
  return std::nullopt;
}

} // namespace cgpui::pdf::detail

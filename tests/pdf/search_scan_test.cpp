#include "../../src/pdf/reader_search_scan_internal.hpp"

#include <iostream>
#include <limits>
#include <string>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::pdf;
using cgpui::pdf::detail::scan_batch;
using cgpui::pdf::detail::SearchHit;
using cgpui::pdf::detail::SearchScan;

struct Document final : PdfDocumentProvider {
  std::vector<std::string> pages;
  std::vector<std::uint32_t> calls;
  std::optional<std::uint32_t> denied;
  std::stop_source cancel;
  std::optional<std::uint32_t> cancel_at;

  std::uint32_t page_count() const override { return static_cast<std::uint32_t>(pages.size()); }
  PdfResult<std::string> text(std::uint32_t page, std::stop_token stop) override {
    calls.push_back(page);
    if (page >= page_count()) return std::unexpected(PdfError::invalid_page);
    if (denied == page) return std::unexpected(PdfError::unsupported);
    if (cancel_at == page && stop == cancel.get_token()) cancel.request_stop();
    return pages[page]; // Some providers may succeed despite cancellation.
  }
  PdfResult<void> open(const std::filesystem::path&, std::stop_token) override {
    return std::unexpected(PdfError::unsupported);
  }
  PdfResult<Size> page_size(std::uint32_t, std::stop_token) override {
    return std::unexpected(PdfError::unsupported);
  }
  PdfResult<DecodedImageBitmap> render(std::uint32_t, std::uint32_t, std::uint32_t,
                                      int, std::stop_token) override {
    return std::unexpected(PdfError::unsupported);
  }
  PdfResult<std::vector<PdfLink>> links(std::uint32_t, std::stop_token) override {
    return std::unexpected(PdfError::unsupported);
  }
};

using Result = PdfResult<std::optional<SearchHit>>;
bool hit(const Result& result, unsigned page, std::size_t offset) {
  return result && *result && (**result).page == page && (**result).byte_offset == offset;
}
bool miss(const Result& result) { return result && !*result; }
} // namespace

int main() {
  Document doc;
  const std::string glyph = "\xe4\xb8\xad";
  doc.pages = {"Aa" + glyph + glyph + glyph + "!"};
  const auto pair = glyph + glyph;
  for (bool previous : {false, true}) {
    const auto first = previous ? 5u : 2u, last = previous ? 2u : 5u;
    SearchScan s{.pages = 1, .previous = previous};
    CHECK(hit(scan_batch(doc, s, pair, {}), 0, first) && s.has_text && s.scanned == 1);
    s = {.pages = 1, .previous = previous, .after = first};
    CHECK(hit(scan_batch(doc, s, pair, {}), 0, last)); // overlapping
    s = {.pages = 1, .previous = previous, .after = last};
    CHECK(hit(scan_batch(doc, s, pair, {}), 0, first)); // wrap
    s = {.pages = 1, .previous = previous, .after = 0};
    CHECK(hit(scan_batch(doc, s, "Aa", {}), 0, 0));
    s = {.pages = 1, .previous = previous};
    CHECK(miss(scan_batch(doc, s, "aa", {})) && s.has_text);
    s = {.pages = 1, .previous = previous, .after = std::numeric_limits<std::size_t>::max()};
    CHECK(hit(scan_batch(doc, s, pair, {}), 0, first));
  }
  CHECK(doc.calls.size() == 12);

  for (bool previous : {false, true}) {
    doc.pages.assign(17, "");
    doc.calls.clear();
    SearchScan s{.start = 1, .pages = 17, .previous = previous};
    CHECK(miss(scan_batch(doc, s, "X", {})) && s.scanned == 8 && !s.has_text);
    CHECK(miss(scan_batch(doc, s, "X", {})) && s.scanned == 16 && !s.has_text);
    CHECK(miss(scan_batch(doc, s, "X", {})) && s.scanned == 17 && !s.has_text);
    CHECK(doc.calls.size() == 17);
    for (unsigned i = 0; i < 17; ++i)
      CHECK(doc.calls[i] == (previous ? 18 - i : 1 + i) % 17);

    doc.pages[1] = "aXbX";
    const auto next = doc.calls[8];
    doc.pages[next] = "XX";
    const SearchScan begin{.start = 1, .pages = 17, .previous = previous, .after = previous ? 1u : 3u};
    doc.calls.clear();
    s = begin;
    CHECK(miss(scan_batch(doc, s, "X", {})) && s.scanned == 8 && s.has_text);
    CHECK(hit(scan_batch(doc, s, "X", {}), next, previous ? 1 : 0));
    CHECK(s.scanned == 9 && doc.calls.size() == 9);
    doc.pages[next].clear();
    doc.calls.clear();
    s = begin;
    CHECK(miss(scan_batch(doc, s, "X", {})) && miss(scan_batch(doc, s, "X", {})));
    CHECK(hit(scan_batch(doc, s, "X", {}), 1, previous ? 3 : 1));
    CHECK(s.scanned == 17 && doc.calls.size() == 17); // no second extraction
  }

  doc.pages = {"ab", "cd", "abcd"};
  doc.calls.clear();
  SearchScan s{.pages = 3};
  doc.denied = 1;
  CHECK(scan_batch(doc, s, "abcd", {}) == std::unexpected(PdfError::unsupported));
  CHECK(s.scanned == 1 && s.has_text && doc.calls.size() == 2);
  doc.denied.reset();
  s = {.pages = 3};
  doc.cancel_at = 2;
  const auto stop = doc.cancel.get_token();
  CHECK(scan_batch(doc, s, "abcd", stop) == std::unexpected(PdfError::cancelled));
  CHECK(s.scanned == 2 && doc.calls.size() == 5);
  CHECK(scan_batch(doc, s, "abcd", stop) == std::unexpected(PdfError::cancelled));
  CHECK(doc.calls.size() == 5);

  doc.calls.clear();
  const auto invalid = std::unexpected(PdfError::invalid_page);
  for (auto bad : {SearchScan{}, SearchScan{3, 3}, SearchScan{0, 3, 4}, SearchScan{0, 4}})
    CHECK(scan_batch(doc, bad, "x", {}) == invalid);
  const auto limit = std::unexpected(PdfError::limit);
  const std::string long_query = std::string(4095, 'a') + 'b';
  s = {.pages = 3};
  CHECK(scan_batch(doc, s, "", {}) == limit && scan_batch(doc, s, long_query + 'c', {}) == limit);
  CHECK(doc.calls.empty());
  constexpr auto max_bytes = 4 * 1024 * 1024;
  doc.pages = {std::string(max_bytes, 'a') + 'b'};
  s = {.pages = 1};
  CHECK(scan_batch(doc, s, "a", {}) == limit && !s.scanned);
  doc.pages[0].erase(0, 1);
  CHECK(hit(scan_batch(doc, s, long_query, {}), 0, max_bytes - 4096));
  return 0;
}

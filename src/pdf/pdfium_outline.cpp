#include "pdfium_text_internal.hpp"

#include <array>
#include <optional>
#include <unordered_set>
#include <utility>

namespace cgpui::pdf::pdfium {
namespace {

bool has_outline_api(const Library& api) {
  return api.FPDFBookmark_GetFirstChild && api.FPDFBookmark_GetNextSibling &&
         api.FPDFBookmark_GetTitle && api.FPDFBookmark_GetDest && api.FPDFBookmark_GetAction &&
         api.FPDFAction_GetType && api.FPDFAction_GetDest && api.FPDFDest_GetDestPageIndex;
}

bool separator(unsigned c) {
  // Single-line labels only; do not let direction overrides escape into UI text.
  return c <= 0x20 || (c >= 0x7f && c <= 0xa0) || c == 0x061c ||
         (c >= 0x2000 && c <= 0x200b) || c == 0x200e || c == 0x200f ||
         (c >= 0x2028 && c <= 0x202f) || (c >= 0x2066 && c <= 0x2069) ||
         c == 0x3000 || c == 0xfeff;
}

PdfResult<std::string> read_title(const Library& api, Bookmark item, std::stop_token stop) {
  // GetTitle counts bytes of UTF-16LE including the trailing NUL. All
  // supported PDFium targets are little-endian. Bound both representations.
  constexpr std::size_t max_title = 4096;
  const auto size = api.FPDFBookmark_GetTitle(item, nullptr, 0);
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (!size || size % 2) return std::unexpected(PdfError::corrupt);
  if (size > (max_title + 1) * 2) return std::unexpected(PdfError::limit);
  std::u16string units(size / 2, 0xffff);
  const auto written = api.FPDFBookmark_GetTitle(item, units.data(), size);
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (written != size || units.back()) return std::unexpected(PdfError::corrupt);
  units.pop_back();
  std::string label;
  bool space = false;
  for (std::size_t i = 0; i < units.size(); ++i) {
    unsigned code = units[i];
    if (separator(code)) {
      space = !label.empty();
      continue;
    }
    if (space) label.push_back(' ');
    space = false;
    if (code >= 0xd800 && code <= 0xdbff && i + 1 < units.size() &&
        units[i + 1] >= 0xdc00 && units[i + 1] <= 0xdfff) {
      code = 0x10000 + ((code - 0xd800) << 10) + units[++i] - 0xdc00;
    } else if (code >= 0xd800 && code <= 0xdfff) {
      code = 0xfffd;
    }
    char bytes[4];
    label.append(encode_utf8(bytes, code));
    if (label.size() > max_title) return std::unexpected(PdfError::limit);
  }
  if (label.empty()) label = "Untitled";
  return label;
}

std::optional<std::uint32_t> local_page(const Library& api, Document doc, Bookmark item,
                                        std::uint32_t count) {
  Dest dest = nullptr;
  if (const auto action = api.FPDFBookmark_GetAction(item)) {
    // Never resolve remote files, launch actions or URI data, even on a
    // malformed bookmark containing both an action and a direct destination.
    constexpr unsigned long local_goto = 1;
    if (api.FPDFAction_GetType(action) != local_goto) return {};
    dest = api.FPDFAction_GetDest(doc, action);
  } else {
    dest = api.FPDFBookmark_GetDest(doc, item);
  }
  if (!dest) return {};
  const int page = api.FPDFDest_GetDestPageIndex(doc, dest);
  if (page < 0 || static_cast<std::uint32_t>(page) >= count) return {};
  return static_cast<std::uint32_t>(page);
}

} // namespace

PdfResult<std::vector<PdfBookmark>> Provider::outline(std::stop_token stop) try {
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  std::lock_guard lock(gate());
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (!document_) return std::unexpected(PdfError::invalid_page);
  const auto& api = *library_;
  if (!has_outline_api(api)) return std::unexpected(PdfError::unsupported);

  std::vector<PdfBookmark> result;
  std::unordered_set<Bookmark> seen;
  std::size_t budget = 1024 * 1024;
  // One pending sibling per level. Do not recurse on untrusted PDF trees.
  std::array<Bookmark, 32> pending{};
  std::uint32_t depth = 0;
  pending[0] = api.FPDFBookmark_GetFirstChild(document_, nullptr);
  for (;;) {
    if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
    const auto item = pending[depth];
    if (!item) {
      if (!depth) break;
      --depth;
      continue;
    }
    if (result.size() == 4096) return std::unexpected(PdfError::limit);
    if (!seen.insert(item).second) return std::unexpected(PdfError::corrupt);
    auto title = read_title(api, item, stop);
    if (!title) return std::unexpected(title.error());
    if (title->size() > budget) return std::unexpected(PdfError::limit);
    budget -= title->size();
    result.push_back({std::move(*title), depth, local_page(api, document_, item, count_)});
    if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
    pending[depth] = api.FPDFBookmark_GetNextSibling(document_, item);
    if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
    if (const auto child = api.FPDFBookmark_GetFirstChild(document_, item)) {
      if (depth + 1 == pending.size()) return std::unexpected(PdfError::limit);
      pending[++depth] = child;
    }
  }
  return result;
} catch (const std::bad_alloc&) {
  return std::unexpected(PdfError::limit);
}

} // namespace cgpui::pdf::pdfium

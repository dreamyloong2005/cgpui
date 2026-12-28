#include "reader_selection_range_internal.hpp"

#include "cgpui/core/utf8.hpp"

#include <algorithm>
#include <new>
#include <string_view>

namespace cgpui::pdf::detail {
namespace {

constexpr std::size_t max_highlights = 4096;

bool normalized(Point p) { return p.x >= 0 && p.x <= 1 && p.y >= 0 && p.y <= 1; }

bool valid(Rect box) {
  const auto [p, size] = box;
  const Point end{p.x + size.width, p.y + size.height};
  return normalized(p) && normalized(end) && p.x < end.x && p.y < end.y;
}

bool boundary(std::string_view text, std::size_t index) {
  return index == text.size() || (static_cast<unsigned char>(text[index]) & 0xc0) != 0x80;
}

struct Nearest {
  const PdfTextBox* box = nullptr;
  double distance = 0;

  bool resolve(std::span<const PdfTextBox> boxes, std::optional<std::size_t> ordinal, BoxCursor& cursor) {
    if (boxes.empty()) return true;
    if (ordinal) {
      const auto index = *ordinal == BoxRange::last ? boxes.size() - 1 : *ordinal;
      if (index >= boxes.size()) return false;
      box = &boxes[index];
    }
    if (box) cursor = {static_cast<std::size_t>(box - boxes.data()), boxes.size(), box->bounds};
    return true;
  }

  // Distance to the ink rectangle, not its centre: a wide ligature
  // still wins at either end. A shared edge belongs to the half-open hit.
  void consider(const PageTarget& target, const PdfTextBox& candidate) {
    const auto& rect = candidate.bounds;
    const auto [a, size] = rect;
    const auto [o, clip] = target.visible;
    if (a.x >= o.x + clip.width || a.y >= o.y + clip.height ||
        a.x + size.width <= o.x || a.y + size.height <= o.y) return;
    const auto p = target.at;
    const double dx = (p.x - std::clamp(p.x, a.x, a.x + size.width)) * target.extent.width;
    const double dy = (p.y - std::clamp(p.y, a.y, a.y + size.height)) * target.extent.height;
    const double d = dx * dx + dy * dy;
    if (!box || d < distance ||
        (d == 0 && distance == 0 && contains(rect, p) && !contains(box->bounds, p))) {
      box = &candidate;
      distance = d;
    }
  }
};

// Permit a small horizontal gap in either writing direction. Comparing
// with the whole run also keeps a staircase of glyphs from joining lines.
bool join(Rect& run, Rect next) {
  const auto [a, u] = run;
  const auto [b, v] = next;
  const auto overlap = std::min(a.y + u.height, b.y + v.height) - std::max(a.y, b.y);
  const auto gap = std::max(a.x, b.x) - std::min(a.x + u.width, b.x + v.width);
  if (overlap < 0.5F * std::max(u.height, v.height) ||
      gap > 0.5F * std::min(u.height, v.height)) return false;
  const auto left = std::min(a.x, b.x), top = std::min(a.y, b.y);
  run = {{left, top}, {std::max(a.x + u.width, b.x + v.width) - left,
                       std::max(a.y + u.height, b.y + v.height) - top}};
  return true;
}

} // namespace

PdfResult<SelectionResult> select_range(
    std::span<const PdfTextLayer> layers, PageTarget anchor, PageTarget head, std::stop_token stop,
    std::optional<BoxRange> keys) try {
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  const bool reverse = head.page < anchor.page;
  if (reverse) {
    std::swap(head, anchor);
    if (keys) std::swap(keys->anchor, keys->head);
  }
  if (head.page >= 100'000 || !normalized(anchor.at) || !normalized(head.at))
    return std::unexpected(PdfError::invalid_page);
  if (layers.size() > selection_pages || head.page - anchor.page >= selection_pages)
    return std::unexpected(PdfError::limit);
  if (layers.size() != head.page - anchor.page + 1) return std::unexpected(PdfError::invalid_page);

  SelectionResult result;
  std::size_t highlights = 0;
  for (const auto& layer : layers) {
    if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
    const std::string_view text = layer.text;
    if (text.size() > selection_bytes || layer.boxes.size() > selection_boxes)
      return std::unexpected(PdfError::limit);
    if (text.contains('\0') || !utf8::valid(text)) return std::unexpected(PdfError::corrupt);
    if (!text.empty() && layer.boxes.empty()) return std::unexpected(PdfError::unsupported);

    const auto page = anchor.page + static_cast<std::uint32_t>(result.pages.size());
    Nearest first, last;
    std::size_t previous = 0;
    for (const auto& box : layer.boxes) {
      if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
      if (box.begin < previous || box.begin >= box.end || box.end > text.size() ||
          !boundary(text, box.begin) || !boundary(text, box.end) || !valid(box.bounds))
        return std::unexpected(PdfError::corrupt);
      previous = box.end;
      if (!keys && page == anchor.page) first.consider(anchor, box);
      if (!keys && page == head.page) last.consider(head, box);
    }
    if (page == anchor.page && !first.resolve(layer.boxes, keys ? std::optional{keys->anchor} : std::nullopt,
                                               reverse ? result.head : result.anchor))
      return std::unexpected(PdfError::invalid_page);
    if (page == head.page && !last.resolve(layer.boxes, keys ? std::optional{keys->head} : std::nullopt,
                                           reverse ? result.anchor : result.head))
      return std::unexpected(PdfError::invalid_page);
    // A cropped endpoint with no visible ink is not a request for the
    // whole page. Intermediate pages still use their full text.
    if (!layer.boxes.empty() && ((page == anchor.page && !first.box) || (page == head.page && !last.box)))
      return SelectionResult{};
    if (first.box && last.box && first.box->begin > last.box->begin)
      std::swap(first.box, last.box);
    const auto begin = first.box ? first.box->begin : 0;
    const auto end = last.box ? last.box->end : text.size();
    if ((end - begin) + (page != anchor.page) > selection_bytes - result.text.size())
      return std::unexpected(PdfError::limit);
    if (page != anchor.page) result.text.push_back('\n');
    result.text.append(text.substr(begin, end - begin));

    auto& selected = result.pages.emplace_back(page, begin, end);
    previous = begin;
    for (const auto& box : layer.boxes) {
      if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
      if (box.end <= begin) continue;
      if (box.begin >= end) break;
      const auto gap = text.substr(previous, box.begin - previous);
      previous = box.end;
      auto& boxes = selected.boxes;
      if (!boxes.empty() && gap.find_first_of("\r\n\f") == std::string_view::npos &&
          join(boxes.back(), box.bounds)) continue;
      if (++highlights > max_highlights) return std::unexpected(PdfError::limit);
      boxes.push_back(box.bounds);
    }
  }
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (!highlights) return SelectionResult{};
  return result;
} catch (const std::bad_alloc&) {
  return std::unexpected(PdfError::limit);
}

} // namespace cgpui::pdf::detail

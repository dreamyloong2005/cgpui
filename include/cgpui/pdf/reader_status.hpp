#pragma once

#include "cgpui/pdf/outline.hpp"
#include "cgpui/pdf/selection.hpp"
#include "cgpui/resources/images.hpp"

namespace cgpui::pdf {

enum class LinkPhase { idle, checking, no_link, blocked, confirm, error };

struct LinkStatus {
  LinkPhase phase = LinkPhase::idle;
  std::uint32_t page = 0; // zero-based, may differ from the viewport anchor
  std::string error;
};

enum class SearchPhase { idle, searching, match, not_found, no_text, error };

struct SearchStatus {
  SearchPhase phase = SearchPhase::idle;
  std::uint32_t page = 0, scanned = 0; // zero-based match page, distinct pages searched
  std::size_t byte_offset = 0; // in the provider's UTF-8 text, not a screen coordinate
  std::size_t rectangles = 0; // zero when the provider has no geometry
  std::string error;
};

struct ThumbnailStatus {
  std::uint32_t first = 0, count = 0, ready = 0; // current layout, zero-based
  std::size_t failures = 0; // only in this visible range
  std::size_t entries = 0, resident = 0; // includes hidden thumbnails
};

struct ReaderStatus {
  std::uint64_t generation = 0;
  std::uint32_t page = 0, pages = 0; // zero-based current page
  int zoom = 100, rotation = 0; // percent of fit, clockwise degrees
  bool opening = false, ready = false;
  std::string error;
  Rect page_bounds{}; // unclipped, logical coordinates after paint
  resources::ImageStats images{}; // whole pool, including thumbnails
  bool continuous = false;
  // Viewport centre relative to the current page centre, in page
  // strides (including gap). Positive scroll moves towards later pages.
  double page_offset = 0;
  SearchStatus search;
  SelectionStatus selection;
  OutlineStatus outline;
  LinkStatus links;
  ThumbnailStatus thumbnails;
};

} // namespace cgpui::pdf

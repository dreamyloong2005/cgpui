#pragma once

#include "cgpui/pdf/provider.hpp"
#include "cgpui/pdf/reader_status.hpp"
#include "cgpui/ui/widget_tree.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <optional>
#include <span>
#include <string_view>

namespace cgpui::pdf {

using ProviderFactory = std::function<PdfResult<std::unique_ptr<PdfDocumentProvider>>()>;

// Single-page or continuous reader. Reserve eight consecutive image IDs per window.
// The factory runs on a worker and must return a fresh provider each time.
// Programmatic changes take effect on the next layout; request a render.
class Reader {
 public:
  Reader(ImageAssetId first, ProviderFactory factory);
  ~Reader();
  Reader(const Reader&) = delete;
  Reader& operator=(const Reader&) = delete;

  void open(std::filesystem::path path);
  void close();
  bool go_to(std::uint32_t page);
  // Request up to five consecutive visible previews before layout.
  // Zero count hides the strip. Opening another document resets it.
  void set_thumbnails(std::uint32_t first, std::uint32_t count);
  // Use after paint. Visible only, at most 256 px on either edge.
  [[nodiscard]] std::optional<ImageAssetDescriptor> thumbnail(std::uint32_t page) const;
  // Like ImagePool::residency, filtered to previews (eight slots suffice).
  [[nodiscard]] std::size_t thumbnail_residency(std::span<resources::ImageResidency> out) const;
  // Lazy; a ready empty outline means the document has no bookmarks.
  bool request_outline();
  void clear_outline();
  // Borrowed until clear_outline(), suspend() or document replacement.
  [[nodiscard]] std::span<const PdfBookmark> bookmarks() const;
  // Logical viewport coordinates on the last painted paper. Asynchronous;
  // never navigates. An embedding host must show the entire untrusted URL
  // and obtain separate consent before opening it.
  bool inspect_link(Point position);
  void clear_link();
  // Borrowed until the next change. Empty outside LinkPhase::confirm.
  [[nodiscard]] std::string_view pending_link() const;
  // Literal single-line UTF-8 (1..4096 bytes). Queued on next layout.
  // Repeating a query advances from its last hit and wraps once.
  bool find(std::string_view query, bool previous = false);
  void clear_search();
  // T toggles selection instead of panning. Copy with Ctrl/Cmd+C.
  void set_text_selection(bool enabled);
  void clear_selection();
  // Empty unless ready. Borrowed until the next change to the selection.
  [[nodiscard]] std::string_view selected_text() const;
  // Switching modes centres the current page. Opening resets to single-page.
  void set_continuous(bool enabled);
  bool scroll_by(double pixels); // logical pixels; requires continuous mode and layout
  bool zoom_by(int steps); // 25% steps in [50, 400]
  void rotate();
  void reset_view();
  void retry();
  void request_upload();
  [[nodiscard]] ReaderStatus status() const;

  // Cancel outstanding work while hidden. The next layout (possibly in
  // another window of the same runtime) resumes the same document and view.
  void suspend(const WindowRuntimeContext& cx);
  bool layout(Rect bounds, const WindowRuntimeContext& cx);
  // Optional after layout. See resources::ImagePool::reserve_uploads.
  void reserve_uploads(resources::UploadBudget& remaining);
  void append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent,
                       bool focus = false);
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx);
  void paint(PaintList& list, const WorkbenchTheme& theme);

 private:
  [[nodiscard]] ThumbnailStatus thumbnail_status() const;
  struct State;
  std::shared_ptr<State> state_;
};

} // namespace cgpui::pdf

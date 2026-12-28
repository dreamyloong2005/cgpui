#pragma once

#include "cgpui/pdf/reader.hpp"
#include "reader_flow_internal.hpp"
#include "reader_hit_internal.hpp"
#include "reader_raster_internal.hpp"
#include "reader_search_scan_internal.hpp"
#include "reader_selection_internal.hpp"
#include "cgpui/ui/task_group.hpp"

#include <mutex>

namespace cgpui::pdf {

namespace detail {
constexpr std::uint32_t max_pages = 100'000;
const char* message(PdfError error);

// Only workers take the lock. Opening a replacement also waits for the
// completion of all previous raster, text and metadata work.
struct Document {
  std::mutex lane;
  std::unique_ptr<PdfDocumentProvider> provider;
  PdfResult<std::uint32_t> replace(const ProviderFactory& factory,
      const std::filesystem::path& path, std::stop_token token);
};

struct Drag { Point start, original; Flow anchor; };
struct Layer { resources::Key key; Rect slot; std::uint32_t page; };
} // namespace detail

struct Reader::State : std::enable_shared_from_this<State> {
  State(ImageAssetId first, ProviderFactory factory);
  ~State();
  ProviderFactory factory;
  std::shared_ptr<detail::Document> document = std::make_shared<detail::Document>();
  std::filesystem::path path;
  TaskGroup group;
  std::stop_source cancel;
  bool pending = false, running = false;
  detail::SearchScan scan;
  std::string query;
  std::vector<Rect> highlights;
  std::stop_source search_stop;
  bool scanning = false;
  detail::PaintedPages papers;
  detail::TextSelection selection;
  std::vector<PdfBookmark> bookmarks;
  std::stop_source outline_stop;
  bool metadata_busy = false;
  std::stop_source link_stop;
  Point link_point{};
  std::string link_uri;
  resources::ImagePool images;
  std::uint32_t thumb_first = 0, thumb_count = 0;
  resources::Key current = 0;
  std::vector<detail::Layer> layers;
  ReaderStatus view;
  WindowRuntimeId owner{};
  Rect bounds{};
  Point offset{};
  ElementId element{};
  std::optional<detail::Drag> drag;

  void start(const WindowRuntimeContext& cx);
  template <class Read, class Commit>
  bool metadata_task(std::stop_source& stop, Read read, Commit commit);
  void load_link();
  void clear_link();
  void load_outline();
  void search_batch();
  void clear_search();
  void reveal_hit();
  void paint_hit(PaintList& list);
  void paint_selection(PaintList& list, std::uint32_t page, Rect area);
  void select_batch();
  bool select_key(const KeyboardKey& key);
  void finish_keys();
  bool select_event(const PlatformEvent& event, const WindowRuntimeContext& cx);
  void release_selection(const WindowRuntimeContext& cx);
  void set_owner(const WindowRuntimeContext& cx, WindowRuntimeId next);
  void plan(const WindowRuntimeContext& cx);
  void invalidate();
  bool scroll(detail::Flow from, double pixels);
  void paint_flow(PaintList& list, const WorkbenchTheme& theme);
  Rect position(const ImageAssetDescriptor& image);
};

} // namespace cgpui::pdf

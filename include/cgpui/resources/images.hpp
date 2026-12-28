#pragma once

#include "cgpui/resources/queue.hpp"
#include "cgpui/renderer/renderer_types.hpp"
#include <cstdint>
#include <expected>
#include <functional>
#include <string>

namespace cgpui {
class PaintList;
struct WindowRuntimeContext;
}

namespace cgpui::resources {

using ImageResult = std::expected<DecodedImageBitmap, std::string>;
using Loader = std::function<ImageResult(Key, std::stop_token)>;

struct ImageLimits {
  Limits jobs{};
  std::size_t cache_bytes = 32 * 1024 * 1024;
  std::size_t slots = 128;
  std::size_t upload_bytes = 4 * 1024 * 1024;
  std::size_t uploads_per_frame = 12;
  std::uint64_t cache_lifetime_ms = 0; // whole snapshot from first demand; 0 disables, max 30 days
};

struct ImageStats {
  QueueStats jobs{};
  std::size_t entries = 0, resident = 0, peak_resident = 0;
  std::size_t visible = 0, ready = 0;
  std::size_t hits = 0, evicted = 0, failures = 0, dropped = 0;
  std::size_t uploads = 0, upload_bytes = 0, wakeups = 0;
};

struct ImageResidency {
  Key key;
  ImageAssetId id;
  std::size_t bytes;
};

// Remaining shared per-frame allowance, in actual pixel bytes and images.
// Each pool blocked by this allowance increments deferred once.
struct UploadBudget {
  std::size_t bytes, slots;
  std::size_t deferred = 0;
};

// One owner window at a time within one WindowRuntime. Reserve
// [first, first + slots) exclusively in every window that hosts this pool.
// Owner thread: update in render, flush once in paint before drawing find()
// results. PaintList borrows pixels until submission; do not mutate the pool
// during that interval. Loaders run on background threads, never borrow a view.
// Decoded and resident bytes charge pixel vector capacity, not just length.
// Providers must respect their reservations and respond to stop requests.
class ImagePool {
 public:
  explicit ImagePool(ImageAssetId first, ImageLimits limits = {});
  ~ImagePool();
  ImagePool(const ImagePool&) = delete;
  ImagePool& operator=(const ImagePool&) = delete;

  // Call reset before changing sources. Expired snapshots retire on update.
  // Empty demand suspends work without renewing the lifetime. Each update, including an
  // empty one, transfers ownership to cx's window. Moving keeps CPU data and
  // matching work; flush must upload visible images to that renderer again.
  void update(const WindowRuntimeContext& cx, std::span<const Demand> working_set, Loader load);
  // Optional: after update, call once per pool in priority order. The next
  // flush cannot exceed its grant. If deferred, schedule a new render with
  // fresh allowance (large enough for any one visible image).
  void reserve_uploads(UploadBudget& remaining);
  void flush(PaintList& list);
  [[nodiscard]] std::optional<ImageAssetDescriptor> find(Key key) const;
  [[nodiscard]] std::string error(Key key) const;
  [[nodiscard]] ImageStats stats() const;
  // Copy up to out.size() resident CPU slots (including hidden images).
  // Returns the number written. Order is unspecified; no pixels are borrowed.
  [[nodiscard]] std::size_t residency(std::span<ImageResidency> out) const;
  [[nodiscard]] bool settled() const;
  void retry();
  void reset();
  void request_upload();

 private:
  struct State;
  std::shared_ptr<State> state_;
};

} // namespace cgpui::resources

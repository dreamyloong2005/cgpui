#pragma once

#include "cgpui/resources/images.hpp"
#include "cgpui/app/window.hpp"
#include "cgpui/ui/task_group.hpp"

#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace cgpui::resources {

struct ImagePool::State : std::enable_shared_from_this<State> {
  struct Entry {
    ImageAsset image;
    std::uint64_t accessed;
    int paint_frame = 0;
    bool uploaded = false;
    bool available(int frame) const;
  };
  State(ImageAssetId first, ImageLimits budget);
  using Cache = std::unordered_map<Key, Entry>;
  ImageLimits limits;
  std::optional<UploadBudget> grant;
  std::optional<Window> upload_wake;
  Queue queue;
  TaskGroup group;
  WindowRuntimeId owner{};
  int layout_frame = 0;
  std::unordered_map<std::uint64_t, std::vector<ImageAssetId>> parked;
  Loader loader;
  ImageStats counters;
  std::uint64_t clock = 0;
  Cache cache;
  std::vector<ImageAssetId> free, retired;
  std::vector<Demand> plan;
  std::unordered_set<Key> admitted;
  std::unordered_map<Key, std::string> errors;
  bool refresh = true, wake = false;
  bool expired = false;
  std::uint64_t expiry_generation = 0;
  TimerId expiry{};
  WindowRuntime* expiry_runtime = nullptr; // UI thread only; guarded by group's shutdown token

  bool visible(Key key) const;
  void arm_expiry(const WindowRuntimeContext& cx);
  void cancel_expiry();
  void bind_owner(const WindowRuntimeContext& cx);
  bool plan_uploads(UploadBudget& remaining) const;
  void schedule();
  void pump(const WindowRuntimeContext& cx);
  void accept(const Work& work, ImageResult result, const WindowRuntimeContext& cx);
  void signal(const WindowRuntimeContext& cx);
  void finish_uploads(bool progressed);
  void evict(Cache::iterator entry);
  bool insert(Key key, DecodedImageBitmap bitmap);
  void fail(Key key, std::string reason);
};

} // namespace cgpui::resources

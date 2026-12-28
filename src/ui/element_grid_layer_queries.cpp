#include "element_grid_layer_index_internal.hpp"

namespace cgpui::grid_detail {

bool HostLayers::promoted(const Element* host, const Element* child) const {
  const auto it = layers_->sources.find(child);
  if (it != layers_->sources.end()) return it->second.parent == host;
  return previous_ && previous_->promoted(host, child);
}

bool HostLayers::owns(const Element* owner) const { return owner == owner_; }

std::span<Element* const> HostLayers::after(const Element* owner, const Element* host) const {
  if (owns(owner)) {
    if (auto it = layers_->by_host.find(host); it != layers_->by_host.end()) return it->second;
  }
  return {};
}

std::optional<int> HostLayers::order(const Element* owner, const Element* child) const {
  if (owns(owner)) {
    if (auto it = layers_->sources.find(child); it != layers_->sources.end())
      return it->second.order;
  }
  return {};
}

std::optional<Rect> HostLayers::clip(const Element* child) const {
  if (!layers_) return {};
  if (const auto it = layers_->clips.find(child); it != layers_->clips.end()) return it->second;
  return {};
}

bool HostLayers::separates_overflow() const { return layers_ && layers_->separate_overflow; }

} // namespace cgpui::grid_detail

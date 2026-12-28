#pragma once
#include "cgpui/core/geometry.hpp"
#include <memory>
#include <optional>
#include <span>

namespace cgpui {
class Element;
class StyledElement;
namespace grid_detail {

enum class Traversal { paint, hit, event };
bool positioned_layer(const Element& item);
struct LayerClips;

// Route each exported child once per traversal. Store no pointers on the retained tree.
class HostLayers {
 public:
  struct Detached { const Element *parent, *child; };
  HostLayers(const StyledElement& node, Traversal pass);
  explicit HostLayers(std::span<const Detached> detached);
  ~HostLayers();
  HostLayers(const HostLayers&) = delete;
  HostLayers& operator=(const HostLayers&) = delete;

  static const HostLayers* active(Traversal pass);
  bool promoted(const Element* host, const Element* child) const;
  std::span<Element* const> after(const Element* owner, const Element* host) const;
  bool owns(const Element* owner) const;
  std::optional<int> order(const Element* owner, const Element* child) const;
  std::optional<Rect> clip(const Element* child) const;
  bool separates_overflow() const;

 private:
  Traversal pass_;
  const HostLayers* previous_ = nullptr;
  const Element* owner_ = nullptr;
  void collect(const Element& item, const StyledElement& box, LayerClips clips);
  struct Layers;
  std::unique_ptr<Layers> layers_;
};

} // namespace grid_detail
} // namespace cgpui

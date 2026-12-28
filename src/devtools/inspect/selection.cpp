#include "cgpui/devtools/selection.hpp"

#include "cgpui/ui/observation/observer.hpp"

namespace cgpui::devtools {

std::vector<NodeHandle> bounds_candidates(const FrameSample& frame, Point logical) {
  std::vector<NodeHandle> result;
  if (!contains(Rect{{}, frame.viewport}, logical)) return result;
  // Visit later children before their parents. This is not a clipping or paint replay.
  for (std::size_t i = frame.nodes.size(); i > 0; --i) {
    const auto& bounds = frame.nodes[i - 1].bounds;
    if (bounds && contains(*bounds, logical)) result.push_back({frame.key, i - 1});
  }
  return result;
}

Pick pick(const FrameSample& frame, Point logical,
          const FrameObserver& observer, WindowRuntime& runtime) {
  Pick result{.geometry = bounds_candidates(frame, logical)};
  if (auto hit = observer.hit_test(runtime, frame.key, logical)) {
    for (std::size_t i = 0; i < frame.nodes.size(); ++i) {
      if (frame.nodes[i].element_id == hit) {
        result.exact = NodeHandle{frame.key, i};
        break;
      }
    }
  }
  return result;
}

std::optional<NodeHandle> parent(const FrameSample& frame, NodeHandle child) {
  if (child.frame != frame.key || child.index >= frame.nodes.size()) return {};
  auto index = frame.nodes[child.index].parent;
  if (!index || *index >= child.index) return {};
  return NodeHandle{frame.key, *index};
}

std::string display_path(const FrameSample& frame, std::size_t index) {
  std::string path;
  for (const auto& key : frame.key_path(index)) {
    if (!path.empty()) path += " > ";
    path += key;
  }
  return path;
}

std::vector<NodeHandle> search_keys(const FrameSample& frame, std::string_view query) {
  std::vector<NodeHandle> result;
  for (std::size_t i = 0; i < frame.nodes.size(); ++i) {
    if (query.empty() || (!frame.nodes[i].key.empty() && display_path(frame, i).contains(query)))
      result.push_back({frame.key, i});
  }
  return result;
}

} // namespace cgpui::devtools

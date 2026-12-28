#pragma once

#include "cgpui/ui/observation/frame.hpp"

#include <string>
#include <string_view>

namespace cgpui {
class FrameObserver;
class WindowRuntime;

namespace devtools {

struct Pick {
  // Only a hit from the current routing tree is exact. Geometry also includes
  // non-interactive nodes, including those in retained, historical snapshots.
  std::optional<NodeHandle> exact;
  std::vector<NodeHandle> geometry;
};

[[nodiscard]] Pick pick(const FrameSample& frame, Point logical,
                        const FrameObserver& observer, WindowRuntime& runtime);
[[nodiscard]] std::vector<NodeHandle> bounds_candidates(const FrameSample& frame, Point logical);
[[nodiscard]] std::optional<NodeHandle> parent(const FrameSample& frame, NodeHandle child);
[[nodiscard]] std::string display_path(const FrameSample& frame, std::size_t index);
[[nodiscard]] std::vector<NodeHandle> search_keys(const FrameSample& frame, std::string_view query);

} // namespace devtools
} // namespace cgpui

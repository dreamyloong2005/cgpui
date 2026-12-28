#pragma once

#include "cgpui/core/error.hpp"

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cgpui {

// One entry per retained element in document order. Owners (including
// non-SVG hosts) precede their children; fragment targets can come later.
struct SvgResourceNode {
  std::string id;
  std::optional<std::size_t> owner;
  std::vector<std::string> references;
  std::function<void()> on_invalidate;
};

// Bind a complete, local document. Bind again if its structure changes.
// The caller owns callback targets and keeps them alive during dispatch.
class SvgResourceObservers {
 public:
  [[nodiscard]] static Result<SvgResourceObservers> bind(std::vector<SvgResourceNode> nodes);
  // Local href fragments and unquoted paint references, not external URLs.
  [[nodiscard]] std::optional<std::size_t> resolve(std::string_view reference) const;
  // One notification per reachable node, including the source. Reentrant
  // invalidations join the current wave. Returns false for an unknown node.
  [[nodiscard]] bool invalidate(std::size_t source);

 private:
  struct Entry {
    std::function<void()> notify;
    std::vector<std::size_t> clients;
    bool queued = false;
  };
  std::vector<Entry> entries_;
  std::map<std::string, std::size_t, std::less<>> ids_;
  std::vector<std::size_t> pending_;
};

} // namespace cgpui

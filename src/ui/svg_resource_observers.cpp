#include "cgpui/ui/svg_resource_observers.hpp"

#include <utility>

namespace cgpui {

Result<SvgResourceObservers> SvgResourceObservers::bind(std::vector<SvgResourceNode> nodes) {
  SvgResourceObservers result;
  result.entries_.resize(nodes.size());
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    auto& node = nodes[i];
    if (!node.id.empty() && !result.ids_.emplace(std::move(node.id), i).second)
      return std::unexpected(Error{ErrorCode::invalid_argument, "duplicate SVG resource id"});
    result.entries_[i].notify = std::move(node.on_invalidate);
    if (node.owner) {
      if (*node.owner >= i)
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid SVG resource owner"});
      result.entries_[i].clients.push_back(*node.owner);
    }
  }
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    for (const auto& ref : nodes[i].references) {
      const auto target = result.resolve(ref);
      if (!target)
        return std::unexpected(Error{ErrorCode::invalid_argument, "unresolved SVG resource reference"});
      result.entries_[*target].clients.push_back(i);
    }
  }
  return result;
}

std::optional<std::size_t> SvgResourceObservers::resolve(std::string_view ref) const {
  if (ref.starts_with("url(") && ref.ends_with(')')) ref = ref.substr(4, ref.size() - 5);
  if (!ref.starts_with('#')) return {};
  const auto found = ids_.find(ref.substr(1));
  if (found == ids_.end()) return {};
  return found->second;
}

bool SvgResourceObservers::invalidate(std::size_t source) {
  if (source >= entries_.size()) return false;
  const auto enqueue = [&](std::size_t i) {
    if (!entries_[i].queued) {
      pending_.push_back(i);
      entries_[i].queued = true;
    }
  };
  const bool active = !pending_.empty();
  enqueue(source);
  if (active) return true;
  // Keep visited nodes marked until the whole wave completes. A resource
  // referenced from inside its own target must not recurse through owners.
  const auto reset = [&] {
    for (auto i : pending_) entries_[i].queued = false;
    pending_.clear();
  };
  try {
    for (std::size_t i = 0; i < pending_.size(); ++i) {
      auto& entry = entries_[pending_[i]];
      if (entry.notify) entry.notify();
      for (auto client : entry.clients) enqueue(client);
    }
  } catch (...) {
    reset();
    throw;
  }
  reset();
  return true;
}

} // namespace cgpui

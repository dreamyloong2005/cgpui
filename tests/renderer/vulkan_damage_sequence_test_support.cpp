#include "vulkan_damage_sequence_test_support.hpp"

namespace cgpui_test {

std::optional<unsigned> DamageSequence::observe(
    unsigned position, unsigned layer, bool partial, bool measured) {
  const bool expected = position_ && *position_ != position && !layer_ && !layer;
  if (partial != expected) return std::nullopt;
  const auto completed = measured && partial ? seed_ : 0;
  // Repeated frames of one layer may extend its fallback. A direct
  // switch to another layer cannot prove recovery of either layer.
  seed_ = measured && !layer && warm_ ? layer_ : 0;
  warm_ = measured && (layer ? warm_ && (!layer_ || layer_ == layer) : partial);
  layer_ = layer;
  position_ = position;
  return completed;
}

} // namespace cgpui_test

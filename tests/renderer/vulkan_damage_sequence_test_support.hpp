#pragma once

#include <optional>

namespace cgpui_test {

// One instance per acquired swapchain image. No assumptions about rotation.
class DamageSequence {
 public:
  // No value: invalid pass. Zero: valid pass. Positive: layer whose
  // partial -> fallback -> full geometry -> partial cycle just finished.
  std::optional<unsigned> observe(unsigned position, unsigned layer, bool partial, bool measured);

 private:
  std::optional<unsigned> position_;
  unsigned layer_ = 0, seed_ = 0;
  bool warm_ = false;
};

} // namespace cgpui_test

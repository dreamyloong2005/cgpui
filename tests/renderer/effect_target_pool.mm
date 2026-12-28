#include "effect_target_sequence.hpp"

namespace cgpui_test {

// This synchronous probe doesn't run a Cocoa event loop. Drain autoreleased
// drawables between attempts, including frames rejected before submission.
bool with_effect_frame_pool(const std::function<bool()>& run) {
  @autoreleasepool {
    return run();
  }
}

} // namespace cgpui_test

#include "frame_pool.hpp"

namespace cgpui_test {

// No Cocoa event loop in this synchronous probe. Release transient drawables
// and command buffers after each frame, including rejected submissions.
int with_frame_pool(const std::function<int()>& run) {
  @autoreleasepool {
    return run();
  }
}

} // namespace cgpui_test

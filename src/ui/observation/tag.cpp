#include "cgpui/ui/observation/observer.hpp"

#include "../runtime_state_internal.hpp"

namespace cgpui {

// Separate archive member: publishing optional metadata must not pull the
// concrete observer or its tree traversals into an ordinary consumer.
void FrameObserver::tag(const WindowRuntimeContext& context, ElementId element,
                        std::string_view key) {
  if (auto sink = context.runtime.state_->diagnostics.observation_.lock()) {
    sink->tag(context.window_runtime_id, element, key);
  }
}

} // namespace cgpui

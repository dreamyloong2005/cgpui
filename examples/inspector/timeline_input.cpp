#include "timeline.hpp"

namespace inspector {

void Timeline::observe_input(cgpui::WindowRuntimeId window, const cgpui::ViewInputState* input) {
  auto& previous = window == root_ ? root_input_ : other_input_;
  if (!input) {
    previous.reset();
    return;
  }
  const InputOwners owners{input->keyboard_focus_element_owner, input->keyboard_focus_owner,
                           input->pointer_capture_owner, input->focused};
  if (previous && *previous != owners)
    push({0, window, InputChange{*previous, owners, sequence_}});
  previous = owners;
}

} // namespace inspector

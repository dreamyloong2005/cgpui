#include "cgpui/ui/observation/dispatch.hpp"

int main() {
  cgpui::DispatchTrace trace;
  trace.steps.push_back({cgpui::DispatchStage::action, {}, cgpui::ViewId{42},
                         cgpui::ActionScope::view, cgpui::EventResult::consumed_event()});
  return !trace.truncated && trace.steps.front().result.consumed ? 0 : 1;
}

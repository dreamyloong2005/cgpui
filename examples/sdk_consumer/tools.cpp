// Headless integration of the optional testing driver and inspector selection API.
#include "cgpui/devtools/inspection.hpp"
#include "cgpui/devtools/selection.hpp"
#include "cgpui/testing/driver.hpp"
#include "cgpui/ui/button_builder.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <iostream>
#include <memory>

namespace {
using namespace cgpui;

class Form final : public View {
 public:
  AnyElement render(ViewContext& cx) override {
    return button("Submit").key("submit").enabled(!submitted_)
        .style(Style{.preferred_size = {120, 32}})
        .on_click([this, window = cx.window()](const ElementEventContext&) {
          submitted_ = true;
          window.request_render();
          return EventResult::consumed_event();
        }).build();
  }
  void paint(PaintList&, Size) override {}

 private:
  bool submitted_ = false;
};
} // namespace

int main() {
  using namespace cgpui::testing;
  TestApp app;
  FrameObserver observer(app);
  auto window = app.open_window(WindowOptions{}.size(240, 100), std::make_unique<Form>());
  Driver driver(observer, window);
  const Locator submit{.key_path = {"submit"}, .role = AccessibilityRole::button};
  if (driver.refresh() != Step::ok) return 1;
  const auto before = observer.latest(window);
  if (!before) return 2;
  const auto old = locate(*before, submit).unique();
  const auto hits = devtools::search_keys(*before, "submit");
  if (!old || hits.size() != 1 || hits.front() != *old || !observer.resolve(*old)) return 3;

  // The key remains stable across the click; handles are specific to one frame.
  if (driver.click(submit) != Step::ok || observer.resolve(*old)) return 4;
  const auto after = observer.latest(window);
  if (!after || after->key.present_sequence <= before->key.present_sequence) return 5;
  const auto current = locate(*after, submit).unique();
  if (!current || !before->nodes[old->index].enabled || after->nodes[current->index].enabled) return 6;
  if (driver.click(submit) != Step::disabled) return 7;
  devtools::InspectionSession local(true);
  const devtools::InspectionRequest request{window.runtime_id(), devtools::InspectionScope::statistics,
                                            std::chrono::seconds(10)};
  if (!local.request(observer, request) || local.read(observer) || !local.approve(observer, request)) return 8;
  const auto stats = local.read(observer);
  if (!stats || !stats->nodes.empty() || stats->frame != observer.latest(window)->key.present_sequence) return 9;
  local.revoke();
  if (local.read(observer)) return 10;
  std::cout << "sdk_tools_consumer: selection, click, stale handle and disabled target verified\n";
  return 0;
}
